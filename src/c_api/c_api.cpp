#include "psynet_ui/c_api.h"

#include "psynet_ui/draw_list.h"
#include "psynet_ui/host_interface.h"
#include "psynet_ui/hud_layout.h"
#include "psynet_ui/layout.h"
#include "psynet_ui/mode_hud_types.h"
#include "psynet_ui/theme.h"
#include "psynet_ui/version.h"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <exception>
#include <limits>
#include <new>
#include <string>
#include <utility>
#include <vector>

namespace {

static_assert(PSYNET_UI_C_ABI_MAJOR == PSYNET_UI_VERSION_MAJOR, "C ABI major version must match version.h");
static_assert(PSYNET_UI_C_ABI_MINOR == PSYNET_UI_VERSION_MINOR, "C ABI minor version must match version.h");
static_assert(PSYNET_UI_C_ABI_PATCH == PSYNET_UI_VERSION_PATCH, "C ABI patch version must match version.h");
static_assert(PSYNET_UI_COLOR_TOKEN_COUNT == static_cast<uint32_t>(psynet_ui::kColorTokenCount),
              "C ABI color token count must match ColorToken::Count");

constexpr std::size_t kMaxInputStringBytes = 16u * 1024u * 1024u;
constexpr std::size_t kErrorBufCap = 512u;
constexpr std::size_t kReplyBufCap = 512u;
constexpr std::size_t kHeaderSize = sizeof(uint32_t) * 2u;

struct StructHeader {
    uint32_t struct_size;
    uint32_t struct_version;
};

void copy_cstr_bounded(char* dst, std::size_t dst_cap, const char* src, std::size_t src_len,
                       std::size_t* out_len) noexcept {
    if (dst == nullptr || dst_cap == 0u) {
        if (out_len != nullptr) *out_len = 0u;
        return;
    }
    const std::size_t max_copy = dst_cap - 1u;
    const std::size_t n = (src == nullptr) ? 0u : std::min(src_len, max_copy);
    if (n > 0u) {
        std::memcpy(dst, src, n);
    }
    dst[n] = '\0';
    if (out_len != nullptr) *out_len = n;
}

void* default_alloc(std::size_t size, void* /*user_data*/) noexcept {
    return std::malloc(size == 0u ? 1u : size);
}

void default_free(void* ptr, void* /*user_data*/) noexcept {
    std::free(ptr);
}

template <typename T>
struct OwnedArray {
    T* data = nullptr;
    std::size_t count = 0u;
    std::size_t cap = 0u;
    psynet_ui_alloc_fn alloc_fn = default_alloc;
    psynet_ui_free_fn free_fn = default_free;
    void* user_data = nullptr;

    void configure(psynet_ui_alloc_fn a, psynet_ui_free_fn f, void* u) noexcept {
        alloc_fn = (a != nullptr) ? a : default_alloc;
        free_fn = (f != nullptr) ? f : default_free;
        user_data = u;
    }

    bool reserve(std::size_t needed) noexcept {
        if (needed <= cap) return true;
        if (needed > std::numeric_limits<std::size_t>::max() / sizeof(T)) return false;
        std::size_t next_cap = (cap == 0u) ? 16u : cap;
        while (next_cap < needed) {
            if (next_cap > std::numeric_limits<std::size_t>::max() / 2u) {
                next_cap = needed;
                break;
            }
            next_cap *= 2u;
        }
        if (next_cap > std::numeric_limits<std::size_t>::max() / sizeof(T)) return false;
        void* raw = alloc_fn(next_cap * sizeof(T), user_data);
        if (raw == nullptr) return false;
        T* next = static_cast<T*>(raw);
        if (data != nullptr && count > 0u) {
            std::memcpy(static_cast<void*>(next), static_cast<const void*>(data), count * sizeof(T));
        }
        if (data != nullptr) {
            free_fn(static_cast<void*>(data), user_data);
        }
        data = next;
        cap = next_cap;
        return true;
    }

    void clear() noexcept { count = 0u; }

    void release() noexcept {
        if (data != nullptr) {
            free_fn(static_cast<void*>(data), user_data);
            data = nullptr;
        }
        count = 0u;
        cap = 0u;
    }
};

struct SpanRef {
    std::size_t offset = 0u;
    std::size_t length = 0u;
};

struct ServiceState {
    psynet_ui_copy_text_fn copy_text_fn = nullptr;
    psynet_ui_read_text_fn read_text_fn = nullptr;
    psynet_ui_load_setting_fn load_setting_fn = nullptr;
    psynet_ui_save_setting_fn save_setting_fn = nullptr;
    psynet_ui_open_link_fn open_link_fn = nullptr;
    void* user_data = nullptr;
};

struct ContextData {
    psynet_ui_alloc_fn alloc_fn = default_alloc;
    psynet_ui_free_fn free_fn = default_free;
    void* alloc_user_data = nullptr;
    psynet_ui_log_fn log_fn = nullptr;
    void* log_user_data = nullptr;
    uint32_t min_log_level = PSYNET_UI_LOG_INFO;
    uint32_t create_flags = 0u;
    psynet_ui_action_fn action_fn = nullptr;
    void* action_user_data = nullptr;

    psynet_ui::Theme theme;
    psynet_ui::OverlayHostSnapshot snapshot;
    psynet_ui::OverlayHostBridge bridge;
    ServiceState services;
    psynet_ui::InputCaptureRequest last_capture;

    std::string status_action_id_cache;
    std::string status_message_cache;

    OwnedArray<psynet_ui_draw_cmd> draw_cmds;
    OwnedArray<char> frame_arena;
    std::vector<SpanRef> cmd_text_spans;
    std::vector<SpanRef> cmd_role_spans;

    char last_error[kErrorBufCap];
    std::size_t last_error_len = 0u;

    ContextData() {
        last_error[0] = '\0';
        theme = psynet_ui::default_theme();
    }

    ~ContextData() {
        draw_cmds.release();
        frame_arena.release();
    }

    void clear_error() noexcept {
        last_error[0] = '\0';
        last_error_len = 0u;
    }

    void set_error(const char* msg, std::size_t len) noexcept {
        copy_cstr_bounded(last_error, kErrorBufCap, msg, len, &last_error_len);
    }

    void set_error(const char* msg) noexcept {
        const std::size_t len = (msg != nullptr) ? std::strlen(msg) : 0u;
        set_error(msg, len);
    }

    void set_error(const std::string& msg) noexcept {
        set_error(msg.data(), msg.size());
    }

    void log_msg(uint32_t level, const char* msg, std::size_t len) const noexcept {
        if (log_fn != nullptr && level >= min_log_level && msg != nullptr) {
            log_fn(level, msg, len, log_user_data);
        }
    }

    void log_msg(uint32_t level, const char* msg) const noexcept {
        if (msg != nullptr) {
            log_msg(level, msg, std::strlen(msg));
        }
    }

    void log_msg(uint32_t level, const std::string& msg) const noexcept {
        log_msg(level, msg.data(), msg.size());
    }

    psynet_ui_result fail(psynet_ui_result code, const char* msg) noexcept {
        set_error(msg);
        log_msg(PSYNET_UI_LOG_ERROR, last_error, last_error_len);
        return code;
    }

    psynet_ui_result fail(psynet_ui_result code, const std::string& msg) noexcept {
        set_error(msg);
        log_msg(PSYNET_UI_LOG_ERROR, last_error, last_error_len);
        return code;
    }
};

} // namespace

struct psynet_ui_context {
    ContextData data;
};

