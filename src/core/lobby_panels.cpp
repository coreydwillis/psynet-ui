#include "psynet_ui/lobby_panels.h"

#include "psynet_ui/strings.h"

#include <algorithm>
#include <cctype>
#include <cstddef>
#include <cstdint>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace psynet_ui {

namespace {

constexpr const char* kPrefixRoom = "room:";
constexpr const char* kPrefixSaved = "saved:";
constexpr const char* kPrefixSrv = "srv:";
constexpr const char* kPrefixRecentSrv = "rsrv:";
constexpr const char* kPrefixKb = "kb:";

constexpr const char* kRowState = "state";
constexpr const char* kRowOptCode = "opt:code";
constexpr const char* kRowOptSearch = "opt:search";
constexpr const char* kRowOptFilter = "opt:filter";
constexpr const char* kRowOptSort = "opt:sort";
constexpr const char* kRowOptRefresh = "opt:refresh";
constexpr const char* kRowOptServer = "opt:server";

constexpr const char* kRowDetCheck = "det:check";
constexpr const char* kRowDetName = "det:name";
constexpr const char* kRowDetHost = "det:host";
constexpr const char* kRowDetMode = "det:mode";
constexpr const char* kRowDetWorld = "det:world";
constexpr const char* kRowDetPlayers = "det:players";
constexpr const char* kRowDetPing = "det:ping";
constexpr const char* kRowDetVersion = "det:ver";
constexpr const char* kRowDetServer = "det:srv";
constexpr const char* kRowDetPassword = "det:pw";
constexpr const char* kRowDetFingerprint = "det:fp";
constexpr const char* kRowDetJoin = "det:join";
constexpr const char* kRowDetFav = "det:fav";
constexpr const char* kRowDetBack = "det:back";

constexpr const char* kRowSrvCustom = "srv:custom";
constexpr const char* kRowSrvPingAll = "srv:ping";

constexpr const char* kRowCodeField = "code:field";
constexpr const char* kRowCodeClip = "code:clip";
constexpr const char* kRowCodeSubmit = "code:submit";
constexpr const char* kRowSearchField = "search:field";
constexpr const char* kRowPwField = "pw:field";
constexpr const char* kRowPwSubmit = "pw:submit";
constexpr const char* kRowSrvField = "srvin:field";
constexpr const char* kRowSrvSubmit = "srvin:submit";

constexpr const char* kRowDiscardKeep = "discard:keep";
constexpr const char* kRowDiscardConfirm = "discard:confirm";

constexpr const char* kActJoinRoom = "lobby.join_room";
constexpr const char* kActJoinDirect = "lobby.join_direct";
constexpr const char* kActRefresh = "lobby.refresh";
constexpr const char* kActLookup = "lobby.lookup";
constexpr const char* kActSelectServer = "lobby.select_server";
constexpr const char* kActPingServer = "lobby.ping_server";

constexpr const char* kFilterAll = "all";
constexpr const char* kFilterHideFull = "hide_full";
constexpr const char* kFilterOpenNoPw = "open_no_pw";

constexpr const char* kSortPlayers = "players";
constexpr const char* kSortName = "name";
constexpr const char* kSortPing = "ping";

constexpr std::size_t kMaxSettingBytes = 65536u;
constexpr std::size_t kMaxSearchBytes = 96u;
constexpr std::size_t kMaxServerBytes = 256u;
constexpr std::size_t kMaxPasswordBytes = 128u;

std::string ascii_lower(std::string_view in) {
    std::string out(in);
    for (char& ch : out) {
        if (ch >= 'A' && ch <= 'Z') {
            ch = static_cast<char>(ch - 'A' + 'a');
        }
    }
    return out;
}

bool ascii_iequals(std::string_view a, std::string_view b) {
    if (a.size() != b.size()) return false;
    for (std::size_t i = 0u; i < a.size(); ++i) {
        unsigned char ca = static_cast<unsigned char>(a[i]);
        unsigned char cb = static_cast<unsigned char>(b[i]);
        if (ca >= 'A' && ca <= 'Z') ca = static_cast<unsigned char>(ca - 'A' + 'a');
        if (cb >= 'A' && cb <= 'Z') cb = static_cast<unsigned char>(cb - 'A' + 'a');
        if (ca != cb) return false;
    }
    return true;
}

std::string trim_ascii(std::string_view in) {
    std::size_t start = 0u;
    std::size_t end = in.size();
    while (start < end && std::isspace(static_cast<unsigned char>(in[start])) != 0) ++start;
    while (end > start && std::isspace(static_cast<unsigned char>(in[end - 1u])) != 0) --end;
    return std::string(in.substr(start, end - start));
}

bool is_ascii_contains_ci(std::string_view haystack, std::string_view needle) {
    if (needle.empty()) return true;
    const std::string h = ascii_lower(haystack);
    const std::string n = ascii_lower(needle);
    return h.find(n) != std::string::npos;
}

std::string format_host_port(std::string_view host, std::uint16_t port) {
    if (host.empty()) return {};
    const bool is_v6 = (host.find(':') != std::string_view::npos) && host.front() != '[';
    std::string out;
    if (is_v6) {
        out.reserve(host.size() + 8u);
        out.push_back('[');
        out.append(host);
        out.push_back(']');
    } else {
        out.assign(host);
    }
    if (port > 0u) {
        out.push_back(':');
        out.append(std::to_string(static_cast<unsigned>(port)));
    }
    return out;
}

bool parse_server_address(std::string_view raw, std::uint16_t default_port, std::string& out_normalized) {
    const std::string trimmed = trim_ascii(raw);
    if (trimmed.empty() || trimmed.size() > kMaxServerBytes) return false;
    for (char ch : trimmed) {
        const unsigned char c = static_cast<unsigned char>(ch);
        if (c <= 0x20u || c >= 0x7Fu) return false;
    }
    if (trimmed.find('/') != std::string::npos || trimmed.find('@') != std::string::npos ||
        trimmed.find('#') != std::string::npos || trimmed.find('?') != std::string::npos) {
        return false;
    }
    // Check explicit host:port / [ipv6]:port via parse_invite, else append default port and retry.
    const bool has_colon = trimmed.find(':') != std::string::npos;
    if (has_colon) {
        std::string candidate = trimmed;
        if (trimmed.front() != '[' && trimmed.find(':', trimmed.find(':') + 1u) != std::string::npos) {
            // Bare IPv6 address without brackets or port.
            candidate = "[" + trimmed + "]:" + std::to_string(static_cast<unsigned>(default_port));
        }
        const InviteParseResult parsed = parse_invite(candidate);
        if (!parsed.ok || parsed.kind != InviteKind::DirectAddress || parsed.host.empty() || parsed.port == 0u) {
            return false;
        }
        out_normalized = format_host_port(parsed.host, parsed.port);
        return true;
    }
    const std::string with_port = trimmed + ":" + std::to_string(static_cast<unsigned>(default_port));
    const InviteParseResult parsed = parse_invite(with_port);
    if (!parsed.ok || parsed.kind != InviteKind::DirectAddress || parsed.host.empty()) {
        return false;
    }
    out_normalized = format_host_port(parsed.host, parsed.port);
    return true;
}

std::string normalize_server_or_raw(std::string_view raw, std::uint16_t default_port) {
    std::string norm;
    if (parse_server_address(raw, default_port, norm)) return norm;
    return trim_ascii(raw);
}

std::string sanitize_single_line(std::string_view input, std::size_t max_cp) {
    TextSanitizeOptions opts;
    opts.max_codepoints = max_cp;
    opts.max_combining_marks = 2;
    opts.allow_newlines = false;
    opts.strip_zero_width = true;
    opts.trim_whitespace = true;
    return sanitize_untrusted_text(input, opts);
}

std::string load_setting_str(const HostServices& services, const char* key) {
    if (!services.has_settings() || key == nullptr) return {};
    std::size_t cap = 4096u;
    for (int attempt = 0; attempt < 3; ++attempt) {
        std::string buf(cap, '\0');
        std::size_t out_len = 0u;
        const bool ok = services.load_setting(key, buf.data(), buf.size(), &out_len, services.user_data);
        if (ok && out_len <= buf.size()) {
            buf.resize(out_len);
            return buf;
        }
        if (out_len > buf.size() && out_len <= kMaxSettingBytes) {
            cap = out_len + 1u;
            continue;
        }
        return {};
    }
    return {};
}

bool save_setting_str(const HostServices& services, const char* key, const std::string& val) {
    if (!services.has_settings() || key == nullptr) return false;
    return services.save_setting(key, val.c_str(), services.user_data);
}

std::string serialize_saved_rooms(const std::vector<SavedRoom>& rooms) {
    std::string out;
    for (std::size_t i = 0u; i < rooms.size(); ++i) {
        if (i > 0u) out.push_back('\n');
        out.append(sanitize_single_line(rooms[i].code, 32u));
        out.push_back('@');
        out.append(sanitize_single_line(rooms[i].server_address, 256u));
        if (!rooms[i].name.empty()) {
            out.push_back('\t');
            out.append(sanitize_room_name(rooms[i].name));
        }
    }
    return out;
}

std::vector<SavedRoom> deserialize_saved_rooms(const std::string& text, std::size_t max_count,
                                               std::uint16_t default_port) {
    std::vector<SavedRoom> out;
    std::size_t pos = 0u;
    while (pos < text.size() && out.size() < max_count) {
        const std::size_t nl = text.find('\n', pos);
        const std::string_view line =
            (nl == std::string::npos) ? std::string_view(text).substr(pos)
                                      : std::string_view(text).substr(pos, nl - pos);
        pos = (nl == std::string::npos) ? text.size() : (nl + 1u);
        if (line.empty()) continue;

        const std::size_t tab = line.find('\t');
        const std::string_view target = (tab == std::string_view::npos) ? line : line.substr(0u, tab);
        const std::string_view name_part =
            (tab == std::string_view::npos) ? std::string_view{} : line.substr(tab + 1u);
        const std::size_t at = target.find('@');
        if (at == std::string_view::npos || at == 0u) continue;
        SavedRoom r;
        r.code = sanitize_single_line(target.substr(0u, at), 32u);
        if (!parse_server_address(target.substr(at + 1u), default_port, r.server_address)) continue;
        r.name = sanitize_room_name(name_part);
        if (r.code.empty()) continue;
        bool dup = false;
        for (const SavedRoom& existing : out) {
            if (existing.same_room(r)) {
                dup = true;
                break;
            }
        }
        if (!dup) out.push_back(std::move(r));
    }
    return out;
}

std::string serialize_servers(const std::vector<std::string>& servers) {
    std::string out;
    for (std::size_t i = 0u; i < servers.size(); ++i) {
        if (i > 0u) out.push_back('\n');
        out.append(sanitize_single_line(servers[i], 256u));
    }
    return out;
}

std::vector<std::string> deserialize_servers(const std::string& text, std::size_t max_count,
                                             std::uint16_t default_port) {
    std::vector<std::string> out;
    std::size_t pos = 0u;
    while (pos < text.size() && out.size() < max_count) {
        const std::size_t nl = text.find('\n', pos);
        const std::string_view line =
            (nl == std::string::npos) ? std::string_view(text).substr(pos)
                                      : std::string_view(text).substr(pos, nl - pos);
        pos = (nl == std::string::npos) ? text.size() : (nl + 1u);
        std::string norm;
        if (!parse_server_address(line, default_port, norm)) continue;
        bool dup = false;
        for (const std::string& existing : out) {
            if (ascii_iequals(existing, norm)) {
                dup = true;
                break;
            }
        }
        if (!dup) out.push_back(std::move(norm));
    }
    return out;
}

const char* filter_to_token(JoinFilter f) {
    switch (f) {
    case JoinFilter::HideFull: return kFilterHideFull;
    case JoinFilter::OpenNoPassword: return kFilterOpenNoPw;
    case JoinFilter::All:
    default: return kFilterAll;
    }
}

JoinFilter filter_from_token(const std::string& t) {
    if (t == kFilterHideFull) return JoinFilter::HideFull;
    if (t == kFilterOpenNoPw) return JoinFilter::OpenNoPassword;
    return JoinFilter::All;
}

const char* sort_to_token(JoinSort s) {
    switch (s) {
    case JoinSort::Players: return kSortPlayers;
    case JoinSort::Name: return kSortName;
    case JoinSort::Ping:
    default: return kSortPing;
    }
}

JoinSort sort_from_token(const std::string& t) {
    if (t == kSortPlayers) return JoinSort::Players;
    if (t == kSortName) return JoinSort::Name;
    return JoinSort::Ping;
}

const char* filter_label_id(JoinFilter f) {
    switch (f) {
    case JoinFilter::HideFull: return str_id::kLobbyOptFilterHideFull;
    case JoinFilter::OpenNoPassword: return str_id::kLobbyOptFilterOpenNoPw;
    case JoinFilter::All:
    default: return str_id::kLobbyOptFilterAll;
    }
}

const char* sort_label_id(JoinSort s) {
    switch (s) {
    case JoinSort::Players: return str_id::kLobbyOptSortPlayers;
    case JoinSort::Name: return str_id::kLobbyOptSortName;
    case JoinSort::Ping:
    default: return str_id::kLobbyOptSortPing;
    }
}

RoomVersionStatus effective_version_status(const RoomEntry& room, int local_protocol_version) {
    if (room.version_status != RoomVersionStatus::Compatible) return room.version_status;
    if (room.protocol_version > 0 && local_protocol_version > 0 &&
        room.protocol_version != local_protocol_version) {
        return (room.protocol_version > local_protocol_version) ? RoomVersionStatus::ClientNeedsUpdate
                                                                : RoomVersionStatus::HostNeedsUpdate;
    }
    return RoomVersionStatus::Compatible;
}

int room_effective_ping(const RoomEntry& room, int server_ping_ms) {
    if (room.is_local) return room.direct_ping_ms;
    if (server_ping_ms >= 0 && room.host_ping_ms >= 0) {
        return clamp_ping_ms(server_ping_ms + room.host_ping_ms);
    }
    return -1;
}

bool room_is_full(const RoomEntry& room) {
    return room.max_players > 0 && room.players >= room.max_players;
}

bool room_matches_search(const RoomEntry& room, std::string_view query) {
    if (query.empty()) return true;
    return is_ascii_contains_ci(room.name, query) || is_ascii_contains_ci(room.host_name, query) ||
           is_ascii_contains_ci(room.mode, query) || is_ascii_contains_ci(room.world, query) ||
           is_ascii_contains_ci(room.code, query);
}

bool room_matches_filter(const RoomEntry& room, JoinFilter filter) {
    if (filter == JoinFilter::HideFull && room_is_full(room)) return false;
    if (filter == JoinFilter::OpenNoPassword && (room_is_full(room) || room.has_password)) return false;
    return true;
}

std::string saved_row_id(const SavedRoom& room) {
    return std::string(kPrefixSaved) + ascii_lower(room.code) + "@" + ascii_lower(room.server_address);
}

bool is_row_prefix(const std::string& id, const char* prefix) {
    return id.rfind(prefix, 0u) == 0u;
}

bool is_info_row(const std::string& id) {
    return id == kRowState || id == kRowDetCheck || id == kRowDetName || id == kRowDetHost ||
           id == kRowDetMode || id == kRowDetWorld || id == kRowDetPlayers || id == kRowDetPing ||
           id == kRowDetVersion || id == kRowDetServer || id == kRowDetPassword ||
           id == kRowDetFingerprint || is_row_prefix(id, kPrefixKb);
}

void append_password_bounded(SecretTextField& field, std::string_view input, std::size_t max_bytes) {
    const std::size_t cur_bytes = field.value_for_auth().size();
    if (cur_bytes >= max_bytes || input.empty()) return;
    std::string clipped;
    append_utf8_bounded(clipped, std::string(input), max_bytes - cur_bytes);
    if (!clipped.empty()) {
        field.append_utf8(clipped);
        secure_wipe(clipped);
    }
}

std::string read_clipboard_once(const HostServices& services) {
    if (!services.has_clipboard_read()) return {};
    std::string buf(kMaxInviteBytes + 1u, '\0');
    std::size_t out_len = 0u;
    const bool ok = services.read_text(buf.data(), buf.size(), &out_len, services.user_data);
    if (!ok || out_len == 0u || out_len > buf.size()) return {};
    buf.resize(out_len);
    return buf;
}

bool is_clipboard_invite_candidate(const InviteParseResult& parsed) {
    if (!parsed.ok) return false;
    if (parsed.kind == InviteKind::UriInvite || parsed.kind == InviteKind::CodeAtHost ||
        parsed.kind == InviteKind::DirectAddress) {
        return true;
    }
    return parsed.kind == InviteKind::RoomCode && parsed.room_code.find('-') != std::string::npos;
}

std::string describe_invite_target(const InviteParseResult& parsed, std::uint16_t default_port) {
    if (parsed.kind == InviteKind::DirectAddress) {
        return format_host_port(parsed.host, parsed.port > 0u ? parsed.port : default_port);
    }
    if (!parsed.host.empty()) {
        return parsed.room_code + "@" + format_host_port(parsed.host, parsed.port > 0u ? parsed.port : default_port);
    }
    return parsed.room_code;
}

std::string room_version_label_or_default(const RoomEntry& room, const StringCatalog& tr) {
    if (!room.version_label.empty()) return room.version_label;
    if (room.protocol_version > 0) return std::to_string(room.protocol_version);
    return tr.get(str_id::kLobbyDetailsUnknownValue);
}

std::string local_version_label_or_default(const LobbySnapshot& lobby, const StringCatalog& tr) {
    if (!lobby.local_version_label.empty()) return lobby.local_version_label;
    if (lobby.local_protocol_version > 0) return std::to_string(lobby.local_protocol_version);
    return tr.get(str_id::kLobbyDetailsUnknownValue);
}

} // namespace