namespace {

psynet_ui_result validate_str_view(psynet_ui_str_view view, bool required, const char* field_name,
                                   psynet_ui_context* ctx, std::string& out) {
    if (view.length > 0u && view.data == nullptr) {
        std::string msg = std::string("Null data pointer for non-empty string field '") + field_name + "'";
        return ctx->data.fail(PSYNET_UI_ERR_NULL_POINTER, msg);
    }
    if (view.length > kMaxInputStringBytes) {
        std::string msg = std::string("String field '") + field_name + "' exceeds maximum length";
        return ctx->data.fail(PSYNET_UI_ERR_INVALID_ARGUMENT, msg);
    }
    if (required && view.length == 0u) {
        std::string msg = std::string("Required string field '") + field_name + "' is empty";
        return ctx->data.fail(PSYNET_UI_ERR_EMPTY_STRING, msg);
    }
    if (view.length == 0u) {
        out.clear();
    } else {
        out.assign(view.data, view.length);
    }
    return PSYNET_UI_OK;
}

psynet_ui_result validate_raw_str(const char* ptr, std::size_t len, bool required, const char* field_name,
                                  psynet_ui_context* ctx, std::string& out) {
    psynet_ui_str_view view;
    view.data = ptr;
    view.length = len;
    return validate_str_view(view, required, field_name, ctx, out);
}

template <typename T>
psynet_ui_result read_versioned_struct(const T* in, std::size_t min_size, T& out_copy,
                                       std::size_t* out_copied_bytes, psynet_ui_context* ctx,
                                       const char* type_name) {
    if (in == nullptr) {
        if (ctx != nullptr) {
            return ctx->data.fail(PSYNET_UI_ERR_NULL_POINTER, std::string("Null pointer for ") + type_name);
        }
        return PSYNET_UI_ERR_NULL_POINTER;
    }
    StructHeader hdr{0u, 0u};
    std::memcpy(&hdr, static_cast<const void*>(in), sizeof(hdr));
    if (hdr.struct_version == 0u || hdr.struct_version > PSYNET_UI_STRUCT_VERSION_1) {
        if (ctx != nullptr) {
            return ctx->data.fail(PSYNET_UI_ERR_UNSUPPORTED_STRUCT_VERSION,
                                  std::string("Unsupported struct_version in ") + type_name);
        }
        return PSYNET_UI_ERR_UNSUPPORTED_STRUCT_VERSION;
    }
    if (hdr.struct_size < min_size || hdr.struct_size > sizeof(T)) {
        if (ctx != nullptr) {
            return ctx->data.fail(PSYNET_UI_ERR_STRUCT_SIZE_MISMATCH,
                                  std::string("Invalid struct_size in ") + type_name);
        }
        return PSYNET_UI_ERR_STRUCT_SIZE_MISMATCH;
    }
    std::memset(static_cast<void*>(&out_copy), 0, sizeof(T));
    std::memcpy(static_cast<void*>(&out_copy), static_cast<const void*>(in), hdr.struct_size);
    if (out_copied_bytes != nullptr) {
        *out_copied_bytes = hdr.struct_size;
    }
    return PSYNET_UI_OK;
}

template <typename T>
psynet_ui_result read_versioned_array(const T* in, std::size_t count, std::size_t min_size,
                                      std::vector<T>& out_items, psynet_ui_context* ctx,
                                      const char* type_name) {
    out_items.clear();
    if (count == 0u) return PSYNET_UI_OK;
    if (in == nullptr) {
        return ctx->data.fail(PSYNET_UI_ERR_NULL_POINTER, std::string("Null array pointer for ") + type_name);
    }
    StructHeader first_hdr{0u, 0u};
    std::memcpy(&first_hdr, static_cast<const void*>(in), sizeof(first_hdr));
    if (first_hdr.struct_version == 0u || first_hdr.struct_version > PSYNET_UI_STRUCT_VERSION_1) {
        return ctx->data.fail(PSYNET_UI_ERR_UNSUPPORTED_STRUCT_VERSION,
                              std::string("Unsupported struct_version in ") + type_name);
    }
    if (first_hdr.struct_size < min_size || first_hdr.struct_size > sizeof(T)) {
        return ctx->data.fail(PSYNET_UI_ERR_STRUCT_SIZE_MISMATCH,
                              std::string("Invalid struct_size in ") + type_name);
    }
    const std::size_t elem_stride = first_hdr.struct_size;
    if (count > std::numeric_limits<std::size_t>::max() / elem_stride) {
        return ctx->data.fail(PSYNET_UI_ERR_INVALID_ARGUMENT,
                              std::string("Array byte size overflow for ") + type_name);
    }

    out_items.resize(count);
    const unsigned char* base = reinterpret_cast<const unsigned char*>(in);
    for (std::size_t i = 0u; i < count; ++i) {
        const unsigned char* elem_ptr = base + (i * elem_stride);
        StructHeader hdr{0u, 0u};
        std::memcpy(&hdr, elem_ptr, sizeof(hdr));
        if (hdr.struct_version == 0u || hdr.struct_version > PSYNET_UI_STRUCT_VERSION_1) {
            return ctx->data.fail(PSYNET_UI_ERR_UNSUPPORTED_STRUCT_VERSION,
                                  std::string("Unsupported struct_version in ") + type_name + " element");
        }
        if (hdr.struct_size != elem_stride) {
            return ctx->data.fail(PSYNET_UI_ERR_STRUCT_SIZE_MISMATCH,
                                  std::string("Inconsistent struct_size in ") + type_name + " array");
        }
        std::memset(static_cast<void*>(&out_items[i]), 0, sizeof(T));
        std::memcpy(static_cast<void*>(&out_items[i]), elem_ptr, elem_stride);
    }
    return PSYNET_UI_OK;
}

template <typename T>
psynet_ui_result write_versioned_struct(T* out, std::size_t min_size, T value, psynet_ui_context* ctx,
                                        const char* type_name) {
    if (out == nullptr) {
        return ctx->data.fail(PSYNET_UI_ERR_NULL_POINTER, std::string("Null output pointer for ") + type_name);
    }
    StructHeader hdr{0u, 0u};
    std::memcpy(&hdr, static_cast<const void*>(out), sizeof(hdr));
    if (hdr.struct_version == 0u || hdr.struct_version > PSYNET_UI_STRUCT_VERSION_1) {
        return ctx->data.fail(PSYNET_UI_ERR_UNSUPPORTED_STRUCT_VERSION,
                              std::string("Unsupported struct_version in output ") + type_name);
    }
    if (hdr.struct_size < min_size || hdr.struct_size > sizeof(T)) {
        return ctx->data.fail(PSYNET_UI_ERR_STRUCT_SIZE_MISMATCH,
                              std::string("Invalid struct_size in output ") + type_name);
    }
    value.struct_size = hdr.struct_size;
    value.struct_version = PSYNET_UI_STRUCT_VERSION_1;
    std::memcpy(static_cast<void*>(out), static_cast<const void*>(&value), hdr.struct_size);
    return PSYNET_UI_OK;
}

bool to_connection_state(uint32_t v, psynet_ui::ConnectionState& out) noexcept {
    if (v > PSYNET_UI_CONNECTION_FAILED) return false;
    out = static_cast<psynet_ui::ConnectionState>(v);
    return true;
}

bool to_panel_kind(uint32_t v, psynet_ui::OverlayPanelKind& out) noexcept {
    if (v > PSYNET_UI_PANEL_RULES) return false;
    out = static_cast<psynet_ui::OverlayPanelKind>(v);
    return true;
}

bool to_action_kind(uint32_t v, psynet_ui::OverlayActionKind& out) noexcept {
    if (v > PSYNET_UI_ACTION_CUSTOM_GAME_ACTION) return false;
    out = static_cast<psynet_ui::OverlayActionKind>(v);
    return true;
}

bool to_action_state(uint32_t v, psynet_ui::ActionResultState& out) noexcept {
    if (v > PSYNET_UI_ACTION_STATE_DENIED) return false;
    out = static_cast<psynet_ui::ActionResultState>(v);
    return true;
}

bool to_accent(uint32_t v, psynet_ui::ModeHudAccent& out) noexcept {
    if (v > PSYNET_UI_ACCENT_GOLD) return false;
    out = static_cast<psynet_ui::ModeHudAccent>(v);
    return true;
}

bool to_message_kind(uint32_t v, psynet_ui::MessageKind& out) noexcept {
    if (v > PSYNET_UI_MESSAGE_EVENT) return false;
    out = static_cast<psynet_ui::MessageKind>(v);
    return true;
}

bool to_row_tone(uint32_t v, psynet_ui::MenuRowTone& out) noexcept {
    if (v > PSYNET_UI_ROW_TONE_DANGER) return false;
    out = static_cast<psynet_ui::MenuRowTone>(v);
    return true;
}

bool to_radar_blip_kind(uint32_t v, psynet_ui::RadarBlipKind& out) noexcept {
    if (v > PSYNET_UI_RADAR_BLIP_PING) return false;
    out = static_cast<psynet_ui::RadarBlipKind>(v);
    return true;
}

bool to_safe_zone_kind(uint32_t v, psynet_ui::SafeZoneKind& out) noexcept {
    if (v > PSYNET_UI_SAFE_ZONE_CUSTOM) return false;
    out = static_cast<psynet_ui::SafeZoneKind>(v);
    return true;
}

psynet_ui_str_view cache_status_string(std::string& slot, const std::string& value) {
    slot = value;
    psynet_ui_str_view view;
    view.data = slot.c_str();
    view.length = slot.size();
    return view;
}

psynet_ui_result fill_action_status_output(psynet_ui_context* ctx, const psynet_ui::ActionStatus& st,
                                           psynet_ui_action_status* out_status) {
    psynet_ui_action_status value;
    std::memset(&value, 0, sizeof(value));
    value.request_id = st.request_id;
    value.state = static_cast<uint32_t>(st.state);
    value.action_id = cache_status_string(ctx->data.status_action_id_cache, st.action_id);
    value.message = cache_status_string(ctx->data.status_message_cache, st.message);
    return write_versioned_struct(out_status, offsetof(psynet_ui_action_status, action_id), value, ctx,
                                  "psynet_ui_action_status");
}

bool svc_copy_text(const char* text, void* user_data) {
    const ServiceState* svc = static_cast<const ServiceState*>(user_data);
    if (svc == nullptr || svc->copy_text_fn == nullptr || text == nullptr) return false;
    return svc->copy_text_fn(text, std::strlen(text), svc->user_data) != 0u;
}

bool svc_read_text(char* out_buf, std::size_t out_cap, std::size_t* out_len, void* user_data) {
    const ServiceState* svc = static_cast<const ServiceState*>(user_data);
    if (svc == nullptr || svc->read_text_fn == nullptr) return false;
    return svc->read_text_fn(out_buf, out_cap, out_len, svc->user_data) != 0u;
}

bool svc_load_setting(const char* key, char* out_buf, std::size_t out_cap, std::size_t* out_len, void* user_data) {
    const ServiceState* svc = static_cast<const ServiceState*>(user_data);
    if (svc == nullptr || svc->load_setting_fn == nullptr || key == nullptr) return false;
    return svc->load_setting_fn(key, std::strlen(key), out_buf, out_cap, out_len, svc->user_data) != 0u;
}

bool svc_save_setting(const char* key, const char* value, void* user_data) {
    const ServiceState* svc = static_cast<const ServiceState*>(user_data);
    if (svc == nullptr || svc->save_setting_fn == nullptr || key == nullptr || value == nullptr) return false;
    return svc->save_setting_fn(key, std::strlen(key), value, std::strlen(value), svc->user_data) != 0u;
}

bool svc_open_link(const char* url, void* user_data) {
    const ServiceState* svc = static_cast<const ServiceState*>(user_data);
    if (svc == nullptr || svc->open_link_fn == nullptr || url == nullptr) return false;
    return svc->open_link_fn(url, std::strlen(url), svc->user_data) != 0u;
}

void svc_log(int level, const char* message, void* user_data) {
    const ContextData* data = static_cast<const ContextData*>(user_data);
    if (data == nullptr || message == nullptr) return;
    const uint32_t clamped =
        level < 0 ? PSYNET_UI_LOG_DEBUG : (level > static_cast<int>(PSYNET_UI_LOG_ERROR) ? PSYNET_UI_LOG_ERROR : static_cast<uint32_t>(level));
    data->log_msg(clamped, message);
}

class CActionHost final : public psynet_ui::IOverlayHost {
public:
    explicit CActionHost(psynet_ui_context* ctx) : ctx_(ctx) {}

    psynet_ui::ActionStatus dispatch(const psynet_ui::OverlayAction& action) override {
        psynet_ui::ActionStatus out;
        out.request_id = action.request_id;
        out.action_id = action.action_id;

        if (ctx_->data.action_fn == nullptr) {
            out.state = psynet_ui::ActionResultState::Denied;
            out.message = "No host action callback registered.";
            return out;
        }

        psynet_ui_action c_action;
        std::memset(&c_action, 0, sizeof(c_action));
        c_action.struct_size = static_cast<uint32_t>(sizeof(c_action));
        c_action.struct_version = PSYNET_UI_STRUCT_VERSION_1;
        c_action.request_id = action.request_id;
        c_action.kind = static_cast<uint32_t>(action.kind);
        c_action.action_id = psynet_ui_str_view{action.action_id.c_str(), action.action_id.size()};
        c_action.arg = psynet_ui_str_view{action.arg.c_str(), action.arg.size()};
        c_action.target_id = psynet_ui_str_view{action.target_id.c_str(), action.target_id.size()};
        c_action.value = psynet_ui_str_view{action.value.c_str(), action.value.size()};
        c_action.confirmed = action.confirmed ? 1u : 0u;

        char msg_buf[kReplyBufCap];
        msg_buf[0] = '\0';
        psynet_ui_action_reply reply;
        std::memset(&reply, 0, sizeof(reply));
        reply.struct_size = static_cast<uint32_t>(sizeof(reply));
        reply.struct_version = PSYNET_UI_STRUCT_VERSION_1;
        reply.request_id = action.request_id;
        reply.state = PSYNET_UI_ACTION_STATE_IDLE;
        reply.message_buf = msg_buf;
        reply.message_cap = kReplyBufCap - 1u;
        reply.message_len = 0u;

        ctx_->data.action_fn(&c_action, &reply, ctx_->data.action_user_data);

        if (reply.request_id != 0u) {
            out.request_id = reply.request_id;
        }
        psynet_ui::ActionResultState parsed_state = psynet_ui::ActionResultState::Idle;
        if (to_action_state(reply.state, parsed_state)) {
            out.state = parsed_state;
        } else {
            out.state = psynet_ui::ActionResultState::Failed;
            out.message = "Invalid action reply state from host callback.";
            return out;
        }
        const std::size_t n = std::min(reply.message_len, kReplyBufCap - 1u);
        if (n > 0u) {
            out.message.assign(msg_buf, n);
        }
        return out;
    }

private:
    psynet_ui_context* ctx_;
};

bool append_arena_string(OwnedArray<char>& arena, const std::string& s, SpanRef& out_span) noexcept {
    if (s.size() > std::numeric_limits<std::size_t>::max() - arena.count - 1u) return false;
    const std::size_t needed = arena.count + s.size() + 1u;
    if (!arena.reserve(needed)) return false;
    const std::size_t offset = arena.count;
    if (!s.empty()) {
        std::memcpy(arena.data + offset, s.data(), s.size());
    }
    arena.data[offset + s.size()] = '\0';
    arena.count += s.size() + 1u;
    out_span.offset = offset;
    out_span.length = s.size();
    return true;
}

template <typename Fn>
psynet_ui_result run_guard(psynet_ui_context* ctx, bool require_ctx, Fn&& fn) noexcept {
    if (require_ctx && ctx == nullptr) {
        return PSYNET_UI_ERR_NULL_POINTER;
    }
    if (ctx != nullptr) {
        ctx->data.clear_error();
    }
    try {
        return fn();
    } catch (const std::bad_alloc&) {
        if (ctx != nullptr) {
            ctx->data.set_error("Out of memory");
            ctx->data.log_msg(PSYNET_UI_LOG_ERROR, "Out of memory");
        }
        return PSYNET_UI_ERR_OUT_OF_MEMORY;
    } catch (const std::exception& ex) {
        if (ctx != nullptr) {
            ctx->data.set_error(ex.what());
            ctx->data.log_msg(PSYNET_UI_LOG_ERROR, ctx->data.last_error, ctx->data.last_error_len);
        }
        return PSYNET_UI_ERR_INTERNAL;
    } catch (...) {
        if (ctx != nullptr) {
            ctx->data.set_error("Unexpected internal error");
            ctx->data.log_msg(PSYNET_UI_LOG_ERROR, "Unexpected internal error");
        }
        return PSYNET_UI_ERR_INTERNAL;
    }
}

template <typename Fn>
psynet_ui_result run_const_guard(const psynet_ui_context* ctx, Fn&& fn) noexcept {
    if (ctx == nullptr) {
        return PSYNET_UI_ERR_NULL_POINTER;
    }
    try {
        return fn();
    } catch (const std::bad_alloc&) {
        return PSYNET_UI_ERR_OUT_OF_MEMORY;
    } catch (...) {
        return PSYNET_UI_ERR_INTERNAL;
    }
}

} // namespace