bool SavedRoom::same_room(const SavedRoom& o) const {
    return ascii_iequals(code, o.code) && ascii_iequals(server_address, o.server_address);
}

void LobbyPanelsController::configure(const LobbyPanelConfig& config) {
    config_ = config;
    if (config_.default_relay_port == 0u) {
        config_.default_relay_port = kDefaultPsyNetPort;
    }
    if (config_.steady_width < 480.0f) {
        config_.steady_width = 700.0f;
    }
    if (active_server_.empty() && !config_.default_server.empty()) {
        active_server_ = normalize_server_or_raw(config_.default_server, config_.default_relay_port);
    }
}

void LobbyPanelsController::set_accessibility(const AccessibilitySettings& settings) {
    accessibility_ = settings;
}

InputBindings LobbyPanelsController::effective_bindings() const {
    return make_one_handed_bindings(accessibility_.one_handed);
}

const StringCatalog& LobbyPanelsController::effective_strings() const {
    if (strings_ != nullptr) return *strings_;
    return default_english_catalog();
}

void LobbyPanelsController::load_from_host(const HostServices& services) {
    if (!services.has_settings()) return;
    favorites_ = deserialize_saved_rooms(load_setting_str(services, kSettingLobbyFavorites), kMaxFavoriteRooms,
                                         config_.default_relay_port);
    recent_rooms_ = deserialize_saved_rooms(load_setting_str(services, kSettingLobbyRecentRooms), kMaxRecentRooms,
                                            config_.default_relay_port);
    recent_servers_ = deserialize_servers(load_setting_str(services, kSettingLobbyRecentServers), kMaxRecentServers,
                                          config_.default_relay_port);
    const std::string filt = load_setting_str(services, kSettingLobbyJoinFilter);
    if (!filt.empty()) join_filter_ = filter_from_token(filt);
    const std::string sort = load_setting_str(services, kSettingLobbyJoinSort);
    if (!sort.empty()) join_sort_ = sort_from_token(sort);
    const std::string srv = load_setting_str(services, kSettingLobbyActiveServer);
    std::string norm;
    if (!srv.empty() && parse_server_address(srv, config_.default_relay_port, norm)) {
        active_server_ = std::move(norm);
    }
}

bool LobbyPanelsController::save_to_host(const HostServices& services) const {
    if (!services.has_settings()) return false;
    bool ok = true;
    ok = save_setting_str(services, kSettingLobbyFavorites, serialize_saved_rooms(favorites_)) && ok;
    ok = save_setting_str(services, kSettingLobbyRecentRooms, serialize_saved_rooms(recent_rooms_)) && ok;
    ok = save_setting_str(services, kSettingLobbyRecentServers, serialize_servers(recent_servers_)) && ok;
    ok = save_setting_str(services, kSettingLobbyJoinFilter, filter_to_token(join_filter_)) && ok;
    ok = save_setting_str(services, kSettingLobbyJoinSort, sort_to_token(join_sort_)) && ok;
    ok = save_setting_str(services, kSettingLobbyActiveServer, active_server_) && ok;
    return ok;
}

bool LobbyPanelsController::is_favorite(const std::string& code, const std::string& server_address) const {
    const SavedRoom needle{code, server_address, ""};
    for (const SavedRoom& fav : favorites_) {
        if (fav.same_room(needle)) return true;
    }
    return false;
}

void LobbyPanelsController::toggle_favorite(const SavedRoom& room, const HostServices& services,
                                            LobbyStepResult& res) {
    if (room.code.empty()) return;
    const StringCatalog& tr = effective_strings();
    auto it = std::find_if(favorites_.begin(), favorites_.end(),
                           [&](const SavedRoom& f) { return f.same_room(room); });
    if (it != favorites_.end()) {
        favorites_.erase(it);
        // Keep recently unfavorited room visible in Saved so the player can undo.
        remember_recent_room(room);
        notice_text_ = tr.get(str_id::kLobbyNoticeFavRemoved);
    } else {
        SavedRoom clean = room;
        clean.code = sanitize_single_line(clean.code, 32u);
        clean.server_address = normalize_server_or_raw(clean.server_address, config_.default_relay_port);
        clean.name = sanitize_room_name(clean.name);
        favorites_.insert(favorites_.begin(), std::move(clean));
        if (favorites_.size() > kMaxFavoriteRooms) favorites_.resize(kMaxFavoriteRooms);
        notice_text_ = tr.get(str_id::kLobbyNoticeFavAdded);
    }
    save_to_host(services);
    res.settings_changed = true;
    res.notice = notice_text_;
}

void LobbyPanelsController::remember_recent_room(const SavedRoom& room) {
    if (room.code.empty()) return;
    SavedRoom clean = room;
    clean.code = sanitize_single_line(clean.code, 32u);
    clean.server_address = normalize_server_or_raw(clean.server_address, config_.default_relay_port);
    clean.name = sanitize_room_name(clean.name);
    recent_rooms_.erase(std::remove_if(recent_rooms_.begin(), recent_rooms_.end(),
                                       [&](const SavedRoom& r) { return r.same_room(clean); }),
                        recent_rooms_.end());
    recent_rooms_.insert(recent_rooms_.begin(), std::move(clean));
    if (recent_rooms_.size() > kMaxRecentRooms) recent_rooms_.resize(kMaxRecentRooms);
}

void LobbyPanelsController::remember_recent_server(const std::string& server) {
    std::string norm;
    if (!parse_server_address(server, config_.default_relay_port, norm)) return;
    recent_servers_.erase(std::remove_if(recent_servers_.begin(), recent_servers_.end(),
                                         [&](const std::string& s) { return ascii_iequals(s, norm); }),
                          recent_servers_.end());
    recent_servers_.insert(recent_servers_.begin(), std::move(norm));
    if (recent_servers_.size() > kMaxRecentServers) recent_servers_.resize(kMaxRecentServers);
}

bool LobbyPanelsController::invite_has_password(std::string_view raw_invite) const {
    if (config_.invite_has_password_fn == nullptr || raw_invite.empty()) return false;
    return config_.invite_has_password_fn(raw_invite, config_.invite_has_password_user_data);
}

void LobbyPanelsController::push_view(LobbyView next) {
    const bool was_closed = (view_ == LobbyView::Closed);
    if (!was_closed && view_ != next) {
        nav_stack_.push_back(view_);
    }
    view_ = next;
    input_dirty_ = false;
    selected_row_id_.clear();
    notice_text_.clear();
    if (was_closed) {
        input_processor_.reset();
    }
    if (next == LobbyView::JoinByCode) {
        keyboard_.set_field_kind(KeyboardFieldKind::Address, last_system_keyboard_available_);
        keyboard_.reset();
    } else if (next == LobbyView::ServerInput) {
        keyboard_.set_field_kind(KeyboardFieldKind::Address, last_system_keyboard_available_);
        keyboard_.reset();
    } else if (next == LobbyView::JoinSearch) {
        keyboard_.set_field_kind(KeyboardFieldKind::Text, last_system_keyboard_available_);
        keyboard_.reset();
    } else if (next == LobbyView::PasswordPrompt) {
        password_field_.open();
        keyboard_.set_field_kind(KeyboardFieldKind::Password, last_system_keyboard_available_);
        keyboard_.reset();
    }
}

void LobbyPanelsController::pop_view() {
    if (view_ == LobbyView::PasswordPrompt) {
        password_field_.close();
    }
    input_dirty_ = false;
    notice_text_.clear();
    selected_row_id_.clear();
    if (nav_stack_.empty()) {
        input_processor_.reset();
        view_ = LobbyView::Closed;
        secure_wipe(clipboard_offer_raw_);
        clipboard_offer_label_.clear();
        secure_wipe(pending_join_.raw_invite_ref);
        return;
    }
    view_ = nav_stack_.back();
    nav_stack_.pop_back();
    if (view_ != LobbyView::JoinByCode) {
        secure_wipe(clipboard_offer_raw_);
        clipboard_offer_label_.clear();
    }
    if (view_ != LobbyView::RoomDetails && view_ != LobbyView::PasswordPrompt) {
        secure_wipe(pending_join_.raw_invite_ref);
    }
}

void LobbyPanelsController::request_back_from_input() {
    if (input_dirty_) {
        discard_return_view_ = view_;
        discard_choice_ = 0;
        view_ = LobbyView::ConfirmDiscard;
        selected_row_id_ = kRowDiscardKeep;
        notice_text_.clear();
        return;
    }
    if (view_ == LobbyView::JoinSearch) {
        search_query_ = saved_search_before_edit_;
    }
    pop_view();
}

ActionStatus LobbyPanelsController::dispatch_simple(OverlayActionKind kind, const std::string& action_id,
                                                    const std::string& target_id, const std::string& server_address,
                                                    const std::string& fingerprint, const std::string& arg,
                                                    IOverlayHost& host) {
    OverlayAction act;
    act.request_id = next_request_id_++;
    act.kind = kind;
    act.action_id = action_id;
    act.target_id = target_id;
    act.server_address = server_address;
    act.fingerprint = fingerprint;
    act.arg = arg;
    pending_action_request_id_ = act.request_id;
    return host.dispatch(act);
}

ActionStatus LobbyPanelsController::open_join(const OverlayHostSnapshot& snapshot, IOverlayHost& host) {
    const LobbySnapshot clean = sanitize_lobby_snapshot(snapshot.lobby);
    if (active_server_.empty()) {
        active_server_ = !clean.active_server.empty()
                             ? normalize_server_or_raw(clean.active_server, config_.default_relay_port)
                             : normalize_server_or_raw(config_.default_server, config_.default_relay_port);
    }
    const bool was_closed = (view_ == LobbyView::Closed);
    nav_stack_.clear();
    view_ = LobbyView::Join;
    join_tab_ = JoinTab::Online;
    selected_row_id_.clear();
    notice_text_.clear();
    input_dirty_ = false;
    secure_wipe(clipboard_offer_raw_);
    clipboard_offer_label_.clear();
    secure_wipe(pending_join_.raw_invite_ref);
    password_field_.close();
    if (was_closed) {
        input_processor_.reset();
    }
    return dispatch_simple(OverlayActionKind::RefreshRooms, kActRefresh, "", active_server_, "", "", host);
}

void LobbyPanelsController::open_join_by_code(const HostServices& services) {
    secure_wipe(clipboard_offer_raw_);
    clipboard_offer_label_.clear();
    secure_wipe(code_buffer_);
    const std::string clip = trim_ascii(read_clipboard_once(services));
    if (!clip.empty() && clip.size() <= kMaxInviteBytes) {
        const InviteParseResult parsed = parse_invite(clip, config_.allowed_invite_schemes);
        if (is_clipboard_invite_candidate(parsed)) {
            clipboard_offer_raw_ = clip;
            clipboard_offer_label_ = describe_invite_target(parsed, config_.default_relay_port);
        }
    }
    push_view(LobbyView::JoinByCode);
}

void LobbyPanelsController::open_servers() {
    push_view(LobbyView::Servers);
}

ActionStatus LobbyPanelsController::open_room_preview(const std::string& code, const std::string& server_address,
                                                      const std::string& fingerprint, bool invite_has_pw,
                                                      const OverlayHostSnapshot& snapshot, IOverlayHost& host) {
    const LobbySnapshot clean = sanitize_lobby_snapshot(snapshot.lobby);
    const std::string cur_active = !active_server_.empty() ? active_server_ : clean.active_server;
    const std::string target_server =
        server_address.empty() ? cur_active : normalize_server_or_raw(server_address, config_.default_relay_port);

    secure_wipe(pending_join_.raw_invite_ref);
    pending_join_ = PendingJoin{};
    pending_join_.code = sanitize_single_line(code, 32u);
    pending_join_.server_address = target_server;
    pending_join_.expected_fingerprint = sanitize_single_line(fingerprint, 128u);
    pending_join_.invite_has_password = invite_has_pw;
    pending_join_.other_server = !cur_active.empty() && !target_server.empty() &&
                                 !ascii_iequals(cur_active, target_server);

    push_view(LobbyView::RoomDetails);
    ActionStatus st =
        dispatch_simple(OverlayActionKind::LookupRoom, kActLookup, pending_join_.code, target_server,
                        pending_join_.expected_fingerprint, "", host);
    pending_lookup_request_id_ = pending_action_request_id_;
    return st;
}

void LobbyPanelsController::close() {
    password_field_.close();
    secure_wipe(pending_join_.raw_invite_ref);
    nav_stack_.clear();
    view_ = LobbyView::Closed;
    discard_return_view_ = LobbyView::Closed;
    input_dirty_ = false;
    secure_wipe(clipboard_offer_raw_);
    clipboard_offer_label_.clear();
    notice_text_.clear();
    selected_row_id_.clear();
    input_processor_.reset();
}

void LobbyPanelsController::apply_action_updates(const std::vector<ActionStatus>& updates) {
    const StringCatalog& tr = effective_strings();
    for (const ActionStatus& st : updates) {
        if (st.request_id == 0u || st.request_id != pending_action_request_id_) continue;
        if (st.state == ActionResultState::Failed || st.state == ActionResultState::Denied) {
            if (ascii_iequals(st.error_code, "FINGERPRINT_MISMATCH")) {
                pending_join_.fingerprint_mismatch = true;
                if (view_ == LobbyView::PasswordPrompt) password_field_.close();
                view_ = LobbyView::RoomDetails;
                selected_row_id_ = kRowDetBack;
                notice_text_ = tr.get(str_id::kLobbyDetailsFingerprintMismatch);
            } else if (ascii_iequals(st.error_code, "WRONG_PASSWORD")) {
                if (view_ != LobbyView::PasswordPrompt) {
                    push_view(LobbyView::PasswordPrompt);
                } else {
                    password_field_.open();
                }
                notice_text_ = tr.get(str_id::kLobbyPwWrong);
            } else if (!st.error_code.empty()) {
                notice_text_ = tr.server_error_text(st.error_code);
            } else if (!st.message.empty()) {
                notice_text_ = sanitize_single_line(st.message, 160u);
            }
        }
    }
}

void LobbyPanelsController::sync_pending_from_lookup(const LobbySnapshot& lobby) {
    if (view_ != LobbyView::RoomDetails && view_ != LobbyView::PasswordPrompt) return;
    if (pending_join_.is_local || pending_join_.is_direct) return;
    const RoomLookupSnapshot& lk = lobby.lookup;
    if (pending_lookup_request_id_ == 0u || lk.request_id != pending_lookup_request_id_) {
        return;
    }
    if (lk.state == RoomLookupState::Found) {
        pending_join_.has_room_snapshot = true;
        pending_join_.room = lk.room;
        const std::string resolved_server =
            !lk.server_address.empty() ? lk.server_address : lk.room.server_address;
        if (!resolved_server.empty()) {
            std::string norm;
            if (parse_server_address(resolved_server, config_.default_relay_port, norm)) {
                const std::string prev_server = pending_join_.server_address;
                const std::string cur_active = !active_server_.empty() ? active_server_ : lobby.active_server;
                pending_join_.server_address = norm;
                pending_join_.room.server_address = norm;
                if ((!prev_server.empty() && !ascii_iequals(prev_server, norm)) ||
                    (!cur_active.empty() && !ascii_iequals(cur_active, norm))) {
                    pending_join_.other_server = true;
                }
            }
        } else if (pending_join_.room.server_address.empty()) {
            pending_join_.room.server_address = pending_join_.server_address;
        }
        if (!pending_join_.expected_fingerprint.empty() &&
            (lk.room.fingerprint.empty() ||
             !ascii_iequals(pending_join_.expected_fingerprint, lk.room.fingerprint))) {
            pending_join_.fingerprint_mismatch = true;
        }
    }
}

void LobbyPanelsController::sync_state(const OverlayHostSnapshot& snapshot) {
    const LobbySnapshot clean = sanitize_lobby_snapshot(snapshot.lobby);
    if (active_server_.empty() && !clean.active_server.empty()) {
        active_server_ = normalize_server_or_raw(clean.active_server, config_.default_relay_port);
    }
    apply_action_updates(snapshot.action_updates);
    sync_pending_from_lookup(clean);
    if (open()) {
        const std::vector<MenuRow> rows = build_active_rows(clean, effective_bindings());
        sync_selection(rows);
    }
}

bool LobbyPanelsController::dispatch_join(IOverlayHost& host, const HostServices& services, bool allow_without_lookup,
                                          int local_protocol_version, LobbyStepResult& res,
                                          std::string_view password_for_auth) {
    const StringCatalog& tr = effective_strings();
    if (pending_join_.fingerprint_mismatch) {
        notice_text_ = tr.get(str_id::kLobbyDetailsFingerprintMismatch);
        res.notice = notice_text_;
        return false;
    }
    if (pending_join_.has_room_snapshot && !pending_join_.is_local) {
        if (pending_join_.room.other_game) {
            notice_text_ = tr.get(str_id::kLobbyDetailsOtherGame);
            res.notice = notice_text_;
            return false;
        }
        if (effective_version_status(pending_join_.room, local_protocol_version) !=
            RoomVersionStatus::Compatible) {
            LobbySnapshot tmp_lobby;
            tmp_lobby.local_protocol_version = local_protocol_version;
            bool dummy = false;
            notice_text_ = format_room_version_note(pending_join_.room, tmp_lobby, dummy);
            res.notice = notice_text_;
            return false;
        }
        if (room_is_full(pending_join_.room)) {
            notice_text_ = tr.get(str_id::kLobbyDetailsFullError);
            res.notice = notice_text_;
            return false;
        }
    }
    if (!allow_without_lookup && !pending_join_.has_room_snapshot && !pending_join_.is_local &&
        !pending_join_.is_direct) {
        return false;
    }

    OverlayAction act;
    act.request_id = next_request_id_++;
    if (pending_join_.is_direct) {
        act.kind = OverlayActionKind::JoinByCode;
        act.action_id = kActJoinDirect;
        act.arg = "direct";
        act.server_address = pending_join_.direct_address;
    } else if (pending_join_.is_local) {
        act.kind = OverlayActionKind::JoinRoom;
        act.action_id = kActJoinRoom;
        act.arg = "local";
        act.target_id = pending_join_.code;
        act.server_address = pending_join_.direct_address;
    } else {
        act.kind = OverlayActionKind::JoinRoom;
        act.action_id = kActJoinRoom;
        act.target_id = pending_join_.code;
        act.server_address = pending_join_.server_address;
    }
    act.fingerprint = pending_join_.expected_fingerprint.empty()
                          ? pending_join_.room.fingerprint
                          : pending_join_.expected_fingerprint;
    if (!password_for_auth.empty()) {
        act.value.assign(password_for_auth);
    } else if (pending_join_.invite_has_password && !pending_join_.raw_invite_ref.empty()) {
        // Let the game extract the password from the original invite reference if needed.
        act.arg = pending_join_.raw_invite_ref;
    }

    pending_action_request_id_ = act.request_id;
    ActionStatus st = host.dispatch(act);
    secure_wipe(act.value);
    secure_wipe(act.arg);
    secure_wipe(pending_join_.raw_invite_ref);

    if (!pending_join_.is_local && !pending_join_.is_direct && !pending_join_.code.empty()) {
        SavedRoom saved;
        saved.code = pending_join_.code;
        saved.server_address = pending_join_.server_address;
        saved.name = pending_join_.room.name.empty() ? pending_join_.code : pending_join_.room.name;
        remember_recent_room(saved);
        save_to_host(services);
        res.settings_changed = true;
    }

    res.action_dispatched = true;
    res.action_status = st;
    if (st.state == ActionResultState::Failed || st.state == ActionResultState::Denied) {
        apply_action_updates({st});
        res.notice = notice_text_;
        return false;
    }
    notice_text_ = tr.get(str_id::kLobbyNoticeJoining);
    res.notice = notice_text_;
    return true;
}