extern "C" {

PSYNET_UI_API uint32_t PSYNET_UI_CALL psynet_ui_abi_version(void) {
    return PSYNET_UI_C_ABI_VERSION;
}

PSYNET_UI_API const char* PSYNET_UI_CALL psynet_ui_result_string(psynet_ui_result code) {
    switch (code) {
    case PSYNET_UI_OK: return "ok";
    case PSYNET_UI_ERR_NULL_POINTER: return "null pointer";
    case PSYNET_UI_ERR_INVALID_ARGUMENT: return "invalid argument";
    case PSYNET_UI_ERR_EMPTY_STRING: return "empty string";
    case PSYNET_UI_ERR_VERSION_MISMATCH: return "ABI version mismatch";
    case PSYNET_UI_ERR_STRUCT_SIZE_MISMATCH: return "struct size mismatch";
    case PSYNET_UI_ERR_UNSUPPORTED_STRUCT_VERSION: return "unsupported struct version";
    case PSYNET_UI_ERR_OUT_OF_MEMORY: return "out of memory";
    case PSYNET_UI_ERR_THEME_PARSE: return "theme JSON parse error";
    case PSYNET_UI_ERR_NO_HOST_CALLBACK: return "no host action callback registered";
    case PSYNET_UI_ERR_INTERNAL:
    default: return "internal error";
    }
}

PSYNET_UI_API psynet_ui_result PSYNET_UI_CALL psynet_ui_create(
    uint32_t header_abi_version,
    const psynet_ui_create_desc* desc,
    psynet_ui_context** out_ctx) {
    if (out_ctx != nullptr) {
        *out_ctx = nullptr;
    }
    return run_guard(nullptr, false, [&]() -> psynet_ui_result {
        if (out_ctx == nullptr) {
            return PSYNET_UI_ERR_NULL_POINTER;
        }
        const uint32_t req_major = PSYNET_UI_C_ABI_VERSION_MAJOR(header_abi_version);
        const uint32_t req_minor = PSYNET_UI_C_ABI_VERSION_MINOR(header_abi_version);
        if (header_abi_version == 0u || req_major != PSYNET_UI_C_ABI_MAJOR || req_minor > PSYNET_UI_C_ABI_MINOR) {
            return PSYNET_UI_ERR_VERSION_MISMATCH;
        }

        psynet_ui_create_desc cfg;
        std::memset(&cfg, 0, sizeof(cfg));
        cfg.min_log_level = PSYNET_UI_LOG_INFO;
        if (desc != nullptr) {
            const psynet_ui_result r = read_versioned_struct(
                desc, offsetof(psynet_ui_create_desc, log_fn), cfg, nullptr, nullptr, "psynet_ui_create_desc");
            if (r != PSYNET_UI_OK) return r;
        }

        if ((cfg.alloc_fn == nullptr) != (cfg.free_fn == nullptr)) {
            return PSYNET_UI_ERR_INVALID_ARGUMENT;
        }

        const psynet_ui_alloc_fn alloc_fn = (cfg.alloc_fn != nullptr) ? cfg.alloc_fn : default_alloc;
        const psynet_ui_free_fn free_fn = (cfg.free_fn != nullptr) ? cfg.free_fn : default_free;
        void* alloc_user = (cfg.alloc_fn != nullptr) ? cfg.alloc_user_data : nullptr;

        void* mem = alloc_fn(sizeof(psynet_ui_context), alloc_user);
        if (mem == nullptr) {
            return PSYNET_UI_ERR_OUT_OF_MEMORY;
        }

        psynet_ui_context* ctx = nullptr;
        try {
            ctx = new (mem) psynet_ui_context();
        } catch (...) {
            free_fn(mem, alloc_user);
            throw;
        }

        ctx->data.alloc_fn = alloc_fn;
        ctx->data.free_fn = free_fn;
        ctx->data.alloc_user_data = alloc_user;
        ctx->data.log_fn = cfg.log_fn;
        ctx->data.log_user_data = cfg.log_user_data;
        ctx->data.min_log_level = cfg.min_log_level;
        ctx->data.create_flags = cfg.flags;
        ctx->data.action_fn = cfg.action_fn;
        ctx->data.action_user_data = cfg.action_user_data;
        ctx->data.draw_cmds.configure(alloc_fn, free_fn, alloc_user);
        ctx->data.frame_arena.configure(alloc_fn, free_fn, alloc_user);
        ctx->data.snapshot.services.log = svc_log;
        ctx->data.snapshot.services.user_data = &ctx->data;

        ctx->data.log_msg(PSYNET_UI_LOG_INFO, "psynet_ui context created");
        *out_ctx = ctx;
        return PSYNET_UI_OK;
    });
}

PSYNET_UI_API void PSYNET_UI_CALL psynet_ui_destroy(psynet_ui_context* ctx) {
    if (ctx == nullptr) return;
    try {
        ctx->data.log_msg(PSYNET_UI_LOG_INFO, "psynet_ui context destroyed");
        const psynet_ui_free_fn free_fn = ctx->data.free_fn;
        void* alloc_user = ctx->data.alloc_user_data;
        ctx->~psynet_ui_context();
        free_fn(static_cast<void*>(ctx), alloc_user);
    } catch (...) {
        // Never allow exceptions across the C ABI boundary.
    }
}

PSYNET_UI_API const char* PSYNET_UI_CALL psynet_ui_last_error(
    const psynet_ui_context* ctx,
    size_t* out_length) {
    if (ctx == nullptr) {
        if (out_length != nullptr) *out_length = 0u;
        return "";
    }
    if (out_length != nullptr) {
        *out_length = ctx->data.last_error_len;
    }
    return ctx->data.last_error;
}

PSYNET_UI_API psynet_ui_result PSYNET_UI_CALL psynet_ui_set_theme_json(
    psynet_ui_context* ctx,
    const char* game_json,
    size_t game_json_len,
    const char* player_json,
    size_t player_json_len) {
    return run_guard(ctx, true, [&]() -> psynet_ui_result {
        if (game_json_len == 0u && player_json_len == 0u) {
            return ctx->data.fail(PSYNET_UI_ERR_EMPTY_STRING, "Both game_json and player_json are empty");
        }
        std::string game_str;
        std::string player_str;
        psynet_ui_result r = validate_raw_str(game_json, game_json_len, false, "game_json", ctx, game_str);
        if (r != PSYNET_UI_OK) return r;
        r = validate_raw_str(player_json, player_json_len, false, "player_json", ctx, player_str);
        if (r != PSYNET_UI_OK) return r;

        const psynet_ui::ThemeLoadResult loaded = psynet_ui::resolve_theme(game_str, player_str);
        for (const psynet_ui::ThemeIssue& issue : loaded.issues) {
            std::string line = "theme[" + issue.layer + "] " + issue.key + ": " + issue.message;
            ctx->data.log_msg(PSYNET_UI_LOG_WARN, line);
        }
        if (!loaded.ok) {
            return ctx->data.fail(PSYNET_UI_ERR_THEME_PARSE,
                                  loaded.issues.empty() ? std::string("Theme JSON failed to parse")
                                                        : loaded.issues.front().message);
        }
        ctx->data.theme = loaded.theme;
        return PSYNET_UI_OK;
    });
}

PSYNET_UI_API psynet_ui_result PSYNET_UI_CALL psynet_ui_reset_theme(psynet_ui_context* ctx) {
    return run_guard(ctx, true, [&]() -> psynet_ui_result {
        ctx->data.theme = psynet_ui::default_theme();
        return PSYNET_UI_OK;
    });
}

PSYNET_UI_API psynet_ui_result PSYNET_UI_CALL psynet_ui_set_services(
    psynet_ui_context* ctx,
    const psynet_ui_services_desc* services) {
    return run_guard(ctx, true, [&]() -> psynet_ui_result {
        psynet_ui_services_desc desc;
        const psynet_ui_result r = read_versioned_struct(
            services, kHeaderSize, desc, nullptr, ctx, "psynet_ui_services_desc");
        if (r != PSYNET_UI_OK) return r;

        ServiceState next;
        next.copy_text_fn = desc.copy_text_fn;
        next.read_text_fn = desc.read_text_fn;
        next.load_setting_fn = desc.load_setting_fn;
        next.save_setting_fn = desc.save_setting_fn;
        next.open_link_fn = desc.open_link_fn;
        next.user_data = desc.user_data;
        ctx->data.services = next;

        psynet_ui::HostServices host_svc;
        host_svc.copy_text = (next.copy_text_fn != nullptr) ? svc_copy_text : nullptr;
        host_svc.read_text = (next.read_text_fn != nullptr) ? svc_read_text : nullptr;
        host_svc.load_setting = (next.load_setting_fn != nullptr) ? svc_load_setting : nullptr;
        host_svc.save_setting = (next.save_setting_fn != nullptr) ? svc_save_setting : nullptr;
        host_svc.open_link = (next.open_link_fn != nullptr) ? svc_open_link : nullptr;
        host_svc.log = nullptr;
        host_svc.user_data = &ctx->data.services;
        ctx->data.snapshot.services = host_svc;
        return PSYNET_UI_OK;
    });
}

PSYNET_UI_API psynet_ui_result PSYNET_UI_CALL psynet_ui_set_session(
    psynet_ui_context* ctx,
    const psynet_ui_session_desc* session) {
    return run_guard(ctx, true, [&]() -> psynet_ui_result {
        psynet_ui_session_desc desc;
        psynet_ui_result r = read_versioned_struct(
            session, offsetof(psynet_ui_session_desc, room_code), desc, nullptr, ctx, "psynet_ui_session_desc");
        if (r != PSYNET_UI_OK) return r;

        psynet_ui::SessionSnapshot next;
        if (!to_connection_state(desc.connection, next.connection)) {
            return ctx->data.fail(PSYNET_UI_ERR_INVALID_ARGUMENT, "Invalid connection state");
        }
        next.is_host = (desc.is_host != 0u);
        r = validate_str_view(desc.room_code, false, "session.room_code", ctx, next.room_code);
        if (r != PSYNET_UI_OK) return r;
        r = validate_str_view(desc.failure_reason, false, "session.failure_reason", ctx, next.failure_reason);
        if (r != PSYNET_UI_OK) return r;
        next.relay_ping_ms = static_cast<int>(desc.relay_ping_ms);
        next.max_players = static_cast<int>(desc.max_players);

        std::vector<psynet_ui_player_entry> c_players;
        r = read_versioned_array(desc.players, desc.player_count, offsetof(psynet_ui_player_entry, role),
                                 c_players, ctx, "psynet_ui_player_entry");
        if (r != PSYNET_UI_OK) return r;

        next.players.reserve(c_players.size());
        for (const psynet_ui_player_entry& cp : c_players) {
            psynet_ui::PlayerEntry p;
            r = validate_str_view(cp.id, false, "player.id", ctx, p.id);
            if (r != PSYNET_UI_OK) return r;
            r = validate_str_view(cp.name, false, "player.name", ctx, p.name);
            if (r != PSYNET_UI_OK) return r;
            r = validate_str_view(cp.role, false, "player.role", ctx, p.role);
            if (r != PSYNET_UI_OK) return r;
            r = validate_str_view(cp.location, false, "player.location", ctx, p.location);
            if (r != PSYNET_UI_OK) return r;
            p.team = static_cast<int>(cp.team);
            p.score = static_cast<int>(cp.score);
            p.ping_ms = static_cast<int>(cp.ping_ms);
            p.is_host = (cp.is_host != 0u);
            p.is_local = (cp.is_local != 0u);
            p.alive = (cp.alive != 0u);
            p.ready = (cp.ready != 0u);
            next.players.push_back(std::move(p));
        }

        ctx->data.snapshot.session = std::move(next);
        return PSYNET_UI_OK;
    });
}

PSYNET_UI_API psynet_ui_result PSYNET_UI_CALL psynet_ui_set_tabs(
    psynet_ui_context* ctx,
    const psynet_ui_menu_tab* tabs,
    size_t tab_count) {
    return run_guard(ctx, true, [&]() -> psynet_ui_result {
        std::vector<psynet_ui_menu_tab> c_tabs;
        psynet_ui_result r = read_versioned_array(
            tabs, tab_count, offsetof(psynet_ui_menu_tab, host_only), c_tabs, ctx, "psynet_ui_menu_tab");
        if (r != PSYNET_UI_OK) return r;

        std::vector<psynet_ui::MenuTab> next_tabs;
        next_tabs.reserve(c_tabs.size());
        for (const psynet_ui_menu_tab& ct : c_tabs) {
            psynet_ui::MenuTab tab;
            r = validate_str_view(ct.id, true, "tab.id", ctx, tab.id);
            if (r != PSYNET_UI_OK) return r;
            r = validate_str_view(ct.label, true, "tab.label", ctx, tab.label);
            if (r != PSYNET_UI_OK) return r;
            tab.host_only = (ct.host_only != 0u);

            std::vector<psynet_ui_menu_row> c_rows;
            r = read_versioned_array(ct.rows, ct.row_count, offsetof(psynet_ui_menu_row, description),
                                     c_rows, ctx, "psynet_ui_menu_row");
            if (r != PSYNET_UI_OK) return r;

            tab.rows.reserve(c_rows.size());
            for (const psynet_ui_menu_row& cr : c_rows) {
                psynet_ui::MenuRow row;
                r = validate_str_view(cr.id, true, "row.id", ctx, row.id);
                if (r != PSYNET_UI_OK) return r;
                r = validate_str_view(cr.label, true, "row.label", ctx, row.label);
                if (r != PSYNET_UI_OK) return r;
                r = validate_str_view(cr.description, false, "row.description", ctx, row.description);
                if (r != PSYNET_UI_OK) return r;
                r = validate_str_view(cr.value_text, false, "row.value_text", ctx, row.value_text);
                if (r != PSYNET_UI_OK) return r;
                r = validate_str_view(cr.group, false, "row.group", ctx, row.group);
                if (r != PSYNET_UI_OK) return r;
                r = validate_str_view(cr.shortcut, false, "row.shortcut", ctx, row.shortcut);
                if (r != PSYNET_UI_OK) return r;
                if (!to_row_tone(cr.tone, row.tone)) {
                    return ctx->data.fail(PSYNET_UI_ERR_INVALID_ARGUMENT, "Invalid menu row tone");
                }
                row.host_only = (cr.host_only != 0u);
                row.risky = (cr.risky != 0u);
                row.needs_confirm = (cr.needs_confirm != 0u);
                row.disabled = (cr.disabled != 0u);
                row.hide_if_service_missing = (cr.hide_if_service_missing != 0u);
                r = validate_str_view(cr.disabled_reason, false, "row.disabled_reason", ctx, row.disabled_reason);
                if (r != PSYNET_UI_OK) return r;
                r = validate_str_view(cr.action_id, false, "row.action_id", ctx, row.action_id);
                if (r != PSYNET_UI_OK) return r;
                r = validate_str_view(cr.action_arg, false, "row.action_arg", ctx, row.action_arg);
                if (r != PSYNET_UI_OK) return r;
                r = validate_str_view(cr.required_service, false, "row.required_service", ctx, row.required_service);
                if (r != PSYNET_UI_OK) return r;
                tab.rows.push_back(std::move(row));
            }
            next_tabs.push_back(std::move(tab));
        }

        ctx->data.snapshot.tabs = std::move(next_tabs);
        return PSYNET_UI_OK;
    });
}

PSYNET_UI_API psynet_ui_result PSYNET_UI_CALL psynet_ui_set_catalog(
    psynet_ui_context* ctx,
    const psynet_ui_catalog_desc* catalog) {
    return run_guard(ctx, true, [&]() -> psynet_ui_result {
        psynet_ui_catalog_desc desc;
        psynet_ui_result r = read_versioned_struct(
            catalog, kHeaderSize, desc, nullptr, ctx, "psynet_ui_catalog_desc");
        if (r != PSYNET_UI_OK) return r;

        psynet_ui::CatalogSnapshot next;

        std::vector<psynet_ui_mode_entry> c_modes;
        r = read_versioned_array(desc.modes, desc.mode_count, offsetof(psynet_ui_mode_entry, description),
                                 c_modes, ctx, "psynet_ui_mode_entry");
        if (r != PSYNET_UI_OK) return r;
        for (const psynet_ui_mode_entry& cm : c_modes) {
            psynet_ui::ModeEntry m;
            r = validate_str_view(cm.id, false, "mode.id", ctx, m.id);
            if (r != PSYNET_UI_OK) return r;
            r = validate_str_view(cm.name, false, "mode.name", ctx, m.name);
            if (r != PSYNET_UI_OK) return r;
            r = validate_str_view(cm.description, false, "mode.description", ctx, m.description);
            if (r != PSYNET_UI_OK) return r;
            m.min_players = static_cast<int>(cm.min_players);
            m.max_players = static_cast<int>(cm.max_players);
            if (!to_accent(cm.accent, m.accent)) {
                return ctx->data.fail(PSYNET_UI_ERR_INVALID_ARGUMENT, "Invalid mode accent");
            }
            next.modes.push_back(std::move(m));
        }

        std::vector<psynet_ui_world_entry> c_worlds;
        r = read_versioned_array(desc.worlds, desc.world_count, offsetof(psynet_ui_world_entry, group),
                                 c_worlds, ctx, "psynet_ui_world_entry");
        if (r != PSYNET_UI_OK) return r;
        for (const psynet_ui_world_entry& cw : c_worlds) {
            psynet_ui::WorldEntry w;
            r = validate_str_view(cw.id, false, "world.id", ctx, w.id);
            if (r != PSYNET_UI_OK) return r;
            r = validate_str_view(cw.name, false, "world.name", ctx, w.name);
            if (r != PSYNET_UI_OK) return r;
            r = validate_str_view(cw.group, false, "world.group", ctx, w.group);
            if (r != PSYNET_UI_OK) return r;
            w.available = (cw.available != 0u);
            next.worlds.push_back(std::move(w));
        }

        std::vector<psynet_ui_character_entry> c_chars;
        r = read_versioned_array(desc.characters, desc.character_count, offsetof(psynet_ui_character_entry, group),
                                 c_chars, ctx, "psynet_ui_character_entry");
        if (r != PSYNET_UI_OK) return r;
        for (const psynet_ui_character_entry& cc : c_chars) {
            psynet_ui::CharacterEntry ch;
            r = validate_str_view(cc.id, false, "character.id", ctx, ch.id);
            if (r != PSYNET_UI_OK) return r;
            r = validate_str_view(cc.name, false, "character.name", ctx, ch.name);
            if (r != PSYNET_UI_OK) return r;
            r = validate_str_view(cc.group, false, "character.group", ctx, ch.group);
            if (r != PSYNET_UI_OK) return r;
            ch.active = (cc.active != 0u);
            next.characters.push_back(std::move(ch));
        }

        std::vector<psynet_ui_save_slot_entry> c_slots;
        r = read_versioned_array(desc.save_slots, desc.save_slot_count, offsetof(psynet_ui_save_slot_entry, summary),
                                 c_slots, ctx, "psynet_ui_save_slot_entry");
        if (r != PSYNET_UI_OK) return r;
        for (const psynet_ui_save_slot_entry& cs : c_slots) {
            psynet_ui::SaveSlotEntry s;
            r = validate_str_view(cs.id, false, "save_slot.id", ctx, s.id);
            if (r != PSYNET_UI_OK) return r;
            r = validate_str_view(cs.label, false, "save_slot.label", ctx, s.label);
            if (r != PSYNET_UI_OK) return r;
            r = validate_str_view(cs.summary, false, "save_slot.summary", ctx, s.summary);
            if (r != PSYNET_UI_OK) return r;
            s.empty = (cs.empty != 0u);
            next.save_slots.push_back(std::move(s));
        }

        std::vector<psynet_ui_rule_entry> c_rules;
        r = read_versioned_array(desc.rules, desc.rule_count, offsetof(psynet_ui_rule_entry, value_text),
                                 c_rules, ctx, "psynet_ui_rule_entry");
        if (r != PSYNET_UI_OK) return r;
        for (const psynet_ui_rule_entry& cr : c_rules) {
            psynet_ui::RuleEntry rule;
            r = validate_str_view(cr.id, false, "rule.id", ctx, rule.id);
            if (r != PSYNET_UI_OK) return r;
            r = validate_str_view(cr.label, false, "rule.label", ctx, rule.label);
            if (r != PSYNET_UI_OK) return r;
            r = validate_str_view(cr.value_text, false, "rule.value_text", ctx, rule.value_text);
            if (r != PSYNET_UI_OK) return r;
            r = validate_str_view(cr.description, false, "rule.description", ctx, rule.description);
            if (r != PSYNET_UI_OK) return r;
            if (!to_row_tone(cr.tone, rule.tone)) {
                return ctx->data.fail(PSYNET_UI_ERR_INVALID_ARGUMENT, "Invalid rule tone");
            }
            rule.host_only = (cr.host_only != 0u);
            rule.risky = (cr.risky != 0u);
            next.rules.push_back(std::move(rule));
        }

        ctx->data.snapshot.catalog = std::move(next);
        return PSYNET_UI_OK;
    });
}

PSYNET_UI_API psynet_ui_result PSYNET_UI_CALL psynet_ui_set_hud(
    psynet_ui_context* ctx,
    const psynet_ui_hud_desc* hud) {
    return run_guard(ctx, true, [&]() -> psynet_ui_result {
        psynet_ui_hud_desc desc;
        psynet_ui_result r = read_versioned_struct(hud, kHeaderSize, desc, nullptr, ctx, "psynet_ui_hud_desc");
        if (r != PSYNET_UI_OK) return r;

        psynet_ui::HudSnapshot next;
        next.fps = static_cast<int>(desc.fps);
        r = validate_str_view(desc.status_text, false, "hud.status_text", ctx, next.status_text);
        if (r != PSYNET_UI_OK) return r;
        r = validate_str_view(desc.roster_title, false, "hud.roster_title", ctx, next.roster_title);
        if (r != PSYNET_UI_OK) return r;

        if (desc.mode_panel != nullptr) {
            psynet_ui_mode_panel_desc mp;
            r = read_versioned_struct(desc.mode_panel, offsetof(psynet_ui_mode_panel_desc, role_banner),
                                      mp, nullptr, ctx, "psynet_ui_mode_panel_desc");
            if (r != PSYNET_UI_OK) return r;
            next.mode_panel.visible = (mp.visible != 0u);
            next.mode_panel.center_alert_persist_in_photo_mode = (mp.center_alert_persist_in_photo_mode != 0u);
            next.mode_panel.show_radar = (mp.show_radar != 0u);
            next.mode_panel.photo_mode = (mp.photo_mode != 0u);
            if (!to_accent(mp.accent, next.mode_panel.accent)) {
                return ctx->data.fail(PSYNET_UI_ERR_INVALID_ARGUMENT, "Invalid mode panel accent");
            }
            r = validate_str_view(mp.title, false, "mode_panel.title", ctx, next.mode_panel.title);
            if (r != PSYNET_UI_OK) return r;
            r = validate_str_view(mp.subtitle, false, "mode_panel.subtitle", ctx, next.mode_panel.subtitle);
            if (r != PSYNET_UI_OK) return r;
            r = validate_str_view(mp.role_banner, false, "mode_panel.role_banner", ctx, next.mode_panel.role_banner);
            if (r != PSYNET_UI_OK) return r;
            r = validate_str_view(mp.center_alert, false, "mode_panel.center_alert", ctx, next.mode_panel.center_alert);
            if (r != PSYNET_UI_OK) return r;
            next.mode_panel.progress_fraction = mp.progress_fraction;
            r = validate_str_view(mp.progress_label, false, "mode_panel.progress_label", ctx,
                                  next.mode_panel.progress_label);
            if (r != PSYNET_UI_OK) return r;
            next.mode_panel.local_rank_index = static_cast<int>(mp.local_rank_index);

            if (mp.scoreboard_line_count > 0u) {
                if (mp.scoreboard_lines == nullptr) {
                    return ctx->data.fail(PSYNET_UI_ERR_NULL_POINTER, "Null scoreboard_lines pointer");
                }
                for (std::size_t i = 0u; i < mp.scoreboard_line_count; ++i) {
                    std::string line;
                    r = validate_str_view(mp.scoreboard_lines[i], false, "mode_panel.scoreboard_lines", ctx, line);
                    if (r != PSYNET_UI_OK) return r;
                    next.mode_panel.scoreboard_lines.push_back(std::move(line));
                }
            }
            r = validate_str_view(mp.hotkey_strip, false, "mode_panel.hotkey_strip", ctx, next.mode_panel.hotkey_strip);
            if (r != PSYNET_UI_OK) return r;
            next.mode_panel.crosshair = static_cast<int>(mp.crosshair);
            next.mode_panel.crosshair_fill = mp.crosshair_fill;
            next.mode_panel.radar_heading_x = mp.radar_heading_x;
            next.mode_panel.radar_heading_y = mp.radar_heading_y;
            r = validate_str_view(mp.radar_footer, false, "mode_panel.radar_footer", ctx, next.mode_panel.radar_footer);
            if (r != PSYNET_UI_OK) return r;

            std::vector<psynet_ui_radar_blip> c_blips;
            r = read_versioned_array(mp.radar_blips, mp.radar_blip_count, offsetof(psynet_ui_radar_blip, is_ping),
                                     c_blips, ctx, "psynet_ui_radar_blip");
            if (r != PSYNET_UI_OK) return r;
            for (const psynet_ui_radar_blip& cb : c_blips) {
                psynet_ui::RadarBlip blip;
                blip.rel_x = cb.rel_x;
                blip.rel_y = cb.rel_y;
                blip.dist_meters = cb.dist_meters;
                if (!to_radar_blip_kind(cb.kind, blip.kind)) {
                    return ctx->data.fail(PSYNET_UI_ERR_INVALID_ARGUMENT, "Invalid radar blip kind");
                }
                blip.is_ping = (cb.is_ping != 0u);
                blip.is_seeker = (cb.is_seeker != 0u);
                blip.is_player = (cb.is_player != 0u);
                r = validate_str_view(cb.label, false, "radar_blip.label", ctx, blip.label);
                if (r != PSYNET_UI_OK) return r;
                next.mode_panel.radar_blips.push_back(std::move(blip));
            }
        }

        std::vector<psynet_ui_toast> c_toasts;
        r = read_versioned_array(desc.toasts, desc.toast_count, offsetof(psynet_ui_toast, age_sec),
                                 c_toasts, ctx, "psynet_ui_toast");
        if (r != PSYNET_UI_OK) return r;
        for (const psynet_ui_toast& ct : c_toasts) {
            psynet_ui::HudToast toast;
            r = validate_str_view(ct.text, false, "toast.text", ctx, toast.text);
            if (r != PSYNET_UI_OK) return r;
            if (!to_message_kind(ct.kind, toast.kind)) {
                return ctx->data.fail(PSYNET_UI_ERR_INVALID_ARGUMENT, "Invalid toast message kind");
            }
            toast.age_sec = ct.age_sec;
            toast.duration_sec = ct.duration_sec;
            r = validate_str_view(ct.sender, false, "toast.sender", ctx, toast.sender);
            if (r != PSYNET_UI_OK) return r;
            next.toasts.push_back(std::move(toast));
        }

        if (desc.chat != nullptr) {
            psynet_ui_chat_desc ch;
            r = read_versioned_struct(desc.chat, offsetof(psynet_ui_chat_desc, ghost_suffix),
                                      ch, nullptr, ctx, "psynet_ui_chat_desc");
            if (r != PSYNET_UI_OK) return r;
            next.chat.open = (ch.open != 0u);
            next.chat.mask_input = (ch.mask_input != 0u);
            next.chat.is_command_mode = (ch.is_command_mode != 0u);
            r = validate_str_view(ch.prompt_title, false, "chat.prompt_title", ctx, next.chat.prompt_title);
            if (r != PSYNET_UI_OK) return r;
            r = validate_str_view(ch.input_text, false, "chat.input_text", ctx, next.chat.input_text);
            if (r != PSYNET_UI_OK) return r;
            r = validate_str_view(ch.ghost_suffix, false, "chat.ghost_suffix", ctx, next.chat.ghost_suffix);
            if (r != PSYNET_UI_OK) return r;
            r = validate_str_view(ch.hint_line, false, "chat.hint_line", ctx, next.chat.hint_line);
            if (r != PSYNET_UI_OK) return r;
            next.chat.autocomplete_index = static_cast<int>(ch.autocomplete_index);

            if (ch.autocomplete_match_count > 0u) {
                if (ch.autocomplete_matches == nullptr) {
                    return ctx->data.fail(PSYNET_UI_ERR_NULL_POINTER, "Null chat autocomplete_matches pointer");
                }
                for (std::size_t i = 0u; i < ch.autocomplete_match_count; ++i) {
                    std::string s;
                    r = validate_str_view(ch.autocomplete_matches[i], false, "chat.autocomplete_matches", ctx, s);
                    if (r != PSYNET_UI_OK) return r;
                    next.chat.autocomplete_matches.push_back(std::move(s));
                }
            }
            if (ch.recent_line_count > 0u) {
                if (ch.recent_lines == nullptr) {
                    return ctx->data.fail(PSYNET_UI_ERR_NULL_POINTER, "Null chat recent_lines pointer");
                }
                for (std::size_t i = 0u; i < ch.recent_line_count; ++i) {
                    std::string s;
                    r = validate_str_view(ch.recent_lines[i], false, "chat.recent_lines", ctx, s);
                    if (r != PSYNET_UI_OK) return r;
                    next.chat.recent_lines.push_back(std::move(s));
                }
            }
            if (ch.recent_kind_count > 0u) {
                if (ch.recent_kinds == nullptr) {
                    return ctx->data.fail(PSYNET_UI_ERR_NULL_POINTER, "Null chat recent_kinds pointer");
                }
                for (std::size_t i = 0u; i < ch.recent_kind_count; ++i) {
                    psynet_ui::MessageKind kind = psynet_ui::MessageKind::Info;
                    if (!to_message_kind(ch.recent_kinds[i], kind)) {
                        return ctx->data.fail(PSYNET_UI_ERR_INVALID_ARGUMENT, "Invalid chat message kind");
                    }
                    next.chat.recent_kinds.push_back(kind);
                }
            }
            if (ch.recent_sender_count > 0u) {
                if (ch.recent_senders == nullptr) {
                    return ctx->data.fail(PSYNET_UI_ERR_NULL_POINTER, "Null chat recent_senders pointer");
                }
                for (std::size_t i = 0u; i < ch.recent_sender_count; ++i) {
                    std::string s;
                    r = validate_str_view(ch.recent_senders[i], false, "chat.recent_senders", ctx, s);
                    if (r != PSYNET_UI_OK) return r;
                    next.chat.recent_senders.push_back(std::move(s));
                }
            }
        }

        std::vector<psynet_ui_safe_zone> c_zones;
        r = read_versioned_array(desc.safe_zones, desc.safe_zone_count, sizeof(psynet_ui_safe_zone),
                                 c_zones, ctx, "psynet_ui_safe_zone");
        if (r != PSYNET_UI_OK) return r;
        for (const psynet_ui_safe_zone& cz : c_zones) {
            psynet_ui::SafeZone zone;
            r = validate_str_view(cz.name, false, "safe_zone.name", ctx, zone.name);
            if (r != PSYNET_UI_OK) return r;
            if (!to_safe_zone_kind(cz.kind, zone.kind)) {
                return ctx->data.fail(PSYNET_UI_ERR_INVALID_ARGUMENT, "Invalid safe zone kind");
            }
            zone.x_frac = cz.x_frac;
            zone.y_frac = cz.y_frac;
            zone.w_frac = cz.w_frac;
            zone.h_frac = cz.h_frac;
            next.safe_zones.zones.push_back(std::move(zone));
        }

        ctx->data.snapshot.hud = std::move(next);
        return PSYNET_UI_OK;
    });
}

PSYNET_UI_API psynet_ui_result PSYNET_UI_CALL psynet_ui_push_action_updates(
    psynet_ui_context* ctx,
    const psynet_ui_action_status* updates,
    size_t update_count) {
    return run_guard(ctx, true, [&]() -> psynet_ui_result {
        std::vector<psynet_ui_action_status> c_updates;
        psynet_ui_result r = read_versioned_array(updates, update_count,
                                                  offsetof(psynet_ui_action_status, action_id),
                                                  c_updates, ctx, "psynet_ui_action_status");
        if (r != PSYNET_UI_OK) return r;

        std::vector<psynet_ui::ActionStatus> parsed;
        parsed.reserve(c_updates.size());
        for (const psynet_ui_action_status& cu : c_updates) {
            psynet_ui::ActionStatus st;
            st.request_id = cu.request_id;
            if (!to_action_state(cu.state, st.state)) {
                return ctx->data.fail(PSYNET_UI_ERR_INVALID_ARGUMENT, "Invalid action status state");
            }
            r = validate_str_view(cu.action_id, false, "action_status.action_id", ctx, st.action_id);
            if (r != PSYNET_UI_OK) return r;
            r = validate_str_view(cu.message, false, "action_status.message", ctx, st.message);
            if (r != PSYNET_UI_OK) return r;
            parsed.push_back(std::move(st));
        }
        ctx->data.bridge.apply_action_updates(parsed);
        return PSYNET_UI_OK;
    });
}

PSYNET_UI_API psynet_ui_result PSYNET_UI_CALL psynet_ui_set_panel(
    psynet_ui_context* ctx,
    uint32_t panel_kind) {
    return run_guard(ctx, true, [&]() -> psynet_ui_result {
        psynet_ui::OverlayPanelKind panel = psynet_ui::OverlayPanelKind::None;
        if (!to_panel_kind(panel_kind, panel)) {
            return ctx->data.fail(PSYNET_UI_ERR_INVALID_ARGUMENT, "Invalid panel kind");
        }
        ctx->data.bridge.set_active_panel(panel);
        return PSYNET_UI_OK;
    });
}

PSYNET_UI_API psynet_ui_result PSYNET_UI_CALL psynet_ui_get_panel(
    const psynet_ui_context* ctx,
    uint32_t* out_panel_kind) {
    return run_const_guard(ctx, [&]() -> psynet_ui_result {
        if (out_panel_kind == nullptr) return PSYNET_UI_ERR_NULL_POINTER;
        *out_panel_kind = static_cast<uint32_t>(ctx->data.bridge.active_panel());
        return PSYNET_UI_OK;
    });
}

PSYNET_UI_API psynet_ui_result PSYNET_UI_CALL psynet_ui_set_roster_open(
    psynet_ui_context* ctx,
    uint8_t open) {
    return run_guard(ctx, true, [&]() -> psynet_ui_result {
        ctx->data.bridge.set_roster_open(open != 0u);
        return PSYNET_UI_OK;
    });
}

PSYNET_UI_API psynet_ui_result PSYNET_UI_CALL psynet_ui_select_tab(
    psynet_ui_context* ctx,
    int32_t tab_index) {
    return run_guard(ctx, true, [&]() -> psynet_ui_result {
        ctx->data.bridge.select_tab(static_cast<int>(tab_index), ctx->data.snapshot);
        return PSYNET_UI_OK;
    });
}

PSYNET_UI_API psynet_ui_result PSYNET_UI_CALL psynet_ui_move_selection(
    psynet_ui_context* ctx,
    int32_t delta) {
    return run_guard(ctx, true, [&]() -> psynet_ui_result {
        ctx->data.bridge.move_selection(static_cast<int>(delta), ctx->data.snapshot);
        return PSYNET_UI_OK;
    });
}

PSYNET_UI_API psynet_ui_result PSYNET_UI_CALL psynet_ui_activate_selected(
    psynet_ui_context* ctx,
    uint32_t action_kind,
    const char* target_id,
    size_t target_id_len,
    const char* value,
    size_t value_len,
    psynet_ui_action_status* out_status) {
    return run_guard(ctx, true, [&]() -> psynet_ui_result {
        psynet_ui::OverlayActionKind kind = psynet_ui::OverlayActionKind::CustomGameAction;
        if (!to_action_kind(action_kind, kind)) {
            return ctx->data.fail(PSYNET_UI_ERR_INVALID_ARGUMENT, "Invalid action kind");
        }
        std::string target_str;
        std::string value_str;
        psynet_ui_result r = validate_raw_str(target_id, target_id_len, false, "target_id", ctx, target_str);
        if (r != PSYNET_UI_OK) return r;
        r = validate_raw_str(value, value_len, false, "value", ctx, value_str);
        if (r != PSYNET_UI_OK) return r;

        CActionHost host(ctx);
        const psynet_ui::ActionStatus st =
            ctx->data.bridge.activate_selected(ctx->data.snapshot, host, kind, target_str, value_str);
        if (out_status != nullptr) {
            return fill_action_status_output(ctx, st, out_status);
        }
        return PSYNET_UI_OK;
    });
}

PSYNET_UI_API psynet_ui_result PSYNET_UI_CALL psynet_ui_dispatch_action(
    psynet_ui_context* ctx,
    const psynet_ui_action* action,
    psynet_ui_action_status* out_status) {
    return run_guard(ctx, true, [&]() -> psynet_ui_result {
        if (ctx->data.action_fn == nullptr) {
            return ctx->data.fail(PSYNET_UI_ERR_NO_HOST_CALLBACK, "No host action callback registered");
        }
        psynet_ui_action desc;
        psynet_ui_result r = read_versioned_struct(
            action, offsetof(psynet_ui_action, arg), desc, nullptr, ctx, "psynet_ui_action");
        if (r != PSYNET_UI_OK) return r;

        psynet_ui::OverlayAction act;
        act.request_id = desc.request_id;
        if (!to_action_kind(desc.kind, act.kind)) {
            return ctx->data.fail(PSYNET_UI_ERR_INVALID_ARGUMENT, "Invalid action kind");
        }
        r = validate_str_view(desc.action_id, true, "action.action_id", ctx, act.action_id);
        if (r != PSYNET_UI_OK) return r;
        r = validate_str_view(desc.arg, false, "action.arg", ctx, act.arg);
        if (r != PSYNET_UI_OK) return r;
        r = validate_str_view(desc.target_id, false, "action.target_id", ctx, act.target_id);
        if (r != PSYNET_UI_OK) return r;
        r = validate_str_view(desc.value, false, "action.value", ctx, act.value);
        if (r != PSYNET_UI_OK) return r;
        act.confirmed = (desc.confirmed != 0u);

        CActionHost host(ctx);
        const psynet_ui::ActionStatus st = ctx->data.bridge.dispatch_action(std::move(act), host);
        if (out_status != nullptr) {
            return fill_action_status_output(ctx, st, out_status);
        }
        return PSYNET_UI_OK;
    });
}

PSYNET_UI_API psynet_ui_result PSYNET_UI_CALL psynet_ui_get_latest_status(
    const psynet_ui_context* ctx,
    psynet_ui_action_status* out_status) {
    return run_const_guard(ctx, [&]() -> psynet_ui_result {
        if (out_status == nullptr) return PSYNET_UI_ERR_NULL_POINTER;
        StructHeader hdr{0u, 0u};
        std::memcpy(&hdr, static_cast<const void*>(out_status), sizeof(hdr));
        if (hdr.struct_version == 0u || hdr.struct_version > PSYNET_UI_STRUCT_VERSION_1) {
            return PSYNET_UI_ERR_UNSUPPORTED_STRUCT_VERSION;
        }
        if (hdr.struct_size < offsetof(psynet_ui_action_status, action_id) ||
            hdr.struct_size > sizeof(psynet_ui_action_status)) {
            return PSYNET_UI_ERR_STRUCT_SIZE_MISMATCH;
        }
        const psynet_ui::ActionStatus& st = ctx->data.bridge.latest_status();
        psynet_ui_action_status value;
        std::memset(&value, 0, sizeof(value));
        value.struct_size = hdr.struct_size;
        value.struct_version = PSYNET_UI_STRUCT_VERSION_1;
        value.request_id = st.request_id;
        value.state = static_cast<uint32_t>(st.state);
        value.action_id = psynet_ui_str_view{st.action_id.c_str(), st.action_id.size()};
        value.message = psynet_ui_str_view{st.message.c_str(), st.message.size()};
        std::memcpy(static_cast<void*>(out_status), static_cast<const void*>(&value), hdr.struct_size);
        return PSYNET_UI_OK;
    });
}

PSYNET_UI_API psynet_ui_result PSYNET_UI_CALL psynet_ui_build_frame(
    psynet_ui_context* ctx,
    const psynet_ui_frame_desc* frame_desc,
    psynet_ui_draw_list_view* out_draw_list) {
    return run_guard(ctx, true, [&]() -> psynet_ui_result {
        psynet_ui_frame_desc fd;
        std::size_t copied_bytes = 0u;
        psynet_ui_result r = read_versioned_struct(frame_desc, offsetof(psynet_ui_frame_desc, ui_scale_percent),
                                                   fd, &copied_bytes, ctx, "psynet_ui_frame_desc");
        if (r != PSYNET_UI_OK) return r;
        if (out_draw_list == nullptr) {
            return ctx->data.fail(PSYNET_UI_ERR_NULL_POINTER, "Null output pointer for psynet_ui_draw_list_view");
        }
        if (fd.screen_w <= 0 || fd.screen_h <= 0) {
            return ctx->data.fail(PSYNET_UI_ERR_INVALID_ARGUMENT, "screen_w and screen_h must be positive");
        }

        const int ui_scale_pct = (fd.ui_scale_percent == 0) ? 100 : static_cast<int>(fd.ui_scale_percent);
        const float modal_open_sec =
            (copied_bytes <= offsetof(psynet_ui_frame_desc, modal_open_sec)) ? 1.0f : fd.modal_open_sec;

        psynet_ui::OverlayFrameState frame = ctx->data.bridge.build_frame(
            ctx->data.snapshot, static_cast<int>(fd.screen_w), static_cast<int>(fd.screen_h),
            ui_scale_pct, fd.time_sec);
        frame.modal_open_sec = modal_open_sec;

        ctx->data.last_capture = psynet_ui::compute_input_capture(frame);

        const psynet_ui::DrawList dl = psynet_ui::build_overlay_draw_list(frame, ctx->data.theme);
        const std::size_t cmd_count = dl.commands.size();

        ctx->data.draw_cmds.clear();
        ctx->data.frame_arena.clear();
        ctx->data.cmd_text_spans.clear();
        ctx->data.cmd_role_spans.clear();

        if (!ctx->data.draw_cmds.reserve(cmd_count)) {
            return ctx->data.fail(PSYNET_UI_ERR_OUT_OF_MEMORY, "Failed to allocate draw command buffer");
        }
        ctx->data.cmd_text_spans.resize(cmd_count);
        ctx->data.cmd_role_spans.resize(cmd_count);

        for (std::size_t i = 0u; i < cmd_count; ++i) {
            const psynet_ui::DrawCommand& src = dl.commands[i];
            psynet_ui_draw_cmd dst;
            std::memset(&dst, 0, sizeof(dst));
            dst.struct_size = static_cast<uint32_t>(sizeof(dst));
            dst.struct_version = PSYNET_UI_STRUCT_VERSION_1;
            dst.kind = static_cast<uint32_t>(src.kind);
            dst.color_token = static_cast<uint32_t>(src.color.token);
            const psynet_ui::Color rgba = psynet_ui::resolve_color(src.color, ctx->data.theme);
            dst.color_r = rgba.r;
            dst.color_g = rgba.g;
            dst.color_b = rgba.b;
            dst.color_a = rgba.a;
            dst.rect_x = src.rect.x;
            dst.rect_y = src.rect.y;
            dst.rect_w = src.rect.w;
            dst.rect_h = src.rect.h;
            dst.x0 = src.x0;
            dst.y0 = src.y0;
            dst.x1 = src.x1;
            dst.y1 = src.y1;
            dst.x2 = src.x2;
            dst.y2 = src.y2;
            dst.radius = src.radius;
            dst.thickness = src.thickness;
            dst.segments = static_cast<int32_t>(src.segments);
            dst.font_size = src.font_size;
            dst.bold = src.bold ? 1u : 0u;
            dst.shadow = src.shadow ? 1u : 0u;

            if (!append_arena_string(ctx->data.frame_arena, src.text, ctx->data.cmd_text_spans[i]) ||
                !append_arena_string(ctx->data.frame_arena, src.role, ctx->data.cmd_role_spans[i])) {
                return ctx->data.fail(PSYNET_UI_ERR_OUT_OF_MEMORY, "Failed to allocate draw command string arena");
            }
            ctx->data.draw_cmds.data[i] = dst;
        }
        ctx->data.draw_cmds.count = cmd_count;

        // Resolve arena pointers only after the arena buffer can no longer reallocate.
        for (std::size_t i = 0u; i < cmd_count; ++i) {
            const SpanRef& ts = ctx->data.cmd_text_spans[i];
            const SpanRef& rs = ctx->data.cmd_role_spans[i];
            ctx->data.draw_cmds.data[i].text = psynet_ui_str_view{ctx->data.frame_arena.data + ts.offset, ts.length};
            ctx->data.draw_cmds.data[i].role = psynet_ui_str_view{ctx->data.frame_arena.data + rs.offset, rs.length};
        }

        psynet_ui_draw_list_view view;
        std::memset(&view, 0, sizeof(view));
        view.commands = (cmd_count > 0u) ? ctx->data.draw_cmds.data : nullptr;
        view.command_count = cmd_count;
        view.command_stride = sizeof(psynet_ui_draw_cmd);
        view.screen_w = static_cast<int32_t>(dl.screen_w);
        view.screen_h = static_cast<int32_t>(dl.screen_h);
        view.ui_scale = dl.ui_scale;
        view.layout_w = dl.layout_w;
        view.layout_h = dl.layout_h;
        view.capture_keyboard = ctx->data.last_capture.keyboard ? 1u : 0u;
        view.capture_mouse = ctx->data.last_capture.mouse ? 1u : 0u;
        view.capture_controller = ctx->data.last_capture.controller ? 1u : 0u;
        view.capture_text_input = ctx->data.last_capture.text_input ? 1u : 0u;

        return write_versioned_struct(out_draw_list, offsetof(psynet_ui_draw_list_view, command_stride),
                                      view, ctx, "psynet_ui_draw_list_view");
    });
}

PSYNET_UI_API psynet_ui_result PSYNET_UI_CALL psynet_ui_get_input_capture(
    const psynet_ui_context* ctx,
    psynet_ui_input_capture* out_capture) {
    return run_const_guard(ctx, [&]() -> psynet_ui_result {
        if (out_capture == nullptr) return PSYNET_UI_ERR_NULL_POINTER;
        StructHeader hdr{0u, 0u};
        std::memcpy(&hdr, static_cast<const void*>(out_capture), sizeof(hdr));
        if (hdr.struct_version == 0u || hdr.struct_version > PSYNET_UI_STRUCT_VERSION_1) {
            return PSYNET_UI_ERR_UNSUPPORTED_STRUCT_VERSION;
        }
        if (hdr.struct_size < sizeof(psynet_ui_input_capture) ||
            hdr.struct_size > sizeof(psynet_ui_input_capture)) {
            return PSYNET_UI_ERR_STRUCT_SIZE_MISMATCH;
        }
        psynet_ui_input_capture cap;
        std::memset(&cap, 0, sizeof(cap));
        cap.struct_size = hdr.struct_size;
        cap.struct_version = PSYNET_UI_STRUCT_VERSION_1;
        cap.keyboard = ctx->data.last_capture.keyboard ? 1u : 0u;
        cap.mouse = ctx->data.last_capture.mouse ? 1u : 0u;
        cap.controller = ctx->data.last_capture.controller ? 1u : 0u;
        cap.text_input = ctx->data.last_capture.text_input ? 1u : 0u;
        std::memcpy(static_cast<void*>(out_capture), static_cast<const void*>(&cap), hdr.struct_size);
        return PSYNET_UI_OK;
    });
}

} // extern "C"