void LobbyPanelsController::submit_join_code(std::string_view raw_input, const OverlayHostSnapshot& snapshot,
                                             IOverlayHost& host, LobbyStepResult& res) {
    const StringCatalog& tr = effective_strings();
    const std::string trimmed = trim_ascii(raw_input);
    const InviteParseResult parsed = parse_invite(trimmed, config_.allowed_invite_schemes);
    if (!parsed.ok) {
        notice_text_ = parsed.error.empty()
                           ? tr.get(str_id::kLobbyCodeInvalid)
                           : tr.format(str_id::kLobbyCodeInvalidDetail, {{"reason", parsed.error}});
        res.notice = notice_text_;
        return;
    }

    const LobbySnapshot clean = sanitize_lobby_snapshot(snapshot.lobby);
    const std::string cur_active = !active_server_.empty() ? active_server_ : clean.active_server;
    input_dirty_ = false;

    if (parsed.kind == InviteKind::DirectAddress) {
        secure_wipe(pending_join_.raw_invite_ref);
        pending_join_ = PendingJoin{};
        pending_join_.is_direct = true;
        pending_join_.direct_address =
            format_host_port(parsed.host, parsed.port > 0u ? parsed.port : config_.default_relay_port);
        pending_join_.expected_fingerprint = parsed.fingerprint;
        pending_join_.raw_invite_ref = trimmed;
        dispatch_join(host, snapshot.services, true, clean.local_protocol_version, res);
        return;
    }

    const std::string target_server =
        parsed.host.empty()
            ? cur_active
            : format_host_port(parsed.host, parsed.port > 0u ? parsed.port : config_.default_relay_port);
    const bool has_pw = invite_has_password(trimmed);
    secure_wipe(pending_join_.raw_invite_ref);
    pending_join_ = PendingJoin{};
    pending_join_.code = parsed.room_code;
    pending_join_.server_address = target_server;
    pending_join_.expected_fingerprint = parsed.fingerprint;
    pending_join_.invite_has_password = has_pw;
    pending_join_.raw_invite_ref = has_pw ? trimmed : std::string();
    if (has_pw) {
        secure_wipe(code_buffer_);
        secure_wipe(clipboard_offer_raw_);
    }
    pending_join_.other_server = !cur_active.empty() && !target_server.empty() &&
                                 !ascii_iequals(cur_active, target_server);
    push_view(LobbyView::RoomDetails);
    res.action_dispatched = true;
    res.action_status =
        dispatch_simple(OverlayActionKind::LookupRoom, kActLookup, pending_join_.code, target_server,
                        pending_join_.expected_fingerprint, "", host);
    pending_lookup_request_id_ = pending_action_request_id_;
}

void LobbyPanelsController::submit_server_input(const HostServices& services, IOverlayHost& host,
                                                LobbyStepResult& res) {
    const StringCatalog& tr = effective_strings();
    std::string norm;
    if (!parse_server_address(server_input_, config_.default_relay_port, norm)) {
        notice_text_ = tr.get(str_id::kLobbySrvInvalid);
        res.notice = notice_text_;
        return;
    }
    input_dirty_ = false;
    select_server(norm, services, host, res);
    pop_view();
}

void LobbyPanelsController::select_server(const std::string& addr, const HostServices& services, IOverlayHost& host,
                                          LobbyStepResult& res) {
    const StringCatalog& tr = effective_strings();
    std::string norm = normalize_server_or_raw(addr, config_.default_relay_port);
    if (norm.empty()) return;
    active_server_ = norm;
    remember_recent_server(norm);
    save_to_host(services);
    res.settings_changed = true;
    res.action_dispatched = true;
    res.action_status = dispatch_simple(OverlayActionKind::SelectServer, kActSelectServer, norm, norm, "", "", host);
    notice_text_ = tr.format(str_id::kLobbySrvSelected, {{"server", norm}});
    res.notice = notice_text_;
}

std::string LobbyPanelsController::format_hint(const char* key, const InputBindings& bindings) const {
    return format_hint_template(effective_strings().get(key), device_tracker_.device(),
                                device_tracker_.gamepad_style(), bindings);
}

std::string LobbyPanelsController::format_server_ping(const LobbySnapshot& lobby) const {
    const StringCatalog& tr = effective_strings();
    if (lobby.server_ping_ms >= 0) {
        return tr.format(str_id::kLobbyPingServer, {{"ms", std::to_string(lobby.server_ping_ms)}});
    }
    return tr.get(str_id::kLobbyPingServerNone);
}

std::string LobbyPanelsController::format_room_version_note(const RoomEntry& room, const LobbySnapshot& lobby,
                                                            bool& out_incompatible) const {
    const StringCatalog& tr = effective_strings();
    const RoomVersionStatus vs = effective_version_status(room, lobby.local_protocol_version);
    out_incompatible = (vs != RoomVersionStatus::Compatible);
    if (vs == RoomVersionStatus::Compatible) {
        return tr.get(str_id::kLobbyDetailsVerCompatible);
    }
    const std::string rver = room_version_label_or_default(room, tr);
    const std::string lver = local_version_label_or_default(lobby, tr);
    if (vs == RoomVersionStatus::ClientNeedsUpdate) {
        return tr.format(str_id::kLobbyDetailsVerClientUpdate, {{"room_ver", rver}, {"local_ver", lver}});
    }
    if (vs == RoomVersionStatus::HostNeedsUpdate) {
        return tr.format(str_id::kLobbyDetailsVerHostUpdate, {{"room_ver", rver}, {"local_ver", lver}});
    }
    return tr.format(str_id::kLobbyDetailsVerIncompatible, {{"room_ver", rver}});
}

std::vector<MenuRow> LobbyPanelsController::build_join_rows(const LobbySnapshot& lobby,
                                                            const InputBindings& bindings) const {
    (void)bindings;
    const StringCatalog& tr = effective_strings();
    std::vector<MenuRow> rows;

    auto make_room_row = [&](const RoomEntry& room, const std::string& row_id, const std::string& group,
                             bool fav, bool not_listed) {
        MenuRow row;
        row.id = row_id;
        row.group = group;
        const std::string display_name = room.name.empty() ? room.code : room.name;

        const bool incompat = (effective_version_status(room, lobby.local_protocol_version) !=
                               RoomVersionStatus::Compatible) ||
                              room.other_game;
        const bool full = room_is_full(room);
        const int eff_ping = room_effective_ping(room, lobby.server_ping_ms);

        if (not_listed) {
            row.label = fav ? tr.format(str_id::kLobbyRoomFavPrefix, {{"name", display_name}}) : display_name;
            row.value_text = tr.get(str_id::kLobbyRoomBadgeNotListed);
            row.description = tr.get(str_id::kLobbyRoomNotListedDesc);
            row.tone = MenuRowTone::Neutral;
        } else {
            const std::string mode_s = room.mode.empty() ? tr.get(str_id::kLobbyDetailsUnknownValue) : room.mode;
            const std::string pl_s = std::to_string(room.players);
            const std::string mx_s = std::to_string(room.max_players);
            const std::string full_label =
                !room.world.empty()
                    ? tr.format(str_id::kLobbyRoomLabelModeWorld,
                                {{"name", display_name}, {"mode", mode_s}, {"world", room.world}})
                    : tr.format(str_id::kLobbyRoomLabelMode, {{"name", display_name}, {"mode", mode_s}});
            row.label = fav ? tr.format(str_id::kLobbyRoomFavPrefix, {{"name", full_label}}) : full_label;

            if (!room.world.empty()) {
                row.description =
                    tr.format(str_id::kLobbyRoomMeta,
                              {{"mode", mode_s}, {"world", room.world}, {"players", pl_s}, {"max", mx_s}});
            } else if (!room.host_name.empty()) {
                row.description =
                    tr.format(str_id::kLobbyRoomMetaHost,
                              {{"host", room.host_name}, {"mode", mode_s}, {"players", pl_s}, {"max", mx_s}});
            } else {
                row.description =
                    tr.format(str_id::kLobbyRoomMetaNoWorld, {{"mode", mode_s}, {"players", pl_s}, {"max", mx_s}});
            }

            if (incompat) {
                row.value_text = tr.get(str_id::kLobbyRoomBadgeOtherVer);
                row.tone = MenuRowTone::Negative;
                row.shortcut.clear();
            } else if (full) {
                row.value_text = tr.get(str_id::kLobbyRoomBadgeFull);
                row.tone = MenuRowTone::Negative;
                row.shortcut = tr.format(str_id::kLobbyRoomPlayersCap, {{"players", pl_s}, {"max", mx_s}});
            } else if (room.has_password && eff_ping >= 0) {
                row.value_text = tr.format(room.is_local ? str_id::kLobbyRoomPlayersAndLanPing
                                                         : str_id::kLobbyRoomPlayersAndPing,
                                           {{"players", pl_s}, {"max", mx_s}, {"ms", std::to_string(eff_ping)}});
                row.tone = MenuRowTone::Neutral;
                row.shortcut = tr.get(str_id::kLobbyRoomBadgePass);
            } else if (room.has_password) {
                row.value_text = tr.format(str_id::kLobbyRoomPlayersCap, {{"players", pl_s}, {"max", mx_s}});
                row.tone = MenuRowTone::Neutral;
                row.shortcut = tr.get(str_id::kLobbyRoomBadgePass);
            } else if (eff_ping >= 0) {
                row.value_text = tr.format(str_id::kLobbyRoomPlayersCap, {{"players", pl_s}, {"max", mx_s}});
                row.tone = MenuRowTone::Positive;
                row.shortcut =
                    tr.format(room.is_local ? str_id::kLobbyRoomBadgeLanPing : str_id::kLobbyRoomBadgePing,
                              {{"ms", std::to_string(eff_ping)}});
            } else {
                row.value_text = tr.format(str_id::kLobbyRoomPlayersCap, {{"players", pl_s}, {"max", mx_s}});
                row.tone = MenuRowTone::Positive;
                row.shortcut.clear();
            }
        }
        return row;
    };

    auto sort_rooms = [&](std::vector<const RoomEntry*>& list) {
        std::stable_sort(list.begin(), list.end(), [&](const RoomEntry* a, const RoomEntry* b) {
            const bool a_bad = (effective_version_status(*a, lobby.local_protocol_version) !=
                                RoomVersionStatus::Compatible) ||
                               a->other_game;
            const bool b_bad = (effective_version_status(*b, lobby.local_protocol_version) !=
                                RoomVersionStatus::Compatible) ||
                               b->other_game;
            if (a_bad != b_bad) return !a_bad;
            if (join_sort_ == JoinSort::Players) {
                if (a->players != b->players) return a->players > b->players;
            } else if (join_sort_ == JoinSort::Ping) {
                const int pa = room_effective_ping(*a, lobby.server_ping_ms);
                const int pb = room_effective_ping(*b, lobby.server_ping_ms);
                const bool a_has = pa >= 0;
                const bool b_has = pb >= 0;
                if (a_has != b_has) return a_has;
                if (a_has && pa != pb) return pa < pb;
            }
            return ascii_lower(a->name) < ascii_lower(b->name);
        });
    };

    if (join_tab_ == JoinTab::Online || join_tab_ == JoinTab::Local) {
        const DirectoryStatus st = (join_tab_ == JoinTab::Online) ? lobby.online_status : lobby.local_status;
        const std::vector<RoomEntry>& source = (join_tab_ == JoinTab::Online) ? lobby.online_rooms : lobby.local_rooms;

        if (st == DirectoryStatus::Slow && join_tab_ == JoinTab::Online) {
            MenuRow notice;
            notice.id = kRowState;
            notice.group = tr.get(str_id::kLobbyGroupRooms);
            notice.label = tr.get(str_id::kLobbyStateSlow);
            notice.tone = MenuRowTone::Neutral;
            rows.push_back(std::move(notice));
        }

        std::vector<const RoomEntry*> fav_list;
        std::vector<const RoomEntry*> pub_list;
        for (const RoomEntry& r : source) {
            if (!room_matches_filter(r, join_filter_) || !room_matches_search(r, search_query_)) continue;
            if (join_tab_ == JoinTab::Online && is_favorite(r.code, r.server_address)) {
                fav_list.push_back(&r);
            } else {
                pub_list.push_back(&r);
            }
        }
        sort_rooms(fav_list);
        sort_rooms(pub_list);

        for (const RoomEntry* r : fav_list) {
            rows.push_back(make_room_row(*r, std::string(kPrefixRoom) + r->stable_key(),
                                         tr.get(str_id::kLobbyGroupFavorites), true, false));
        }
        for (const RoomEntry* r : pub_list) {
            rows.push_back(make_room_row(*r, std::string(kPrefixRoom) + r->stable_key(),
                                         tr.get(str_id::kLobbyGroupRooms), false, false));
        }

        if (fav_list.empty() && pub_list.empty() && st != DirectoryStatus::Slow) {
            MenuRow empty;
            empty.id = kRowState;
            empty.group = tr.get(str_id::kLobbyGroupRooms);
            if (st == DirectoryStatus::Loading) {
                empty.label = tr.get(str_id::kLobbyStateLoading);
                empty.tone = MenuRowTone::Neutral;
            } else if (st == DirectoryStatus::Offline) {
                empty.label = tr.get(str_id::kLobbyStateOffline);
                empty.tone = MenuRowTone::Negative;
            } else if (st == DirectoryStatus::Error) {
                const std::string reason = !lobby.online_error_code.empty()
                                               ? tr.server_error_text(lobby.online_error_code)
                                               : lobby.online_error_message;
                empty.label = tr.format(str_id::kLobbyStateError, {{"reason", reason}});
                empty.tone = MenuRowTone::Negative;
            } else if (!source.empty()) {
                empty.label = tr.get(str_id::kLobbyStateFilteredEmpty);
                empty.tone = MenuRowTone::Neutral;
            } else {
                empty.label = tr.get(join_tab_ == JoinTab::Online ? str_id::kLobbyStateEmptyOnline
                                                                  : str_id::kLobbyStateEmptyLocal);
                empty.tone = MenuRowTone::Neutral;
            }
            rows.push_back(std::move(empty));
        }
    } else {
        // Saved tab: favorites first, then non-favorite recent rooms.
        auto find_listed = [&](const SavedRoom& s) -> const RoomEntry* {
            for (const RoomEntry& r : lobby.online_rooms) {
                if (ascii_iequals(r.code, s.code) &&
                    (s.server_address.empty() || ascii_iequals(r.server_address, s.server_address))) {
                    return &r;
                }
            }
            return nullptr;
        };
        for (const SavedRoom& fav : favorites_) {
            if (const RoomEntry* live = find_listed(fav)) {
                rows.push_back(make_room_row(*live, saved_row_id(fav), tr.get(str_id::kLobbyGroupFavorites),
                                             true, false));
            } else {
                RoomEntry stub;
                stub.code = fav.code;
                stub.server_address = fav.server_address;
                stub.name = fav.name.empty() ? fav.code : fav.name;
                rows.push_back(make_room_row(stub, saved_row_id(fav), tr.get(str_id::kLobbyGroupFavorites),
                                             true, true));
            }
        }
        for (const SavedRoom& rec : recent_rooms_) {
            if (is_favorite(rec.code, rec.server_address)) continue;
            if (const RoomEntry* live = find_listed(rec)) {
                rows.push_back(make_room_row(*live, saved_row_id(rec), tr.get(str_id::kLobbyGroupRecent),
                                             false, false));
            } else {
                RoomEntry stub;
                stub.code = rec.code;
                stub.server_address = rec.server_address;
                stub.name = rec.name.empty() ? rec.code : rec.name;
                rows.push_back(make_room_row(stub, saved_row_id(rec), tr.get(str_id::kLobbyGroupRecent),
                                             false, true));
            }
        }
        if (rows.empty()) {
            MenuRow empty;
            empty.id = kRowState;
            empty.group = tr.get(str_id::kLobbyGroupRecent);
            empty.label = tr.get(str_id::kLobbyStateEmptySaved);
            empty.tone = MenuRowTone::Neutral;
            rows.push_back(std::move(empty));
        }
    }

    // Options group always sits below rooms so games remain front and center.
    const std::string opt_grp = tr.get(str_id::kLobbyGroupOptions);
    {
        MenuRow r;
        r.id = kRowOptCode;
        r.group = opt_grp;
        r.label = tr.get(str_id::kLobbyOptJoinByCode);
        r.description = tr.get(str_id::kLobbyOptJoinByCodeDesc);
        rows.push_back(std::move(r));
    }
    {
        MenuRow r;
        r.id = kRowOptSearch;
        r.group = opt_grp;
        r.label = search_query_.empty()
                      ? tr.get(str_id::kLobbyOptSearch)
                      : tr.format(str_id::kLobbyOptSearchClear, {{"query", search_query_}});
        rows.push_back(std::move(r));
    }
    {
        MenuRow r;
        r.id = kRowOptFilter;
        r.group = opt_grp;
        r.label = tr.get(str_id::kLobbyOptFilter);
        r.value_text = tr.get(filter_label_id(join_filter_));
        rows.push_back(std::move(r));
    }
    {
        MenuRow r;
        r.id = kRowOptSort;
        r.group = opt_grp;
        r.label = tr.get(str_id::kLobbyOptSort);
        r.value_text = tr.get(sort_label_id(join_sort_));
        rows.push_back(std::move(r));
    }
    {
        MenuRow r;
        r.id = kRowOptRefresh;
        r.group = opt_grp;
        r.label = tr.get(str_id::kLobbyOptRefresh);
        rows.push_back(std::move(r));
    }
    {
        MenuRow r;
        r.id = kRowOptServer;
        r.group = opt_grp;
        r.label = tr.get(str_id::kLobbyOptServer);
        r.description = tr.get(str_id::kLobbyOptServerDesc);
        r.value_text = active_server_.empty() ? lobby.active_server : active_server_;
        rows.push_back(std::move(r));
    }
    return rows;
}

std::vector<MenuRow> LobbyPanelsController::build_room_details_rows(const LobbySnapshot& lobby) const {
    const StringCatalog& tr = effective_strings();
    std::vector<MenuRow> rows;
    const std::string chk_grp = tr.get(str_id::kLobbyGroupWarnings);
    const std::string det_grp = tr.get(str_id::kLobbyGroupDetails);
    const std::string act_grp = tr.get(str_id::kLobbyGroupActions);

    const RoomLookupSnapshot& lk = lobby.lookup;
    const bool waiting = !pending_join_.is_local && !pending_join_.has_room_snapshot &&
                         lk.state == RoomLookupState::Searching;
    const bool no_answer = !pending_join_.is_local && !pending_join_.has_room_snapshot &&
                           lk.state == RoomLookupState::NoAnswer;
    const bool not_found = !pending_join_.is_local && !pending_join_.has_room_snapshot &&
                           lk.state == RoomLookupState::NotFound;
    const bool wrong_game = (!pending_join_.is_local && lk.state == RoomLookupState::WrongGame) ||
                            (pending_join_.has_room_snapshot && pending_join_.room.other_game);
    const bool lk_err = !pending_join_.is_local && !pending_join_.has_room_snapshot &&
                        lk.state == RoomLookupState::Error;

    bool ver_incompat = false;
    std::string ver_note;
    if (pending_join_.has_room_snapshot) {
        ver_note = format_room_version_note(pending_join_.room, lobby, ver_incompat);
    }
    const bool full = pending_join_.has_room_snapshot && room_is_full(pending_join_.room);
    const bool fp_bad = pending_join_.fingerprint_mismatch;

    if (fp_bad) {
        MenuRow w;
        w.id = kRowDetCheck;
        w.group = chk_grp;
        w.label = tr.get(str_id::kLobbyDetailsFingerprintMismatch);
        w.tone = MenuRowTone::Danger;
        w.risky = true;
        rows.push_back(std::move(w));
    } else if (wrong_game) {
        MenuRow w;
        w.id = kRowDetCheck;
        w.group = chk_grp;
        w.label = tr.get(str_id::kLobbyDetailsOtherGame);
        w.tone = MenuRowTone::Negative;
        rows.push_back(std::move(w));
    } else if (ver_incompat) {
        MenuRow w;
        w.id = kRowDetCheck;
        w.group = chk_grp;
        w.label = ver_note;
        w.tone = MenuRowTone::Negative;
        rows.push_back(std::move(w));
    } else if (full) {
        MenuRow w;
        w.id = kRowDetCheck;
        w.group = chk_grp;
        w.label = tr.get(str_id::kLobbyDetailsFullError);
        w.tone = MenuRowTone::Negative;
        rows.push_back(std::move(w));
    } else if (not_found) {
        MenuRow w;
        w.id = kRowDetCheck;
        w.group = chk_grp;
        w.label = tr.get(str_id::kLobbyDetailsNotFound);
        w.tone = MenuRowTone::Negative;
        rows.push_back(std::move(w));
    } else if (no_answer) {
        MenuRow w;
        w.id = kRowDetCheck;
        w.group = chk_grp;
        w.label = tr.get(str_id::kLobbyDetailsNoAnswer);
        w.tone = MenuRowTone::Neutral;
        rows.push_back(std::move(w));
    } else if (waiting) {
        MenuRow w;
        w.id = kRowDetCheck;
        w.group = chk_grp;
        w.label = tr.get(str_id::kLobbyDetailsSearching);
        w.tone = MenuRowTone::Neutral;
        rows.push_back(std::move(w));
    } else if (lk_err) {
        const std::string reason = !lk.error_code.empty() ? tr.server_error_text(lk.error_code) : lk.error_message;
        MenuRow w;
        w.id = kRowDetCheck;
        w.group = chk_grp;
        w.label = tr.format(str_id::kLobbyDetailsError, {{"reason", reason}});
        w.tone = MenuRowTone::Negative;
        rows.push_back(std::move(w));
    }

    if (pending_join_.other_server) {
        MenuRow w;
        w.id = kRowDetServer;
        w.group = chk_grp;
        w.label = tr.format(str_id::kLobbyDetailsOtherServer,
                            {{"server", pending_join_.server_address},
                             {"active", active_server_.empty() ? lobby.active_server : active_server_}});
        w.tone = MenuRowTone::Neutral;
        w.risky = true;
        rows.push_back(std::move(w));
    }

    auto push_detail = [&](const char* id, const char* label_key, const std::string& val,
                           MenuRowTone tone = MenuRowTone::None) {
        MenuRow r;
        r.id = id;
        r.group = det_grp;
        r.label = tr.get(label_key);
        r.value_text = val.empty() ? tr.get(str_id::kLobbyDetailsUnknownValue) : val;
        r.tone = tone;
        rows.push_back(std::move(r));
    };

    const RoomEntry& room = pending_join_.room;
    if (pending_join_.has_room_snapshot) {
        push_detail(kRowDetName, str_id::kLobbyDetailsName, room.name.empty() ? pending_join_.code : room.name);
        push_detail(kRowDetHost, str_id::kLobbyDetailsHost, room.host_name);
        push_detail(kRowDetMode, str_id::kLobbyDetailsMode, room.mode);
        if (!room.world.empty()) push_detail(kRowDetWorld, str_id::kLobbyDetailsWorld, room.world);
        push_detail(kRowDetPlayers, str_id::kLobbyDetailsPlayers,
                    tr.format(str_id::kLobbyRoomPlayersCap,
                              {{"players", std::to_string(room.players)}, {"max", std::to_string(room.max_players)}}));
        const int eff_ping = room_effective_ping(room, lobby.server_ping_ms);
        const std::string ping_text =
            (eff_ping >= 0) ? tr.format(room.is_local ? str_id::kLobbyPingLan : str_id::kLobbyPingEst,
                                        {{"ms", std::to_string(eff_ping)}})
                            : tr.get(str_id::kLobbyPingUnavailable);
        push_detail(kRowDetPing, str_id::kLobbyDetailsPing, ping_text);
        if (!ver_note.empty()) {
            push_detail(kRowDetVersion, str_id::kLobbyDetailsVersion,
                        ver_incompat ? room_version_label_or_default(room, tr) : ver_note,
                        ver_incompat ? MenuRowTone::Negative : MenuRowTone::Positive);
        }
        const std::string pw_text =
            room.has_password ? tr.get(pending_join_.invite_has_password ? str_id::kLobbyDetailsPasswordIncluded
                                                                         : str_id::kLobbyDetailsPasswordRequired)
                              : tr.get(str_id::kLobbyDetailsPasswordNone);
        push_detail(kRowDetPassword, str_id::kLobbyDetailsPassword, pw_text);
    } else {
        push_detail(kRowDetName, str_id::kLobbyDetailsName, pending_join_.code);
    }

    if (!pending_join_.server_address.empty() && !pending_join_.other_server) {
        push_detail(kRowDetServer, str_id::kLobbyDetailsServer, pending_join_.server_address);
    }
    if (!pending_join_.expected_fingerprint.empty()) {
        std::string fp_text;
        MenuRowTone fp_tone = MenuRowTone::Neutral;
        if (fp_bad) {
            fp_text = tr.get(str_id::kLobbyDetailsFingerprintMismatch);
            fp_tone = MenuRowTone::Danger;
        } else if (pending_join_.has_room_snapshot && !room.fingerprint.empty()) {
            fp_text = tr.format(str_id::kLobbyDetailsFingerprintVerified,
                                {{"fp", pending_join_.expected_fingerprint}});
            fp_tone = MenuRowTone::Positive;
        } else {
            fp_text = tr.format(str_id::kLobbyDetailsFingerprintExpected,
                                {{"fp", pending_join_.expected_fingerprint}});
        }
        push_detail(kRowDetFingerprint, str_id::kLobbyDetailsFingerprint, fp_text, fp_tone);
    }

    const bool blocked = fp_bad || wrong_game || ver_incompat || full || not_found;
    const bool needs_pw = pending_join_.has_room_snapshot && room.has_password && !pending_join_.invite_has_password;
    {
        MenuRow j;
        j.id = kRowDetJoin;
        j.group = act_grp;
        if (no_answer || waiting) {
            j.label = tr.get(str_id::kLobbyDetailsJoinAnyway);
        } else if (needs_pw) {
            j.label = tr.get(str_id::kLobbyDetailsEnterPassword);
        } else {
            j.label = tr.get(str_id::kLobbyDetailsJoin);
        }
        j.tone = blocked ? MenuRowTone::Neutral : MenuRowTone::Positive;
        j.disabled = blocked;
        if (fp_bad) {
            j.disabled_reason = tr.get(str_id::kLobbyDetailsFingerprintMismatch);
        } else if (wrong_game) {
            j.disabled_reason = tr.get(str_id::kLobbyDetailsOtherGame);
        } else if (ver_incompat) {
            j.disabled_reason = ver_note;
        } else if (full) {
            j.disabled_reason = tr.get(str_id::kLobbyDetailsFullError);
        } else if (not_found) {
            j.disabled_reason = tr.get(str_id::kLobbyDetailsNotFound);
        }
        rows.push_back(std::move(j));
    }
    if (!pending_join_.is_local && !pending_join_.code.empty()) {
        MenuRow f;
        f.id = kRowDetFav;
        f.group = act_grp;
        const bool fav = is_favorite(pending_join_.code, pending_join_.server_address);
        f.label = tr.get(fav ? str_id::kLobbyDetailsRemoveFav : str_id::kLobbyDetailsAddFav);
        rows.push_back(std::move(f));
    }
    {
        MenuRow b;
        b.id = kRowDetBack;
        b.group = act_grp;
        b.label = tr.get(str_id::kLobbyDetailsBack);
        rows.push_back(std::move(b));
    }
    return rows;
}

std::vector<MenuRow> LobbyPanelsController::build_server_rows(const LobbySnapshot& lobby) const {
    const StringCatalog& tr = effective_strings();
    std::vector<MenuRow> rows;
    const std::string srv_grp = tr.get(str_id::kLobbyGroupServers);
    const std::string rec_grp = tr.get(str_id::kLobbyGroupRecentServers);
    const std::string opt_grp = tr.get(str_id::kLobbyGroupOptions);

    auto push_server = [&](const std::string& addr, const std::string& label_name, int ping_ms, bool pinging,
                           bool is_default, int pub_rooms, const std::string& grp, const char* prefix) {
        MenuRow r;
        r.id = std::string(prefix) + ascii_lower(addr);
        r.group = grp;
        r.label = label_name.empty() ? addr : label_name;
        if (is_default) {
            r.shortcut = tr.get(str_id::kLobbySrvDefaultTag);
        } else if (pub_rooms >= 0) {
            r.shortcut = tr.format(str_id::kLobbySrvRoomsCount, {{"count", std::to_string(pub_rooms)}});
        }
        const bool active = ascii_iequals(addr, active_server_);
        if (pinging) {
            r.value_text = tr.get(str_id::kLobbyPingChecking);
            r.tone = MenuRowTone::Neutral;
        } else if (ping_ms >= 0) {
            r.value_text = active ? tr.get(str_id::kLobbySrvActive)
                                  : tr.format(str_id::kLobbyPingMs, {{"ms", std::to_string(ping_ms)}});
            r.tone = MenuRowTone::Positive;
        } else {
            r.value_text = active ? tr.get(str_id::kLobbySrvActive) : tr.get(str_id::kLobbyPingNoAnswer);
            r.tone = active ? MenuRowTone::Active : MenuRowTone::Negative;
        }
        if (active && ping_ms >= 0) {
            r.description = tr.format(str_id::kLobbyPingMs, {{"ms", std::to_string(ping_ms)}});
        }
        rows.push_back(std::move(r));
    };

    std::vector<std::string> seen;
    for (const ServerEntry& s : lobby.servers) {
        if (s.address.empty()) continue;
        seen.push_back(ascii_lower(s.address));
        push_server(s.address, s.name, s.ping_ms, s.pinging, s.is_default, s.public_rooms, srv_grp, kPrefixSrv);
    }
    if (!config_.default_server.empty()) {
        const std::string norm = normalize_server_or_raw(config_.default_server, config_.default_relay_port);
        if (std::find(seen.begin(), seen.end(), ascii_lower(norm)) == seen.end()) {
            seen.push_back(ascii_lower(norm));
            push_server(norm, norm, -1, false, true, -1, srv_grp, kPrefixSrv);
        }
    }
    for (const std::string& rec : recent_servers_) {
        if (std::find(seen.begin(), seen.end(), ascii_lower(rec)) != seen.end()) continue;
        seen.push_back(ascii_lower(rec));
        push_server(rec, rec, -1, false, false, -1, rec_grp, kPrefixRecentSrv);
    }

    {
        MenuRow c;
        c.id = kRowSrvCustom;
        c.group = opt_grp;
        c.label = tr.get(str_id::kLobbySrvCustom);
        c.description = tr.get(str_id::kLobbySrvCustomDesc);
        rows.push_back(std::move(c));
    }
    {
        MenuRow p;
        p.id = kRowSrvPingAll;
        p.group = opt_grp;
        p.label = tr.get(str_id::kLobbySrvPingAll);
        rows.push_back(std::move(p));
    }
    return rows;
}

std::vector<MenuRow> LobbyPanelsController::build_discard_rows() const {
    const StringCatalog& tr = effective_strings();
    std::vector<MenuRow> rows;
    {
        MenuRow k;
        k.id = kRowDiscardKeep;
        k.label = tr.get(str_id::kLobbyDiscardKeep);
        k.tone = MenuRowTone::Active;
        rows.push_back(std::move(k));
    }
    {
        MenuRow d;
        d.id = kRowDiscardConfirm;
        d.label = tr.get(str_id::kLobbyDiscardConfirm);
        d.tone = MenuRowTone::Danger;
        d.risky = true;
        rows.push_back(std::move(d));
    }
    return rows;
}

std::vector<MenuRow> LobbyPanelsController::build_text_input_rows(const InputBindings& bindings) const {
    (void)bindings;
    const StringCatalog& tr = effective_strings();
    std::vector<MenuRow> rows;
    if (view_ == LobbyView::JoinByCode) {
        MenuRow f;
        f.id = kRowCodeField;
        f.label = tr.get(str_id::kLobbyCodeField);
        f.value_text = code_buffer_.empty() ? tr.get(str_id::kLobbyCodePlaceholder) : code_buffer_;
        f.tone = MenuRowTone::Active;
        rows.push_back(std::move(f));
        if (!clipboard_offer_raw_.empty()) {
            MenuRow c;
            c.id = kRowCodeClip;
            c.label = tr.get(str_id::kLobbyCodeClipboardOffer);
            c.description = tr.format(str_id::kLobbyCodeClipboardDesc, {{"target", clipboard_offer_label_}});
            c.tone = MenuRowTone::Positive;
            rows.push_back(std::move(c));
        }
        MenuRow s;
        s.id = kRowCodeSubmit;
        s.label = tr.get(str_id::kLobbyCodeSubmit);
        rows.push_back(std::move(s));
    } else if (view_ == LobbyView::JoinSearch) {
        MenuRow f;
        f.id = kRowSearchField;
        f.label = tr.get(str_id::kLobbySearchTitle);
        f.value_text = search_query_.empty() ? tr.get(str_id::kLobbySearchPlaceholder) : search_query_;
        f.tone = MenuRowTone::Active;
        rows.push_back(std::move(f));
    } else if (view_ == LobbyView::PasswordPrompt) {
        MenuRow f;
        f.id = kRowPwField;
        f.label = tr.get(str_id::kLobbyPwField);
        f.value_text = password_field_.empty() ? tr.get(str_id::kLobbyPwPlaceholder)
                                               : password_field_.display_for_draw_list();
        f.tone = MenuRowTone::Active;
        rows.push_back(std::move(f));
        MenuRow s;
        s.id = kRowPwSubmit;
        s.label = tr.get(str_id::kLobbyPwSubmit);
        rows.push_back(std::move(s));
    } else if (view_ == LobbyView::ServerInput) {
        MenuRow f;
        f.id = kRowSrvField;
        f.label = tr.get(str_id::kLobbySrvInputTitle);
        f.value_text = server_input_.empty() ? tr.get(str_id::kLobbySrvInputPlaceholder) : server_input_;
        f.tone = MenuRowTone::Active;
        rows.push_back(std::move(f));
        MenuRow s;
        s.id = kRowSrvSubmit;
        s.label = tr.get(str_id::kLobbySrvInputTitle);
        rows.push_back(std::move(s));
    }

    if (keyboard_.should_show_on_screen(device_tracker_.device())) {
        const std::vector<std::string> kb_lines = keyboard_.lines(&tr);
        for (std::size_t i = 0u; i < kb_lines.size(); ++i) {
            MenuRow k;
            k.id = std::string(kPrefixKb) + std::to_string(i);
            k.label = kb_lines[i];
            rows.push_back(std::move(k));
        }
    }
    return rows;
}

std::vector<MenuRow> LobbyPanelsController::build_active_rows(const LobbySnapshot& lobby,
                                                              const InputBindings& bindings) const {
    switch (view_) {
    case LobbyView::Join: return build_join_rows(lobby, bindings);
    case LobbyView::RoomDetails: return build_room_details_rows(lobby);
    case LobbyView::Servers: return build_server_rows(lobby);
    case LobbyView::ConfirmDiscard: return build_discard_rows();
    case LobbyView::JoinSearch:
    case LobbyView::JoinByCode:
    case LobbyView::PasswordPrompt:
    case LobbyView::ServerInput: return build_text_input_rows(bindings);
    case LobbyView::Closed:
    default: return {};
    }
}

void LobbyPanelsController::sync_selection(const std::vector<MenuRow>& rows) {
    if (rows.empty()) {
        selected_row_id_.clear();
        return;
    }
    for (const MenuRow& r : rows) {
        if (r.id == selected_row_id_ && !r.disabled && !is_info_row(r.id)) return;
    }
    for (const MenuRow& r : rows) {
        if (!r.disabled && !is_info_row(r.id)) {
            selected_row_id_ = r.id;
            return;
        }
    }
    selected_row_id_ = rows.front().id;
}

void LobbyPanelsController::move_selection(int delta, const std::vector<MenuRow>& rows) {
    if (rows.empty() || delta == 0) return;
    int cur = -1;
    for (std::size_t i = 0u; i < rows.size(); ++i) {
        if (rows[i].id == selected_row_id_) {
            cur = static_cast<int>(i);
            break;
        }
    }
    const int n = static_cast<int>(rows.size());
    if (cur < 0) cur = 0;
    if (delta == 1 || delta == -1) {
        int next = cur;
        for (int step = 0; step < n; ++step) {
            next = (next + delta + n) % n;
            const MenuRow& cand = rows[static_cast<std::size_t>(next)];
            if (!cand.disabled && !is_info_row(cand.id)) {
                selected_row_id_ = cand.id;
                return;
            }
        }
        return;
    }
    int next = std::clamp(cur + delta, 0, n - 1);
    while (next >= 0 && next < n &&
           (rows[static_cast<std::size_t>(next)].disabled ||
            is_info_row(rows[static_cast<std::size_t>(next)].id))) {
        next += (delta > 0) ? -1 : 1;
    }
    if (next >= 0 && next < n && !rows[static_cast<std::size_t>(next)].disabled &&
        !is_info_row(rows[static_cast<std::size_t>(next)].id)) {
        selected_row_id_ = rows[static_cast<std::size_t>(next)].id;
    }
}

LobbyStepResult LobbyPanelsController::handle_input(const InputFrame& frame, const OverlayHostSnapshot& snapshot,
                                                    IOverlayHost& host, const InputBindings& bindings,
                                                    const RepeatConfig& repeat) {
    LobbyStepResult res;
    res.open = open();
    res.view = view_;
    if (!open()) {
        prev_keys_ = frame.keys;
        prev_pad_ = frame.pad_buttons;
        last_system_keyboard_available_ = frame.system_keyboard_available;
        return res;
    }

    last_system_keyboard_available_ = frame.system_keyboard_available;
    const LobbySnapshot lobby = sanitize_lobby_snapshot(snapshot.lobby);
    if (active_server_.empty() && !lobby.active_server.empty()) {
        active_server_ = normalize_server_or_raw(lobby.active_server, config_.default_relay_port);
    }
    apply_action_updates(snapshot.action_updates);
    sync_pending_from_lookup(lobby);

    device_tracker_.update(frame);
    const bool is_text_view = (view_ == LobbyView::JoinSearch || view_ == LobbyView::JoinByCode ||
                               view_ == LobbyView::PasswordPrompt || view_ == LobbyView::ServerInput);
    const ProcessedInput proc = input_processor_.process(frame, true, is_text_view, bindings, repeat);
    res.hide_input_from_game = proc.hide_input_from_game;

    const std::vector<MenuRow> rows = build_active_rows(lobby, bindings);
    sync_selection(rows);

    if (view_ == LobbyView::ConfirmDiscard) {
        if (proc.is_triggered(UiAction::Up) || proc.is_triggered(UiAction::Down)) {
            discard_choice_ = (discard_choice_ == 0) ? 1 : 0;
            selected_row_id_ = (discard_choice_ == 0) ? kRowDiscardKeep : kRowDiscardConfirm;
        } else if (proc.is_triggered(UiAction::Back)) {
            view_ = discard_return_view_;
            selected_row_id_.clear();
        } else if (proc.is_triggered(UiAction::Pick) || proc.is_triggered(UiAction::Confirm)) {
            if (discard_choice_ == 0) {
                view_ = discard_return_view_;
                selected_row_id_.clear();
            } else {
                const LobbyView orig = discard_return_view_;
                discard_return_view_ = LobbyView::Closed;
                view_ = orig;
                if (orig == LobbyView::JoinSearch) {
                    search_query_ = saved_search_before_edit_;
                } else if (orig == LobbyView::JoinByCode) {
                    code_buffer_.clear();
                } else if (orig == LobbyView::ServerInput) {
                    server_input_.clear();
                } else if (orig == LobbyView::PasswordPrompt) {
                    password_field_.close();
                }
                input_dirty_ = false;
                pop_view();
            }
        }
    } else if (is_text_view) {
        if (view_ == LobbyView::JoinByCode) {
            keyboard_.set_field_kind(KeyboardFieldKind::Address, frame.system_keyboard_available);
        } else if (view_ == LobbyView::ServerInput) {
            keyboard_.set_field_kind(KeyboardFieldKind::Address, frame.system_keyboard_available);
        } else if (view_ == LobbyView::PasswordPrompt) {
            keyboard_.set_field_kind(KeyboardFieldKind::Password, frame.system_keyboard_available);
        } else {
            keyboard_.set_field_kind(KeyboardFieldKind::Text, frame.system_keyboard_available);
        }

        const bool sk_active = keyboard_.should_show_on_screen(device_tracker_.device());
        if (keyboard_.should_request_system_keyboard(device_tracker_.device())) {
            res.request_system_keyboard = true;
        }

        bool sk_done = false;
        if (sk_active) {
            const ScreenKeyboard::Result kr = keyboard_.tick(frame.pad_buttons, prev_pad_, frame.dt_sec);
            // Never reveal raw password text in DrawLists even if the keyboard toggle key is pressed.
            if (!kr.text.empty()) {
                if (view_ == LobbyView::JoinByCode) append_utf8_bounded(code_buffer_, kr.text, kMaxInviteBytes);
                else if (view_ == LobbyView::JoinSearch) append_utf8_bounded(search_query_, kr.text, kMaxSearchBytes);
                else if (view_ == LobbyView::ServerInput) append_utf8_bounded(server_input_, kr.text, kMaxServerBytes);
                else if (view_ == LobbyView::PasswordPrompt) {
                    append_password_bounded(password_field_, kr.text, kMaxPasswordBytes);
                }
                input_dirty_ = true;
            }
            if (kr.erase) {
                if (view_ == LobbyView::JoinByCode) erase_last_utf8_codepoint(code_buffer_);
                else if (view_ == LobbyView::JoinSearch) erase_last_utf8_codepoint(search_query_);
                else if (view_ == LobbyView::ServerInput) erase_last_utf8_codepoint(server_input_);
                else if (view_ == LobbyView::PasswordPrompt) password_field_.backspace();
                input_dirty_ = true;
            }
            sk_done = kr.done;
        }

        if (proc.is_triggered(UiAction::Back)) {
            request_back_from_input();
        } else if (view_ == LobbyView::JoinByCode && !clipboard_offer_raw_.empty() &&
                   proc.is_triggered(UiAction::PrevTab)) {
            const std::string clip_copy = clipboard_offer_raw_;
            submit_join_code(clip_copy, snapshot, host, res);
        } else {
            if (!sk_active && (proc.is_triggered(UiAction::Up) || proc.is_triggered(UiAction::Down))) {
                move_selection(proc.is_triggered(UiAction::Down) ? 1 : -1, rows);
            }
            if (proc.is_triggered(UiAction::Backspace)) {
                if (view_ == LobbyView::JoinByCode) erase_last_utf8_codepoint(code_buffer_);
                else if (view_ == LobbyView::JoinSearch) erase_last_utf8_codepoint(search_query_);
                else if (view_ == LobbyView::ServerInput) erase_last_utf8_codepoint(server_input_);
                else if (view_ == LobbyView::PasswordPrompt) password_field_.backspace();
                input_dirty_ = true;
            }
            if (proc.paste_triggered && !proc.pasted_utf8.empty()) {
                if (view_ == LobbyView::JoinByCode) {
                    append_utf8_bounded(code_buffer_, sanitize_paste_text(proc.pasted_utf8, kMaxInviteBytes),
                                        kMaxInviteBytes);
                } else if (view_ == LobbyView::JoinSearch) {
                    append_utf8_bounded(search_query_, sanitize_paste_text(proc.pasted_utf8, kMaxSearchBytes),
                                        kMaxSearchBytes);
                } else if (view_ == LobbyView::ServerInput) {
                    append_utf8_bounded(server_input_, sanitize_paste_text(proc.pasted_utf8, kMaxServerBytes),
                                        kMaxServerBytes);
                } else if (view_ == LobbyView::PasswordPrompt) {
                    std::string clean_pw = sanitize_paste_text(proc.pasted_utf8, kMaxPasswordBytes);
                    append_password_bounded(password_field_, clean_pw, kMaxPasswordBytes);
                    secure_wipe(clean_pw);
                }
                input_dirty_ = true;
            }
            if (!proc.typed_utf8.empty()) {
                if (view_ == LobbyView::JoinByCode) {
                    append_utf8_bounded(code_buffer_, proc.typed_utf8, kMaxInviteBytes);
                } else if (view_ == LobbyView::JoinSearch) {
                    append_utf8_bounded(search_query_, proc.typed_utf8, kMaxSearchBytes);
                } else if (view_ == LobbyView::ServerInput) {
                    append_utf8_bounded(server_input_, proc.typed_utf8, kMaxServerBytes);
                } else if (view_ == LobbyView::PasswordPrompt) {
                    append_password_bounded(password_field_, proc.typed_utf8, kMaxPasswordBytes);
                }
                input_dirty_ = true;
            }

            const bool kbd_enter = frame.keys.down(PhysicalKey::Enter) && !prev_keys_.down(PhysicalKey::Enter);
            const bool click_submit = !sk_active && (kbd_enter || proc.is_triggered(UiAction::Confirm));
            if (sk_done || click_submit) {
                if (view_ == LobbyView::JoinByCode) {
                    if (!sk_active && selected_row_id_ == kRowCodeClip && !clipboard_offer_raw_.empty()) {
                        const std::string clip_copy = clipboard_offer_raw_;
                        submit_join_code(clip_copy, snapshot, host, res);
                    } else {
                        submit_join_code(code_buffer_, snapshot, host, res);
                    }
                } else if (view_ == LobbyView::JoinSearch) {
                    input_dirty_ = false;
                    pop_view();
                } else if (view_ == LobbyView::PasswordPrompt) {
                    const std::string_view pw = password_field_.value_for_auth();
                    const bool ok = dispatch_join(host, snapshot.services, true, lobby.local_protocol_version, res, pw);
                    input_dirty_ = false;
                    if (ok) {
                        password_field_.close();
                        pop_view();
                    } else if (view_ == LobbyView::PasswordPrompt) {
                        password_field_.clear();
                    }
                } else if (view_ == LobbyView::ServerInput) {
                    submit_server_input(snapshot.services, host, res);
                }
            }
        }
    } else if (view_ == LobbyView::Join) {
        if (proc.is_triggered(UiAction::PrevTab)) {
            const int cur = static_cast<int>(join_tab_);
            join_tab_ = static_cast<JoinTab>((cur + 2) % 3);
            selected_row_id_.clear();
        } else if (proc.is_triggered(UiAction::NextTab)) {
            const int cur = static_cast<int>(join_tab_);
            join_tab_ = static_cast<JoinTab>((cur + 1) % 3);
            selected_row_id_.clear();
        } else if (proc.is_triggered(UiAction::Back)) {
            pop_view();
        } else if (proc.is_triggered(UiAction::Up)) {
            move_selection(-1, rows);
        } else if (proc.is_triggered(UiAction::Down)) {
            move_selection(1, rows);
        } else if (proc.is_triggered(UiAction::Left) || proc.is_triggered(UiAction::Right)) {
            const int dir = proc.is_triggered(UiAction::Right) ? 1 : -1;
            if (selected_row_id_ == kRowOptFilter) {
                join_filter_ = static_cast<JoinFilter>((static_cast<int>(join_filter_) + dir + 3) % 3);
                save_to_host(snapshot.services);
                res.settings_changed = true;
            } else if (selected_row_id_ == kRowOptSort) {
                join_sort_ = static_cast<JoinSort>((static_cast<int>(join_sort_) + dir + 3) % 3);
                save_to_host(snapshot.services);
                res.settings_changed = true;
            } else if (is_row_prefix(selected_row_id_, kPrefixRoom) ||
                       is_row_prefix(selected_row_id_, kPrefixSaved)) {
                move_selection(dir * 10, rows);
            }
        } else if (proc.is_triggered(UiAction::Extra)) {
            if (is_row_prefix(selected_row_id_, kPrefixRoom) && join_tab_ == JoinTab::Online) {
                const std::string key = selected_row_id_.substr(std::string_view(kPrefixRoom).size());
                for (const RoomEntry& r : lobby.online_rooms) {
                    if (r.stable_key() == key) {
                        std::string norm_srv;
                        if (!r.server_address.empty() &&
                            !parse_server_address(r.server_address, config_.default_relay_port, norm_srv)) {
                            break;
                        }
                        toggle_favorite({r.code, norm_srv, r.name}, snapshot.services, res);
                        break;
                    }
                }
            } else if (is_row_prefix(selected_row_id_, kPrefixSaved)) {
                for (const SavedRoom& fav : favorites_) {
                    if (saved_row_id(fav) == selected_row_id_) {
                        toggle_favorite(fav, snapshot.services, res);
                        break;
                    }
                }
                if (!res.settings_changed) {
                    for (const SavedRoom& rec : recent_rooms_) {
                        if (saved_row_id(rec) == selected_row_id_) {
                            toggle_favorite(rec, snapshot.services, res);
                            break;
                        }
                    }
                }
            }
        } else if (proc.is_triggered(UiAction::Pick) || proc.is_triggered(UiAction::Confirm)) {
            if (selected_row_id_ == kRowOptCode) {
                open_join_by_code(snapshot.services);
            } else if (selected_row_id_ == kRowOptSearch) {
                if (!search_query_.empty()) {
                    search_query_.clear();
                } else {
                    saved_search_before_edit_ = search_query_;
                    push_view(LobbyView::JoinSearch);
                }
            } else if (selected_row_id_ == kRowOptFilter) {
                join_filter_ = static_cast<JoinFilter>((static_cast<int>(join_filter_) + 1) % 3);
                save_to_host(snapshot.services);
                res.settings_changed = true;
            } else if (selected_row_id_ == kRowOptSort) {
                join_sort_ = static_cast<JoinSort>((static_cast<int>(join_sort_) + 1) % 3);
                save_to_host(snapshot.services);
                res.settings_changed = true;
            } else if (selected_row_id_ == kRowOptRefresh) {
                res.action_dispatched = true;
                res.action_status =
                    dispatch_simple(OverlayActionKind::RefreshRooms, kActRefresh, "", active_server_, "", "", host);
                notice_text_ = effective_strings().get(str_id::kLobbyNoticeRefreshed);
                res.notice = notice_text_;
            } else if (selected_row_id_ == kRowOptServer) {
                push_view(LobbyView::Servers);
            } else if (is_row_prefix(selected_row_id_, kPrefixRoom)) {
                const std::string key = selected_row_id_.substr(std::string_view(kPrefixRoom).size());
                const std::vector<RoomEntry>& source =
                    (join_tab_ == JoinTab::Online) ? lobby.online_rooms : lobby.local_rooms;
                for (const RoomEntry& r : source) {
                    if (r.stable_key() == key) {
                        pending_join_ = PendingJoin{};
                        pending_join_.is_local = r.is_local;
                        pending_join_.has_room_snapshot = true;
                        pending_join_.room = r;
                        std::string target_srv = r.server_address.empty() ? active_server_ : r.server_address;
                        if (!r.is_local && !target_srv.empty()) {
                            std::string norm_srv;
                            if (!parse_server_address(target_srv, config_.default_relay_port, norm_srv)) {
                                break;
                            }
                            target_srv = std::move(norm_srv);
                        }
                        pending_join_.code = r.code;
                        pending_join_.server_address = target_srv;
                        pending_join_.direct_address = r.direct_address;
                        pending_join_.expected_fingerprint = r.fingerprint;
                        push_view(LobbyView::RoomDetails);
                        break;
                    }
                }
            } else if (is_row_prefix(selected_row_id_, kPrefixSaved)) {
                SavedRoom chosen;
                bool found = false;
                for (const SavedRoom& fav : favorites_) {
                    if (saved_row_id(fav) == selected_row_id_) {
                        chosen = fav;
                        found = true;
                        break;
                    }
                }
                if (!found) {
                    for (const SavedRoom& rec : recent_rooms_) {
                        if (saved_row_id(rec) == selected_row_id_) {
                            chosen = rec;
                            found = true;
                            break;
                        }
                    }
                }
                if (found) {
                    res.action_dispatched = true;
                    res.action_status = open_room_preview(chosen.code, chosen.server_address, "", false, snapshot, host);
                }
            }
        }
    } else if (view_ == LobbyView::RoomDetails) {
        if (proc.is_triggered(UiAction::Back)) {
            pop_view();
        } else if (proc.is_triggered(UiAction::Up)) {
            move_selection(-1, rows);
        } else if (proc.is_triggered(UiAction::Down)) {
            move_selection(1, rows);
        } else if (proc.is_triggered(UiAction::Pick) || proc.is_triggered(UiAction::Confirm)) {
            if (selected_row_id_ == kRowDetBack) {
                pop_view();
            } else if (selected_row_id_ == kRowDetFav) {
                const std::string rname = pending_join_.room.name.empty() ? pending_join_.code : pending_join_.room.name;
                toggle_favorite({pending_join_.code, pending_join_.server_address, rname}, snapshot.services, res);
            } else if (selected_row_id_ == kRowDetJoin) {
                const MenuRow* active_row = nullptr;
                for (const MenuRow& r : rows) {
                    if (r.id == kRowDetJoin) {
                        active_row = &r;
                        break;
                    }
                }
                if (active_row != nullptr && active_row->disabled) {
                    notice_text_ = active_row->disabled_reason;
                    res.notice = notice_text_;
                } else if (pending_join_.has_room_snapshot && pending_join_.room.has_password &&
                           !pending_join_.invite_has_password) {
                    push_view(LobbyView::PasswordPrompt);
                } else {
                    const bool allow_no_lookup =
                        !pending_join_.has_room_snapshot &&
                        (lobby.lookup.state == RoomLookupState::NoAnswer ||
                         lobby.lookup.state == RoomLookupState::Searching);
                    dispatch_join(host, snapshot.services, allow_no_lookup, lobby.local_protocol_version, res);
                }
            }
        }
    } else if (view_ == LobbyView::Servers) {
        if (proc.is_triggered(UiAction::Back)) {
            pop_view();
        } else if (proc.is_triggered(UiAction::Up)) {
            move_selection(-1, rows);
        } else if (proc.is_triggered(UiAction::Down)) {
            move_selection(1, rows);
        } else if (proc.is_triggered(UiAction::Pick) || proc.is_triggered(UiAction::Confirm)) {
            if (selected_row_id_ == kRowSrvCustom) {
                server_input_.clear();
                push_view(LobbyView::ServerInput);
            } else if (selected_row_id_ == kRowSrvPingAll) {
                res.action_dispatched = true;
                res.action_status = dispatch_simple(OverlayActionKind::PingServer, kActPingServer, "", "", "", "", host);
            } else if (is_row_prefix(selected_row_id_, kPrefixSrv)) {
                const std::string addr = selected_row_id_.substr(std::string_view(kPrefixSrv).size());
                select_server(addr, snapshot.services, host, res);
            } else if (is_row_prefix(selected_row_id_, kPrefixRecentSrv)) {
                const std::string addr = selected_row_id_.substr(std::string_view(kPrefixRecentSrv).size());
                select_server(addr, snapshot.services, host, res);
            }
        }
    }

    if (open()) {
        sync_selection(build_active_rows(lobby, bindings));
        emit_announcements(lobby, bindings);
    }
    res.open = open();
    res.view = view_;
    if (res.notice.empty()) res.notice = notice_text_;
    prev_keys_ = frame.keys;
    prev_pad_ = frame.pad_buttons;
    return res;
}

void LobbyPanelsController::emit_announcements(const LobbySnapshot& lobby, const InputBindings& bindings) {
    if (announcer_ == nullptr || !open()) return;
    if (!notice_text_.empty() && notice_text_ != last_announced_notice_) {
        last_announced_notice_ = notice_text_;
        announcer_->push(AnnouncementKind::Notice, AnnouncementPriority::Assertive, notice_text_);
    }
    const std::vector<MenuRow> rows = build_active_rows(lobby, bindings);
    int idx = 0;
    for (std::size_t i = 0u; i < rows.size(); ++i) {
        if (rows[i].id == selected_row_id_) {
            idx = static_cast<int>(i);
            break;
        }
    }
    if (rows.empty()) return;
    const MenuRow& sel = rows[static_cast<std::size_t>(idx)];
    // Never emit raw secret values from password prompt fields.
    std::string focus = describe_menu_row_plain_text(sel, idx, static_cast<int>(rows.size()), strings_);
    if (focus != last_announced_focus_) {
        last_announced_focus_ = focus;
        announcer_->push(AnnouncementKind::FocusChanged, AnnouncementPriority::Polite, focus);
    }
}

OverlayFrameState LobbyPanelsController::build_frame(const OverlayHostSnapshot& snapshot, int screen_w, int screen_h,
                                                     int ui_scale_percent, float time_sec,
                                                     const InputBindings& bindings) const {
    OverlayFrameState frame;
    frame.screen_w = screen_w;
    frame.screen_h = screen_h;
    frame.ui_scale_percent = ui_scale_percent;
    frame.time_sec = time_sec;
    frame.modal_open_sec = 1.0f;
    frame.safe_zones = snapshot.hud.safe_zones;
    frame.accessibility.reduced_motion = accessibility_.effective_reduced_motion();
    frame.accessibility.bold_text = accessibility_.bold_text;
    frame.accessibility.text_scale = accessibility_.text_scale;
    if (!open()) return frame;

    const StringCatalog& tr = effective_strings();
    const LobbySnapshot lobby = sanitize_lobby_snapshot(snapshot.lobby);

    QuickMenuOverlayState& qm = frame.quick_menu;
    qm.open = true;
    qm.steady = true;
    qm.steady_width = config_.steady_width;
    qm.show_row_numbers = false;

    const std::vector<MenuRow> rows = build_active_rows(lobby, bindings);
    qm.rows = rows;

    int sel_idx = 0;
    for (std::size_t i = 0u; i < rows.size(); ++i) {
        if (rows[i].id == selected_row_id_) {
            sel_idx = static_cast<int>(i);
            break;
        }
    }
    qm.selected_index = sel_idx;

    switch (view_) {
    case LobbyView::Join: {
        qm.title = tr.get(str_id::kLobbyJoinTitle);
        qm.tabs = {
            tr.get(str_id::kLobbyTabOnline),
            tr.get(str_id::kLobbyTabLocal),
            tr.get(str_id::kLobbyTabSaved),
        };
        qm.tab_index = static_cast<int>(join_tab_);
        const std::string ping_s = format_server_ping(lobby);
        if (!search_query_.empty()) {
            qm.subtitle = tr.format(str_id::kLobbySubtitleSearch, {{"query", search_query_}, {"ping", ping_s}});
        } else {
            qm.subtitle = tr.format(str_id::kLobbySubtitleJoin,
                                    {{"ping", ping_s},
                                     {"filter", tr.get(filter_label_id(join_filter_))},
                                     {"sort", tr.get(sort_label_id(join_sort_))}});
        }
        const bool on_opt = (selected_row_id_ == kRowOptFilter || selected_row_id_ == kRowOptSort);
        qm.footer_hint = format_hint(on_opt ? str_id::kLobbyFooterJoinOpt : str_id::kLobbyFooterJoin, bindings);
        break;
    }
    case LobbyView::JoinSearch:
        qm.title = tr.get(str_id::kLobbySearchTitle);
        qm.subtitle = tr.get(str_id::kLobbySearchSubtitle);
        qm.footer_hint = format_hint(keyboard_.should_show_on_screen(device_tracker_.device())
                                         ? str_id::kLobbyFooterInputKb
                                         : str_id::kLobbyFooterInput,
                                     bindings);
        break;
    case LobbyView::JoinByCode:
        qm.title = tr.get(str_id::kLobbyCodeTitle);
        qm.subtitle = notice_text_.empty() ? tr.get(str_id::kLobbyCodeSubtitle) : notice_text_;
        qm.footer_hint = format_hint(keyboard_.should_show_on_screen(device_tracker_.device())
                                         ? str_id::kLobbyFooterInputKb
                                         : str_id::kLobbyFooterInput,
                                     bindings);
        break;
    case LobbyView::RoomDetails:
        qm.title = tr.get(str_id::kLobbyDetailsTitle);
        qm.subtitle = notice_text_.empty() ? tr.get(str_id::kLobbyDetailsSubtitle) : notice_text_;
        qm.footer_hint = format_hint(str_id::kLobbyFooterSub, bindings);
        break;
    case LobbyView::PasswordPrompt: {
        qm.title = tr.get(str_id::kLobbyPwTitle);
        const std::string rname = pending_join_.room.name.empty() ? pending_join_.code : pending_join_.room.name;
        qm.subtitle = notice_text_.empty() ? tr.format(str_id::kLobbyPwSubtitle, {{"room", rname}}) : notice_text_;
        qm.footer_hint = format_hint(keyboard_.should_show_on_screen(device_tracker_.device())
                                         ? str_id::kLobbyFooterInputKb
                                         : str_id::kLobbyFooterInput,
                                     bindings);
        break;
    }
    case LobbyView::Servers:
        qm.title = tr.get(str_id::kLobbySrvTitle);
        qm.subtitle = tr.format(str_id::kLobbySrvSubtitle,
                                {{"server", active_server_.empty() ? lobby.active_server : active_server_}});
        qm.footer_hint = format_hint(str_id::kLobbyFooterSub, bindings);
        break;
    case LobbyView::ServerInput:
        qm.title = tr.get(str_id::kLobbySrvInputTitle);
        qm.subtitle = notice_text_.empty()
                          ? tr.format(str_id::kLobbySrvInputSubtitle,
                                      {{"port", std::to_string(static_cast<unsigned>(config_.default_relay_port))}})
                          : notice_text_;
        qm.footer_hint = format_hint(keyboard_.should_show_on_screen(device_tracker_.device())
                                         ? str_id::kLobbyFooterInputKb
                                         : str_id::kLobbyFooterInput,
                                     bindings);
        break;
    case LobbyView::ConfirmDiscard:
        qm.title = tr.get(str_id::kLobbyDiscardTitle);
        qm.subtitle = tr.get(str_id::kLobbyDiscardSubtitle);
        qm.footer_hint = format_hint(str_id::kLobbyFooterDiscard, bindings);
        break;
    case LobbyView::Closed:
    default:
        break;
    }

    if (!notice_text_.empty() && view_ == LobbyView::Join) {
        qm.subtitle = notice_text_;
    }

    return frame;
}

} // namespace psynet_ui
