#include "psynet_ui/host_profile_panels.h"

#include "psynet_ui/strings.h"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <locale>
#include <sstream>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace psynet_ui {

namespace {

constexpr const char* kPrefixMode = "mode:";
constexpr const char* kPrefixWorld = "world:";
constexpr const char* kPrefixRule = "rule:";
constexpr const char* kPrefixSlot = "slot:";
constexpr const char* kPrefixChar = "char:";
constexpr const char* kPrefixKb = "kb:";

constexpr const char* kRowHostMode = "host:mode";
constexpr const char* kRowHostWorld = "host:world";
constexpr const char* kRowHostRules = "host:rules";
constexpr const char* kRowHostSlot = "host:slot";
constexpr const char* kRowHostName = "host:name";
constexpr const char* kRowHostVis = "host:vis";
constexpr const char* kRowHostCode = "host:code";
constexpr const char* kRowHostPw = "host:pw";
constexpr const char* kRowHostStart = "host:start";
constexpr const char* kRowHostAdv = "host:adv";

constexpr const char* kRowRulesEmpty = "rules:empty";
constexpr const char* kRowSlotsEmpty = "slots:empty";
constexpr const char* kRowCharsEmpty = "chars:empty";

constexpr const char* kRowProfName = "prof:name";
constexpr const char* kRowProfChar = "prof:char";
constexpr const char* kRowProfServer = "prof:server";

constexpr const char* kRowInputField = "in:field";
constexpr const char* kRowInputRandom = "in:random";
constexpr const char* kRowInputSubmit = "in:submit";

constexpr const char* kRowDiscardKeep = "discard:keep";
constexpr const char* kRowDiscardConfirm = "discard:confirm";

constexpr const char* kActHostRoom = "host.start_room";
constexpr const char* kActClearSlot = "host.clear_slot";
constexpr const char* kActSaveProfile = "profile.save_name";
constexpr const char* kActPickChar = "profile.pick_character";
constexpr const char* kActOpenServers = "lobby.open_servers";

constexpr const char* kVisPublic = "public";
constexpr const char* kVisUnlisted = "unlisted";
constexpr const char* kVisLocal = "local";

constexpr const char* kUnambiguousCodeChars = "ABCDEFGHJKLMNPQRSTUVWXYZ23456789";
constexpr const char* kDefaultCodeWords[] = {"SKY", "STAR", "WAVE", "SPARK", "ECHO", "PULSE", "NODE", "PORT"};
constexpr std::size_t kMaxPasswordBytes = 128u;
constexpr std::size_t kMaxRuleTextBytes = 96u;
constexpr std::size_t kMaxSettingBytes = 65536u;

std::string ascii_lower(std::string_view in) {
    std::string out(in);
    for (char& ch : out) {
        if (ch >= 'A' && ch <= 'Z') {
            ch = static_cast<char>(ch - 'A' + 'a');
        }
    }
    return out;
}

std::string ascii_upper(std::string_view in) {
    std::string out(in);
    for (char& ch : out) {
        if (ch >= 'a' && ch <= 'z') {
            ch = static_cast<char>(ch - 'a' + 'A');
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

bool ascii_contains_ci(std::string_view hay, std::string_view needle) {
    if (needle.empty()) return true;
    return ascii_lower(hay).find(ascii_lower(needle)) != std::string::npos;
}

std::string trim_ascii(std::string_view in) {
    std::size_t start = 0u;
    std::size_t end = in.size();
    while (start < end && std::isspace(static_cast<unsigned char>(in[start])) != 0) ++start;
    while (end > start && std::isspace(static_cast<unsigned char>(in[end - 1u])) != 0) --end;
    return std::string(in.substr(start, end - start));
}

std::string compact_alnum_lower(std::string_view in) {
    std::string out;
    out.reserve(in.size());
    for (char ch : in) {
        const unsigned char c = static_cast<unsigned char>(ch);
        if (std::isalnum(c) != 0) {
            out.push_back(static_cast<char>(std::tolower(c)));
        }
    }
    return out;
}

bool matches_blocked_list(std::string_view candidate, const std::vector<std::string>& blocked) {
    if (blocked.empty() || candidate.empty()) return false;
    const std::string compact = compact_alnum_lower(candidate);
    if (compact.empty()) return false;
    for (const std::string& raw : blocked) {
        const std::string b = compact_alnum_lower(raw);
        if (!b.empty() && compact.find(b) != std::string::npos) {
            return true;
        }
    }
    return false;
}

bool is_secret_rule_key(std::string_view key) {
    const std::string low = ascii_lower(key);
    return low.find("password") != std::string::npos || low.find("secret") != std::string::npos ||
           low.find("token") != std::string::npos;
}

bool is_row_prefix(const std::string& id, const char* prefix) {
    return id.rfind(prefix, 0u) == 0u;
}

bool is_info_row(const std::string& id) {
    return id == kRowRulesEmpty || id == kRowSlotsEmpty || id == kRowCharsEmpty || is_row_prefix(id, kPrefixKb);
}

std::uint64_t splitmix64(std::uint64_t& state) noexcept {
    state += 0x9E3779B97F4A7C15ull;
    std::uint64_t z = state;
    z = (z ^ (z >> 30u)) * 0xBF58476D1CE4E5B9ull;
    z = (z ^ (z >> 27u)) * 0x94D049BB133111EBull;
    return z ^ (z >> 31u);
}

std::string format_number_classic(double value, bool whole) {
    std::ostringstream oss;
    oss.imbue(std::locale::classic());
    if (whole || std::fabs(value - std::round(value)) < 1e-6) {
        oss << static_cast<std::int64_t>(std::llround(value));
    } else {
        oss << value;
    }
    return oss.str();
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

void copy_secret_field(const SecretTextField& src, SecretTextField& dst) {
    dst.open();
    const std::string_view val = src.value_for_auth();
    if (!val.empty()) {
        dst.append_utf8(val);
    }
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

const char* visibility_to_token(HostVisibility vis) {
    switch (vis) {
    case HostVisibility::FriendsInviteOnly: return kVisUnlisted;
    case HostVisibility::LocalNetwork: return kVisLocal;
    case HostVisibility::PublicOnline:
    default: return kVisPublic;
    }
}

HostVisibility visibility_from_token(const std::string& tok) {
    if (tok == kVisUnlisted) return HostVisibility::FriendsInviteOnly;
    if (tok == kVisLocal) return HostVisibility::LocalNetwork;
    return HostVisibility::PublicOnline;
}

std::string sanitize_single_line(std::string_view input, std::size_t max_bytes) {
    TextSanitizeOptions opts;
    opts.max_codepoints = max_bytes;
    opts.max_combining_marks = 2;
    opts.allow_newlines = false;
    opts.strip_zero_width = true;
    opts.trim_whitespace = true;
    std::string out = sanitize_untrusted_text(input, opts);
    if (out.size() > max_bytes) {
        std::string bounded;
        append_utf8_bounded(bounded, out, max_bytes);
        out = std::move(bounded);
    }
    return out;
}

std::string serialize_rules(const std::map<std::string, HostingValue>& rules) {
    std::string out;
    for (const auto& kv : rules) {
        if (is_secret_rule_key(kv.first)) continue;
        if (!out.empty()) out.push_back('\n');
        out.append(kv.first);
        out.push_back('\t');
        switch (kv.second.kind) {
        case HostingValue::Kind::Bool:
            out.append(kv.second.bool_val ? "b:1" : "b:0");
            break;
        case HostingValue::Kind::Number:
            out.append("n:");
            out.append(format_number_classic(kv.second.number_val, false));
            break;
        case HostingValue::Kind::String:
            out.append("s:");
            out.append(sanitize_single_line(kv.second.string_val, kMaxRuleTextBytes));
            break;
        }
    }
    return out;
}

std::map<std::string, HostingValue> deserialize_rules(const std::string& text) {
    std::map<std::string, HostingValue> out;
    std::size_t pos = 0u;
    while (pos < text.size()) {
        const std::size_t nl = text.find('\n', pos);
        const std::string_view line =
            (nl == std::string::npos) ? std::string_view(text).substr(pos)
                                      : std::string_view(text).substr(pos, nl - pos);
        pos = (nl == std::string::npos) ? text.size() : (nl + 1u);
        const std::size_t tab = line.find('\t');
        if (tab == std::string_view::npos || tab == 0u) continue;
        const std::string key(line.substr(0u, tab));
        if (is_secret_rule_key(key)) continue;
        const std::string_view val = line.substr(tab + 1u);
        if (val.size() < 2u || val[1] != ':') continue;
        const char kind = val[0];
        const std::string_view payload = val.substr(2u);
        if (kind == 'b') {
            out[key] = HostingValue::make_bool(payload == "1");
        } else if (kind == 'n') {
            std::istringstream iss{std::string(payload)};
            iss.imbue(std::locale::classic());
            double num = 0.0;
            if ((iss >> num) && std::isfinite(num)) {
                out[key] = HostingValue::make_number(num);
            }
        } else if (kind == 's') {
            out[key] = HostingValue::make_string(sanitize_single_line(payload, kMaxRuleTextBytes));
        }
    }
    return out;
}

std::string serialize_list(const std::vector<std::string>& items) {
    std::string out;
    for (std::size_t i = 0u; i < items.size(); ++i) {
        if (i > 0u) out.push_back('\n');
        out.append(sanitize_single_line(items[i], 64u));
    }
    return out;
}

std::vector<std::string> deserialize_list(const std::string& text, std::size_t max_count) {
    std::vector<std::string> out;
    std::size_t pos = 0u;
    while (pos < text.size() && out.size() < max_count) {
        const std::size_t nl = text.find('\n', pos);
        const std::string_view line =
            (nl == std::string::npos) ? std::string_view(text).substr(pos)
                                      : std::string_view(text).substr(pos, nl - pos);
        pos = (nl == std::string::npos) ? text.size() : (nl + 1u);
        const std::string clean = sanitize_single_line(line, 64u);
        if (clean.empty()) continue;
        if (std::find(out.begin(), out.end(), clean) == out.end()) {
            out.push_back(clean);
        }
    }
    return out;
}

} // namespace

RoomCodeValidation validate_host_room_code(std::string_view input, const std::vector<std::string>& blocked_words) {
    RoomCodeValidation res;
    const std::string trimmed = trim_ascii(input);
    if (trimmed.empty()) {
        res.ok = true;
        return res;
    }
    if (trimmed.size() < kMinRoomCodeLen) {
        res.error = RoomCodeError::TooShort;
        return res;
    }
    if (trimmed.size() > kMaxRoomCodeLen) {
        res.error = RoomCodeError::TooLong;
        return res;
    }
    if (trimmed.front() == '-') {
        res.error = RoomCodeError::LeadingDash;
        return res;
    }
    bool all_digits = true;
    for (char ch : trimmed) {
        const unsigned char c = static_cast<unsigned char>(ch);
        const bool ok = (c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') ||
                        c == '-' || c == '_';
        if (!ok) {
            res.error = RoomCodeError::InvalidChars;
            return res;
        }
        if (c < '0' || c > '9') {
            all_digits = false;
        }
    }
    const std::string upper = ascii_upper(trimmed);
    if (all_digits) {
        res.error = RoomCodeError::AllDigits;
        return res;
    }
    if (upper == "LOCALHOST") {
        res.error = RoomCodeError::Reserved;
        return res;
    }
    if (matches_blocked_list(upper, blocked_words)) {
        res.error = RoomCodeError::Blocked;
        return res;
    }
    res.ok = true;
    res.normalized = upper;
    return res;
}

std::string generate_random_room_code(bool public_listed, const std::vector<std::string>& game_words,
                                      std::uint64_t seed) {
    std::vector<std::string> words;
    for (const std::string& raw : game_words) {
        const std::string trimmed = trim_ascii(raw);
        if (trimmed.size() < 2u || trimmed.size() > 12u) continue;
        bool alpha = true;
        for (char ch : trimmed) {
            const unsigned char c = static_cast<unsigned char>(ch);
            if (!((c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z'))) {
                alpha = false;
                break;
            }
        }
        if (alpha) words.push_back(ascii_upper(trimmed));
    }
    if (words.empty()) {
        for (const char* w : kDefaultCodeWords) {
            words.emplace_back(w);
        }
    }
    std::uint64_t state = seed;
    const std::string& word = words[static_cast<std::size_t>(splitmix64(state) % words.size())];
    if (public_listed) {
        const unsigned num = 100u + static_cast<unsigned>(splitmix64(state) % 900u);
        return word + "-" + std::to_string(num);
    }
    const std::size_t alpha_len = std::string_view(kUnambiguousCodeChars).size();
    std::string tail(8u, 'A');
    bool has_digit = false;
    for (int attempt = 0; attempt < 16 && !has_digit; ++attempt) {
        has_digit = false;
        for (std::size_t i = 0u; i < tail.size(); ++i) {
            const char ch = kUnambiguousCodeChars[static_cast<std::size_t>(splitmix64(state) % alpha_len)];
            tail[i] = ch;
            if (ch >= '2' && ch <= '9') has_digit = true;
        }
    }
    if (!has_digit) {
        tail.back() = '7';
    }
    return word + "-" + tail;
}

PlayerNameValidation validate_player_name(std::string_view input, const std::vector<std::string>& blocked_names) {
    PlayerNameValidation res;
    for (char raw : input) {
        const unsigned char c = static_cast<unsigned char>(raw);
        if (raw == '|' || c < 0x20u || c == 0x7Fu) {
            res.error = PlayerNameError::InvalidChars;
            return res;
        }
    }
    TextSanitizeOptions opts;
    opts.max_codepoints = 64u;
    opts.max_combining_marks = 2;
    opts.allow_newlines = false;
    opts.strip_zero_width = true;
    opts.trim_whitespace = true;
    const std::string clean = sanitize_untrusted_text(input, opts);
    if (clean.empty()) {
        res.error = PlayerNameError::Empty;
        return res;
    }
    if (clean.size() > kMaxPlayerNameBytes) {
        res.error = PlayerNameError::TooLong;
        return res;
    }
    if (matches_blocked_list(clean, blocked_names)) {
        res.error = PlayerNameError::Blocked;
        return res;
    }
    res.ok = true;
    res.sanitized = clean;
    return res;
}

HostProfilePanelsController::~HostProfilePanelsController() {
    host_password_.close();
    password_edit_field_.close();
    secure_wipe(text_buffer_);
}

void HostProfilePanelsController::configure(const HostProfileConfig& config) {
    config_ = config;
    if (config_.steady_width < 480.0f) {
        config_.steady_width = 700.0f;
    }
    prng_state_ = (config_.random_seed != 0u) ? config_.random_seed : 0x51A7BEEF12345678ull;
    if (player_name_.empty()) {
        player_name_ = config_.default_player_name.empty()
                           ? effective_strings().get(str_id::kProfileDefaultName)
                           : sanitize_single_line(config_.default_player_name, kMaxPlayerNameBytes);
    }
    if (mode_id_.empty() && !config_.hosting_options.modes.empty()) {
        apply_mode_selection(config_.hosting_options.modes.front().id);
    }
    if (world_id_.empty() && !config_.hosting_options.worlds.empty()) {
        world_id_ = config_.hosting_options.worlds.front().id;
    }
}

void HostProfilePanelsController::set_accessibility(const AccessibilitySettings& settings) {
    accessibility_ = settings;
}

InputBindings HostProfilePanelsController::effective_bindings() const {
    return make_one_handed_bindings(accessibility_.one_handed);
}

const StringCatalog& HostProfilePanelsController::effective_strings() const {
    return strings_ != nullptr ? *strings_ : default_english_catalog();
}

std::string HostProfilePanelsController::resolve_game_text(const std::string& key, const std::string& fallback) const {
    auto it = config_.game_strings.find(key);
    if (it != config_.game_strings.end() && !it->second.empty()) return it->second;
    if (!fallback.empty()) return fallback;
    return key;
}

const HostingMode* HostProfilePanelsController::find_mode(const std::string& id) const {
    for (const HostingMode& m : config_.hosting_options.modes) {
        if (m.id == id) return &m;
    }
    return nullptr;
}

const HostingWorld* HostProfilePanelsController::find_world(const std::string& id) const {
    for (const HostingWorld& w : config_.hosting_options.worlds) {
        if (w.id == id) return &w;
    }
    return nullptr;
}

const HostingRule* HostProfilePanelsController::find_rule(const std::string& key) const {
    for (const HostingRule& r : config_.hosting_options.rules) {
        if (r.key == key) return &r;
    }
    return nullptr;
}

const CharacterEntry* HostProfilePanelsController::find_character(const OverlayHostSnapshot& snapshot,
                                                                  const std::string& id) const {
    for (const CharacterEntry& c : snapshot.catalog.characters) {
        if (c.id == id) return &c;
    }
    return nullptr;
}

std::string HostProfilePanelsController::mode_display_name(const OverlayHostSnapshot& snapshot,
                                                             const std::string& id) const {
    if (const HostingMode* hm = find_mode(id)) {
        return resolve_game_text(hm->name_key, hm->id);
    }
    for (const ModeEntry& m : snapshot.catalog.modes) {
        if (m.id == id) return m.name.empty() ? m.id : m.name;
    }
    return id.empty() ? effective_strings().get(str_id::kHostValueUnknown) : id;
}

std::string HostProfilePanelsController::world_display_name(const OverlayHostSnapshot& snapshot,
                                                              const std::string& id) const {
    if (const HostingWorld* hw = find_world(id)) {
        return resolve_game_text(hw->name_key, hw->id);
    }
    for (const WorldEntry& w : snapshot.catalog.worlds) {
        if (w.id == id) return w.name.empty() ? w.id : w.name;
    }
    return id.empty() ? effective_strings().get(str_id::kHostValueUnknown) : id;
}

std::string HostProfilePanelsController::save_slot_display_name(const OverlayHostSnapshot& snapshot,
                                                                  const std::string& id) const {
    const StringCatalog& tr = effective_strings();
    if (id.empty()) return tr.get(str_id::kHostSlotsNoneSelected);
    for (const SaveSlotEntry& s : snapshot.catalog.save_slots) {
        if (s.id == id) return s.label.empty() ? s.id : s.label;
    }
    return id;
}

std::string HostProfilePanelsController::visibility_label(HostVisibility vis) const {
    const StringCatalog& tr = effective_strings();
    switch (vis) {
    case HostVisibility::FriendsInviteOnly: return tr.get(str_id::kHostVisUnlisted);
    case HostVisibility::LocalNetwork: return tr.get(str_id::kHostVisLocal);
    case HostVisibility::PublicOnline:
    default: return tr.get(str_id::kHostVisPublic);
    }
}

std::string HostProfilePanelsController::format_rule_value(const HostingRule& rule, const HostingValue& val) const {
    const StringCatalog& tr = effective_strings();
    if (rule.type == HostingRuleType::Toggle) {
        return tr.get(val.bool_val ? str_id::kHostToggleOn : str_id::kHostToggleOff);
    }
    for (const HostingRuleChoice* c : choices_for_rule(rule, config_.platform, config_.environment)) {
        if (c->value == val) {
            return resolve_game_text(c->label_key, val.kind == HostingValue::Kind::Number
                                                       ? format_number_classic(val.number_val, rule.whole)
                                                       : val.string_val);
        }
    }
    if (val.kind == HostingValue::Kind::Number) {
        return format_number_classic(val.number_val, rule.whole);
    }
    if (val.kind == HostingValue::Kind::String) {
        return val.string_val;
    }
    return tr.get(val.bool_val ? str_id::kHostToggleOn : str_id::kHostToggleOff);
}

void HostProfilePanelsController::ensure_defaults(const OverlayHostSnapshot& snapshot) {
    if (mode_id_.empty()) {
        if (!config_.hosting_options.modes.empty()) {
            apply_mode_selection(config_.hosting_options.modes.front().id);
        } else if (!snapshot.catalog.modes.empty()) {
            mode_id_ = snapshot.catalog.modes.front().id;
        }
    }
    if (world_id_.empty()) {
        if (!config_.hosting_options.worlds.empty()) {
            world_id_ = config_.hosting_options.worlds.front().id;
        } else if (!snapshot.catalog.worlds.empty()) {
            world_id_ = snapshot.catalog.worlds.front().id;
        }
    }
    if (save_slot_id_.empty() && !snapshot.catalog.save_slots.empty()) {
        save_slot_id_ = snapshot.catalog.save_slots.front().id;
    }
    if (player_name_.empty()) {
        player_name_ = config_.default_player_name.empty()
                           ? effective_strings().get(str_id::kProfileDefaultName)
                           : sanitize_single_line(config_.default_player_name, kMaxPlayerNameBytes);
    }
    if (character_id_.empty() && !snapshot.catalog.characters.empty()) {
        for (const CharacterEntry& c : snapshot.catalog.characters) {
            if (c.active) {
                character_id_ = c.id;
                break;
            }
        }
        if (character_id_.empty()) {
            character_id_ = snapshot.catalog.characters.front().id;
        }
    }
}

void HostProfilePanelsController::apply_mode_selection(const std::string& new_mode_id) {
    const std::string old_mode_id = mode_id_;
    const std::map<std::string, HostingValue> old_defaults =
        old_mode_id.empty() ? std::map<std::string, HostingValue>{}
                            : default_rule_values(config_.hosting_options, old_mode_id);
    mode_id_ = new_mode_id;
    const std::map<std::string, HostingValue> defaults = default_rule_values(config_.hosting_options, new_mode_id);
    for (const auto& kv : defaults) {
        if (is_secret_rule_key(kv.first)) continue;
        const auto cur_it = rule_values_.find(kv.first);
        if (cur_it == rule_values_.end()) {
            rule_values_[kv.first] = kv.second;
            continue;
        }
        const auto old_it = old_defaults.find(kv.first);
        if (old_it != old_defaults.end() && cur_it->second == old_it->second) {
            cur_it->second = kv.second;
        }
    }
}

void HostProfilePanelsController::remember_recent_character(const std::string& id) {
    if (id.empty()) return;
    recent_characters_.erase(std::remove(recent_characters_.begin(), recent_characters_.end(), id),
                             recent_characters_.end());
    recent_characters_.insert(recent_characters_.begin(), id);
    if (recent_characters_.size() > kMaxRecentCharacters) {
        recent_characters_.resize(kMaxRecentCharacters);
    }
}

std::uint64_t HostProfilePanelsController::next_prng() {
    return splitmix64(prng_state_);
}

void HostProfilePanelsController::load_from_host(const HostServices& services) {
    if (!services.has_settings()) return;
    const std::string mode = load_setting_str(services, kSettingHostMode);
    if (!mode.empty()) mode_id_ = sanitize_single_line(mode, 24u);
    const std::string world = load_setting_str(services, kSettingHostWorld);
    if (!world.empty()) world_id_ = sanitize_single_line(world, 32u);
    const std::string vis = load_setting_str(services, kSettingHostVisibility);
    if (!vis.empty()) visibility_ = visibility_from_token(vis);
    const std::string rname = load_setting_str(services, kSettingHostRoomName);
    if (!rname.empty()) room_name_ = sanitize_single_line(rname, kMaxRoomNameBytes);
    const std::string rcode = load_setting_str(services, kSettingHostRoomCode);
    if (!rcode.empty()) {
        const RoomCodeValidation v = validate_host_room_code(rcode, config_.blocked_names);
        if (v.ok) room_code_ = v.normalized;
    }
    const std::string slot = load_setting_str(services, kSettingHostSaveSlot);
    if (!slot.empty()) save_slot_id_ = sanitize_single_line(slot, 32u);
    const std::string rules = load_setting_str(services, kSettingHostRules);
    if (!rules.empty()) {
        const auto loaded = deserialize_rules(rules);
        for (const auto& kv : loaded) {
            rule_values_[kv.first] = kv.second;
        }
    }
    const std::string pname = load_setting_str(services, kSettingProfileName);
    if (!pname.empty()) {
        const PlayerNameValidation pv = validate_player_name(pname, config_.blocked_names);
        if (pv.ok) player_name_ = pv.sanitized;
    }
    const std::string ch = load_setting_str(services, kSettingProfileCharacter);
    if (!ch.empty()) character_id_ = sanitize_single_line(ch, 64u);
    const std::string rec = load_setting_str(services, kSettingProfileRecentChars);
    if (!rec.empty()) recent_characters_ = deserialize_list(rec, kMaxRecentCharacters);
}

bool HostProfilePanelsController::save_to_host(const HostServices& services) const {
    if (!services.has_settings()) return false;
    bool ok = true;
    ok = save_setting_str(services, kSettingHostMode, mode_id_) && ok;
    ok = save_setting_str(services, kSettingHostWorld, world_id_) && ok;
    ok = save_setting_str(services, kSettingHostVisibility, visibility_to_token(visibility_)) && ok;
    ok = save_setting_str(services, kSettingHostRoomName, sanitize_single_line(room_name_, kMaxRoomNameBytes)) && ok;
    ok = save_setting_str(services, kSettingHostRoomCode, room_code_) && ok;
    ok = save_setting_str(services, kSettingHostSaveSlot, save_slot_id_) && ok;
    ok = save_setting_str(services, kSettingHostRules, serialize_rules(rule_values_)) && ok;
    ok = save_setting_str(services, kSettingProfileName, sanitize_single_line(player_name_, kMaxPlayerNameBytes)) && ok;
    ok = save_setting_str(services, kSettingProfileCharacter, character_id_) && ok;
    ok = save_setting_str(services, kSettingProfileRecentChars, serialize_list(recent_characters_)) && ok;
    return ok;
}

void HostProfilePanelsController::clear_slot_arm() noexcept {
    armed_clear_slot_id_.clear();
    clear_needs_release_ = false;
}

void HostProfilePanelsController::push_view(HostProfileView next) {
    const bool was_closed = (view_ == HostProfileView::Closed);
    if (!was_closed && view_ != next) {
        nav_stack_.push_back(view_);
    }
    view_ = next;
    input_dirty_ = false;
    selected_row_id_.clear();
    notice_text_.clear();
    clear_slot_arm();
    char_search_kb_open_ = false;
    if (was_closed) {
        input_processor_.reset();
    }
    if (next == HostProfileView::HostPasswordInput) {
        copy_secret_field(host_password_, password_edit_field_);
        keyboard_.set_field_kind(KeyboardFieldKind::Password, last_system_keyboard_available_);
        keyboard_.reset();
    } else if (next == HostProfileView::HostRoomCodeInput) {
        text_buffer_ = room_code_;
        keyboard_.set_field_kind(KeyboardFieldKind::RoomCode, last_system_keyboard_available_);
        keyboard_.reset();
    } else if (next == HostProfileView::HostRoomNameInput) {
        text_buffer_ = room_name_;
        keyboard_.set_field_kind(KeyboardFieldKind::Text, last_system_keyboard_available_);
        keyboard_.reset();
    } else if (next == HostProfileView::ProfileNameInput) {
        text_buffer_ = player_name_;
        keyboard_.set_field_kind(KeyboardFieldKind::Text, last_system_keyboard_available_);
        keyboard_.reset();
    } else if (next == HostProfileView::HostRuleTextInput) {
        keyboard_.set_field_kind(KeyboardFieldKind::Text, last_system_keyboard_available_);
        keyboard_.reset();
    } else if (next == HostProfileView::Characters) {
        preview_dwell_sec_ = 0.0f;
        keyboard_.set_field_kind(KeyboardFieldKind::Text, last_system_keyboard_available_);
        keyboard_.reset();
    }
}

void HostProfilePanelsController::pop_view() {
    if (view_ == HostProfileView::HostPasswordInput) {
        password_edit_field_.close();
    }
    input_dirty_ = false;
    notice_text_.clear();
    selected_row_id_.clear();
    clear_slot_arm();
    char_search_kb_open_ = false;
    secure_wipe(text_buffer_);
    if (nav_stack_.empty()) {
        input_processor_.reset();
        view_ = HostProfileView::Closed;
        return;
    }
    view_ = nav_stack_.back();
    nav_stack_.pop_back();
}

void HostProfilePanelsController::request_back_from_input() {
    if (input_dirty_) {
        discard_return_view_ = view_;
        discard_choice_ = 0;
        view_ = HostProfileView::ConfirmDiscard;
        selected_row_id_ = kRowDiscardKeep;
        notice_text_.clear();
        return;
    }
    pop_view();
}

void HostProfilePanelsController::open_host_quick(const OverlayHostSnapshot& snapshot) {
    ensure_defaults(snapshot);
    const bool was_closed = (view_ == HostProfileView::Closed);
    nav_stack_.clear();
    view_ = HostProfileView::HostQuick;
    selected_row_id_.clear();
    notice_text_.clear();
    input_dirty_ = false;
    clear_slot_arm();
    if (was_closed) input_processor_.reset();
}

void HostProfilePanelsController::open_host_advanced(const OverlayHostSnapshot& snapshot) {
    ensure_defaults(snapshot);
    const bool was_closed = (view_ == HostProfileView::Closed);
    nav_stack_.clear();
    view_ = HostProfileView::HostAdvanced;
    selected_row_id_.clear();
    notice_text_.clear();
    input_dirty_ = false;
    clear_slot_arm();
    if (was_closed) input_processor_.reset();
}

void HostProfilePanelsController::open_profile(const OverlayHostSnapshot& snapshot) {
    ensure_defaults(snapshot);
    const bool was_closed = (view_ == HostProfileView::Closed);
    nav_stack_.clear();
    view_ = HostProfileView::Profile;
    selected_row_id_.clear();
    notice_text_.clear();
    input_dirty_ = false;
    clear_slot_arm();
    if (was_closed) input_processor_.reset();
}

void HostProfilePanelsController::open_characters(const OverlayHostSnapshot& snapshot) {
    ensure_defaults(snapshot);
    const bool was_closed = (view_ == HostProfileView::Closed);
    nav_stack_.clear();
    view_ = HostProfileView::Characters;
    character_search_.clear();
    char_search_kb_open_ = false;
    preview_character_id_.clear();
    preview_dwell_sec_ = 0.0f;
    selected_row_id_.clear();
    notice_text_.clear();
    input_dirty_ = false;
    clear_slot_arm();
    if (was_closed) input_processor_.reset();
}

void HostProfilePanelsController::close() {
    host_password_.close();
    password_edit_field_.close();
    secure_wipe(text_buffer_);
    nav_stack_.clear();
    view_ = HostProfileView::Closed;
    discard_return_view_ = HostProfileView::Closed;
    input_dirty_ = false;
    clear_slot_arm();
    char_search_kb_open_ = false;
    notice_text_.clear();
    selected_row_id_.clear();
    input_processor_.reset();
}

void HostProfilePanelsController::apply_action_updates(const std::vector<ActionStatus>& updates) {
    const StringCatalog& tr = effective_strings();
    for (const ActionStatus& st : updates) {
        if (st.request_id == 0u) continue;
        if (st.state != ActionResultState::Failed && st.state != ActionResultState::Denied) continue;
        if (st.request_id == pending_host_request_id_) {
            if (ascii_iequals(st.error_code, "TAKEN") || ascii_iequals(st.error_code, "ROOM_CODE_TAKEN")) {
                notice_text_ = tr.get(str_id::kHostCodeErrTaken);
            } else if (!st.error_code.empty()) {
                notice_text_ = tr.server_error_text(st.error_code);
            } else if (!st.message.empty()) {
                if (!host_password_.empty()) {
                    RedactionContext ctx;
                    ctx.passwords.emplace_back(host_password_.value_for_auth());
                    const std::string redacted = redact_for_bug_report(st.message, ctx);
                    for (std::string& pw : ctx.passwords) {
                        secure_wipe(pw);
                    }
                    notice_text_ = sanitize_single_line(redacted, 160u);
                } else {
                    notice_text_ = sanitize_single_line(st.message, 160u);
                }
            }
        } else if (st.request_id == pending_profile_request_id_) {
            if (ascii_iequals(st.error_code, "BLOCKED_NAME")) {
                notice_text_ = tr.get(str_id::kProfileNameErrBlocked);
            } else if (ascii_iequals(st.error_code, "INVALID_NAME")) {
                notice_text_ = tr.get(str_id::kProfileNameErrChars);
            } else if (!st.error_code.empty()) {
                notice_text_ = tr.server_error_text(st.error_code);
            } else if (!st.message.empty()) {
                notice_text_ = sanitize_single_line(st.message, 160u);
            }
        }
    }
}

void HostProfilePanelsController::sync_state(const OverlayHostSnapshot& snapshot) {
    ensure_defaults(snapshot);
    apply_action_updates(snapshot.action_updates);
    if (open()) {
        sync_selection(build_active_rows(snapshot, effective_bindings()));
    }
}

void HostProfilePanelsController::dispatch_host_start(const OverlayHostSnapshot& snapshot, IOverlayHost& host,
                                                      HostProfileStepResult& res) {
    const StringCatalog& tr = effective_strings();
    std::string effective_code;
    if (visibility_ != HostVisibility::LocalNetwork) {
        if (!room_code_.empty()) {
            const RoomCodeValidation v = validate_host_room_code(room_code_, config_.blocked_names);
            if (!v.ok) {
                notice_text_ = room_code_error_text(v.error);
                res.notice = notice_text_;
                return;
            }
            effective_code = v.normalized;
        } else {
            effective_code = generate_random_room_code(visibility_ == HostVisibility::PublicOnline,
                                                       config_.room_code_words, next_prng());
        }
    }

    const HostingMode* hm = find_mode(mode_id_);
    const std::string eff_world =
        (hm == nullptr || is_world_visible(*hm, rule_values_)) ? world_id_ : std::string();
    const std::string eff_name = room_name_.empty() ? std::string() : sanitize_single_line(room_name_, kMaxRoomNameBytes);

    last_host_request_ = HostRoomRequest{};
    last_host_request_.mode_id = mode_id_;
    last_host_request_.world_id = eff_world;
    last_host_request_.save_slot_id = save_slot_id_;
    last_host_request_.room_name = eff_name;
    last_host_request_.room_code = effective_code;
    last_host_request_.visibility = visibility_;
    last_host_request_.has_password = !host_password_.empty();
    if (!config_.hosting_options.rules.empty()) {
        const auto active_rules =
            rules_for_mode(config_.hosting_options, mode_id_, config_.platform, config_.environment);
        for (const HostingRule* rule : active_rules) {
            if (is_secret_rule_key(rule->key)) continue;
            auto it = rule_values_.find(rule->key);
            last_host_request_.rules[rule->key] = (it != rule_values_.end()) ? it->second : rule->default_value;
        }
    } else {
        for (const auto& kv : rule_values_) {
            if (!is_secret_rule_key(kv.first)) {
                last_host_request_.rules[kv.first] = kv.second;
            }
        }
    }

    OverlayAction act;
    act.request_id = next_request_id_++;
    act.kind = OverlayActionKind::HostRoom;
    act.action_id = kActHostRoom;
    act.target_id = effective_code;
    act.arg = mode_id_;
    act.value.assign(host_password_.value_for_auth());

    pending_host_request_id_ = act.request_id;
    ActionStatus st = host.dispatch(act);
    secure_wipe(act.value);

    save_to_host(snapshot.services);
    res.settings_changed = true;
    res.action_dispatched = true;
    res.action_status = st;

    if (st.state == ActionResultState::Failed || st.state == ActionResultState::Denied) {
        apply_action_updates({st});
        res.notice = notice_text_;
        return;
    }
    const std::string code_display = effective_code.empty() ? visibility_label(visibility_) : effective_code;
    notice_text_ = tr.format(str_id::kHostNoticeStarted, {{"code", code_display}});
    res.notice = notice_text_;
}

void HostProfilePanelsController::dispatch_profile_save(IOverlayHost& host, const HostServices& services,
                                                        HostProfileStepResult& res) {
    const StringCatalog& tr = effective_strings();
    const PlayerNameValidation v = validate_player_name(text_buffer_, config_.blocked_names);
    if (!v.ok) {
        notice_text_ = player_name_error_text(v.error);
        res.notice = notice_text_;
        return;
    }

    OverlayAction act;
    act.request_id = next_request_id_++;
    act.kind = OverlayActionKind::SaveProfile;
    act.action_id = kActSaveProfile;
    act.value = v.sanitized;
    pending_profile_request_id_ = act.request_id;
    res.action_dispatched = true;
    res.action_status = host.dispatch(act);
    if (res.action_status.state == ActionResultState::Failed || res.action_status.state == ActionResultState::Denied) {
        input_dirty_ = true;
        apply_action_updates({res.action_status});
        res.notice = notice_text_;
        return;
    }
    player_name_ = v.sanitized;
    save_to_host(services);
    res.settings_changed = true;
    input_dirty_ = false;
    pop_view();
    notice_text_ = tr.format(str_id::kProfileNameSaved, {{"name", player_name_}});
    res.notice = notice_text_;
}

void HostProfilePanelsController::dispatch_pick_character(const std::string& id, const HostServices& services,
                                                          IOverlayHost& host, HostProfileStepResult& res) {
    if (id.empty()) return;
    character_id_ = id;
    remember_recent_character(id);
    save_to_host(services);
    res.settings_changed = true;

    OverlayAction act;
    act.request_id = next_request_id_++;
    act.kind = OverlayActionKind::PickCharacter;
    act.action_id = kActPickChar;
    act.target_id = id;
    res.action_dispatched = true;
    res.action_status = host.dispatch(act);
}

void HostProfilePanelsController::step_rule(const HostingRule& rule, int delta, const HostServices& services,
                                            HostProfileStepResult& res) {
    auto it = rule_values_.find(rule.key);
    HostingValue cur = (it != rule_values_.end()) ? it->second : rule.default_value;
    if (rule.type == HostingRuleType::Toggle) {
        cur = HostingValue::make_bool(!cur.bool_val);
    } else if (rule.type == HostingRuleType::Choice ||
               (rule.type == HostingRuleType::Number && !rule.choices.empty())) {
        const auto choices = choices_for_rule(rule, config_.platform, config_.environment);
        if (choices.empty()) return;
        int idx = 0;
        for (std::size_t i = 0u; i < choices.size(); ++i) {
            if (choices[i]->value == cur) {
                idx = static_cast<int>(i);
                break;
            }
        }
        const int n = static_cast<int>(choices.size());
        const int next = (idx + delta % n + n) % n;
        cur = choices[static_cast<std::size_t>(next)]->value;
    } else if (rule.type == HostingRuleType::Number) {
        const double step = (rule.has_step && rule.step_value > 0.0) ? rule.step_value : 1.0;
        double next = cur.number_val + static_cast<double>(delta) * step;
        if (rule.has_min) next = std::max(next, rule.min_value);
        if (rule.has_max) next = std::min(next, rule.max_value);
        if (rule.whole) next = std::round(next);
        cur = HostingValue::make_number(next);
    } else {
        return;
    }
    std::string err;
    if (!validate_rule_value(rule, cur, err)) {
        notice_text_ = effective_strings().format(str_id::kHostRuleInvalid, {{"reason", err}});
        res.notice = notice_text_;
        return;
    }
    rule_values_[rule.key] = cur;
    save_to_host(services);
    res.settings_changed = true;
}

void HostProfilePanelsController::update_character_preview(const OverlayHostSnapshot& snapshot, float dt_sec) {
    if (view_ != HostProfileView::Characters) return;
    const float safe_dt = (std::isfinite(dt_sec) && dt_sec > 0.0f && dt_sec < 0.5f) ? dt_sec : 0.0f;
    if (!is_row_prefix(selected_row_id_, kPrefixChar)) {
        preview_character_id_.clear();
        preview_dwell_sec_ = 0.0f;
        return;
    }
    const std::string cid = selected_row_id_.substr(std::string_view(kPrefixChar).size());
    if (find_character(snapshot, cid) == nullptr) {
        preview_character_id_.clear();
        preview_dwell_sec_ = 0.0f;
        return;
    }
    if (cid != preview_character_id_) {
        preview_character_id_ = cid;
        preview_dwell_sec_ = 0.0f;
    } else {
        preview_dwell_sec_ = std::min(10.0f, preview_dwell_sec_ + safe_dt);
    }
}

std::string HostProfilePanelsController::room_code_error_text(RoomCodeError err) const {
    const StringCatalog& tr = effective_strings();
    switch (err) {
    case RoomCodeError::TooShort: return tr.get(str_id::kHostCodeErrTooShort);
    case RoomCodeError::TooLong: return tr.get(str_id::kHostCodeErrTooLong);
    case RoomCodeError::LeadingDash: return tr.get(str_id::kHostCodeErrLeadingDash);
    case RoomCodeError::AllDigits: return tr.get(str_id::kHostCodeErrAllDigits);
    case RoomCodeError::Reserved: return tr.get(str_id::kHostCodeErrReserved);
    case RoomCodeError::Blocked: return tr.get(str_id::kHostCodeErrBlocked);
    case RoomCodeError::InvalidChars:
    default: return tr.get(str_id::kHostCodeErrChars);
    }
}

std::string HostProfilePanelsController::player_name_error_text(PlayerNameError err) const {
    const StringCatalog& tr = effective_strings();
    switch (err) {
    case PlayerNameError::Empty: return tr.get(str_id::kProfileNameErrEmpty);
    case PlayerNameError::TooLong: return tr.get(str_id::kProfileNameErrTooLong);
    case PlayerNameError::Blocked: return tr.get(str_id::kProfileNameErrBlocked);
    case PlayerNameError::InvalidChars:
    default: return tr.get(str_id::kProfileNameErrChars);
    }
}

std::string HostProfilePanelsController::format_hint(const char* key, const InputBindings& bindings) const {
    return format_hint_template(effective_strings().get(key), device_tracker_.device(),
                                device_tracker_.gamepad_style(), bindings);
}

std::vector<MenuRow> HostProfilePanelsController::build_host_quick_rows(const OverlayHostSnapshot& snapshot,
                                                                        const InputBindings& bindings) const {
    const StringCatalog& tr = effective_strings();
    std::vector<MenuRow> rows;
    const std::string setup_grp = tr.get(str_id::kHostGroupSetup);
    const std::string act_grp = tr.get(str_id::kHostGroupActions);

    {
        MenuRow r;
        r.id = kRowHostMode;
        r.group = setup_grp;
        r.label = tr.get(str_id::kHostRowMode);
        r.value_text = mode_display_name(snapshot, mode_id_);
        rows.push_back(std::move(r));
    }
    const HostingMode* hm = find_mode(mode_id_);
    const bool show_world = (hm == nullptr || is_world_visible(*hm, rule_values_)) &&
                            (!config_.hosting_options.worlds.empty() || !snapshot.catalog.worlds.empty());
    if (show_world) {
        MenuRow r;
        r.id = kRowHostWorld;
        r.group = setup_grp;
        r.label = tr.get(str_id::kHostRowWorld);
        r.value_text = world_display_name(snapshot, world_id_);
        rows.push_back(std::move(r));
    }
    if (!snapshot.catalog.save_slots.empty()) {
        MenuRow r;
        r.id = kRowHostSlot;
        r.group = setup_grp;
        r.label = tr.get(str_id::kHostRowSaveSlot);
        r.value_text = save_slot_display_name(snapshot, save_slot_id_);
        rows.push_back(std::move(r));
    }
    {
        MenuRow r;
        r.id = kRowHostVis;
        r.group = setup_grp;
        r.label = tr.get(str_id::kHostRowVisibility);
        r.value_text = visibility_label(visibility_);
        rows.push_back(std::move(r));
    }
    {
        MenuRow r;
        r.id = kRowHostPw;
        r.group = setup_grp;
        r.label = tr.get(str_id::kHostRowPassword);
        r.value_text = tr.get(host_password_.empty() ? str_id::kHostRowPasswordNone : str_id::kHostRowPasswordSet);
        r.description = format_hint(str_id::kHostRowPasswordDesc, bindings);
        rows.push_back(std::move(r));
    }
    {
        MenuRow s;
        s.id = kRowHostStart;
        s.group = act_grp;
        s.label = tr.get(str_id::kHostRowStart);
        s.tone = MenuRowTone::Positive;
        rows.push_back(std::move(s));
    }
    {
        MenuRow a;
        a.id = kRowHostAdv;
        a.group = act_grp;
        a.label = tr.get(str_id::kHostRowAllSettings);
        rows.push_back(std::move(a));
    }
    return rows;
}

std::vector<MenuRow> HostProfilePanelsController::build_host_advanced_rows(const OverlayHostSnapshot& snapshot,
                                                                           const InputBindings& bindings) const {
    const StringCatalog& tr = effective_strings();
    std::vector<MenuRow> rows;
    const std::string setup_grp = tr.get(str_id::kHostGroupSetup);
    const std::string room_grp = tr.get(str_id::kHostGroupRoom);
    const std::string act_grp = tr.get(str_id::kHostGroupActions);

    {
        MenuRow r;
        r.id = kRowHostMode;
        r.group = setup_grp;
        r.label = tr.get(str_id::kHostRowMode);
        r.value_text = mode_display_name(snapshot, mode_id_);
        rows.push_back(std::move(r));
    }
    const HostingMode* hm = find_mode(mode_id_);
    const bool show_world = (hm == nullptr || is_world_visible(*hm, rule_values_)) &&
                            (!config_.hosting_options.worlds.empty() || !snapshot.catalog.worlds.empty());
    if (show_world) {
        MenuRow r;
        r.id = kRowHostWorld;
        r.group = setup_grp;
        r.label = tr.get(str_id::kHostRowWorld);
        r.value_text = world_display_name(snapshot, world_id_);
        rows.push_back(std::move(r));
    }
    {
        const auto active_rules =
            rules_for_mode(config_.hosting_options, mode_id_, config_.platform, config_.environment);
        std::size_t visible_count = 0u;
        int changed = 0;
        for (const HostingRule* rule : active_rules) {
            if (is_secret_rule_key(rule->key)) continue;
            ++visible_count;
            auto it = rule_values_.find(rule->key);
            if (it != rule_values_.end() && it->second != rule->default_value) ++changed;
        }
        MenuRow r;
        r.id = kRowHostRules;
        r.group = setup_grp;
        r.label = tr.get(str_id::kHostRowRules);
        r.value_text = changed > 0 ? tr.format(str_id::kHostRulesChangedCount, {{"count", std::to_string(changed)}})
                                   : tr.format(str_id::kHostRulesActiveCount,
                                               {{"count", std::to_string(visible_count)}});
        rows.push_back(std::move(r));
    }
    if (!snapshot.catalog.save_slots.empty()) {
        MenuRow r;
        r.id = kRowHostSlot;
        r.group = setup_grp;
        r.label = tr.get(str_id::kHostRowSaveSlot);
        r.value_text = save_slot_display_name(snapshot, save_slot_id_);
        rows.push_back(std::move(r));
    }

    {
        MenuRow r;
        r.id = kRowHostName;
        r.group = room_grp;
        r.label = tr.get(str_id::kHostRowRoomName);
        r.value_text = room_name_.empty() ? tr.get(str_id::kHostRowRoomNameDefault) : room_name_;
        rows.push_back(std::move(r));
    }
    {
        MenuRow r;
        r.id = kRowHostVis;
        r.group = room_grp;
        r.label = tr.get(str_id::kHostRowVisibility);
        r.value_text = visibility_label(visibility_);
        rows.push_back(std::move(r));
    }
    if (visibility_ != HostVisibility::LocalNetwork) {
        MenuRow r;
        r.id = kRowHostCode;
        r.group = room_grp;
        r.label = tr.get(str_id::kHostRowRoomCode);
        r.value_text = room_code_.empty() ? tr.get(str_id::kHostRowRoomCodeAuto) : room_code_;
        r.description = tr.get(str_id::kHostCodeSubtitle);
        rows.push_back(std::move(r));
    }
    {
        MenuRow r;
        r.id = kRowHostPw;
        r.group = room_grp;
        r.label = tr.get(str_id::kHostRowPassword);
        r.value_text = tr.get(host_password_.empty() ? str_id::kHostRowPasswordNone : str_id::kHostRowPasswordSet);
        r.description = format_hint(str_id::kHostRowPasswordDesc, bindings);
        rows.push_back(std::move(r));
    }
    {
        MenuRow s;
        s.id = kRowHostStart;
        s.group = act_grp;
        s.label = tr.get(str_id::kHostRowStart);
        s.tone = MenuRowTone::Positive;
        rows.push_back(std::move(s));
    }
    return rows;
}

std::vector<MenuRow> HostProfilePanelsController::build_mode_rows(const OverlayHostSnapshot& snapshot) const {
    std::vector<MenuRow> rows;
    if (!config_.hosting_options.modes.empty()) {
        for (const HostingMode& m : config_.hosting_options.modes) {
            MenuRow r;
            r.id = std::string(kPrefixMode) + m.id;
            r.label = resolve_game_text(m.name_key, m.id);
            r.description = resolve_game_text(m.help_key, "");
            if (m.id == mode_id_) {
                r.value_text = effective_strings().get(str_id::kCharsActive);
                r.tone = MenuRowTone::Active;
            }
            rows.push_back(std::move(r));
        }
    } else {
        for (const ModeEntry& m : snapshot.catalog.modes) {
            MenuRow r;
            r.id = std::string(kPrefixMode) + m.id;
            r.label = m.name.empty() ? m.id : m.name;
            r.description = m.description;
            if (m.id == mode_id_) {
                r.value_text = effective_strings().get(str_id::kCharsActive);
                r.tone = MenuRowTone::Active;
            }
            rows.push_back(std::move(r));
        }
    }
    return rows;
}

std::vector<MenuRow> HostProfilePanelsController::build_world_rows(const OverlayHostSnapshot& snapshot) const {
    std::vector<MenuRow> rows;
    if (!config_.hosting_options.worlds.empty()) {
        for (const HostingWorld& w : config_.hosting_options.worlds) {
            MenuRow r;
            r.id = std::string(kPrefixWorld) + w.id;
            r.group = resolve_game_text(w.group_key, "");
            r.label = resolve_game_text(w.name_key, w.id);
            if (w.id == world_id_) {
                r.value_text = effective_strings().get(str_id::kCharsActive);
                r.tone = MenuRowTone::Active;
            }
            rows.push_back(std::move(r));
        }
    } else {
        for (const WorldEntry& w : snapshot.catalog.worlds) {
            MenuRow r;
            r.id = std::string(kPrefixWorld) + w.id;
            r.group = w.group;
            r.label = w.name.empty() ? w.id : w.name;
            if (w.id == world_id_) {
                r.value_text = effective_strings().get(str_id::kCharsActive);
                r.tone = MenuRowTone::Active;
            }
            rows.push_back(std::move(r));
        }
    }
    return rows;
}

std::vector<MenuRow> HostProfilePanelsController::build_rule_rows() const {
    const StringCatalog& tr = effective_strings();
    std::vector<MenuRow> rows;
    const auto active = rules_for_mode(config_.hosting_options, mode_id_, config_.platform, config_.environment);
    if (active.empty()) {
        MenuRow e;
        e.id = kRowRulesEmpty;
        e.label = tr.get(str_id::kHostRulesEmpty);
        rows.push_back(std::move(e));
        return rows;
    }
    for (const HostingRule* rule : active) {
        if (is_secret_rule_key(rule->key)) continue;
        auto it = rule_values_.find(rule->key);
        const HostingValue val = (it != rule_values_.end()) ? it->second : rule->default_value;
        MenuRow r;
        r.id = std::string(kPrefixRule) + rule->key;
        r.group = rule->group_key.empty() ? tr.get(str_id::kHostGroupGeneral)
                                          : resolve_game_text(rule->group_key, rule->group_key);
        r.label = resolve_game_text(rule->label_key, rule->key);
        r.description = resolve_game_text(rule->help_key, "");
        r.value_text = format_rule_value(*rule, val);
        r.tone = (val != rule->default_value) ? MenuRowTone::Active : MenuRowTone::None;
        rows.push_back(std::move(r));
    }
    return rows;
}

std::vector<MenuRow> HostProfilePanelsController::build_save_slot_rows(const OverlayHostSnapshot& snapshot) const {
    const StringCatalog& tr = effective_strings();
    std::vector<MenuRow> rows;
    if (snapshot.catalog.save_slots.empty()) {
        MenuRow e;
        e.id = kRowSlotsEmpty;
        e.label = tr.get(str_id::kHostSlotsEmptyList);
        rows.push_back(std::move(e));
        return rows;
    }
    for (const SaveSlotEntry& s : snapshot.catalog.save_slots) {
        MenuRow r;
        r.id = std::string(kPrefixSlot) + s.id;
        r.label = s.label.empty() ? s.id : s.label;
        r.description = s.summary;
        const bool armed = (!armed_clear_slot_id_.empty() && armed_clear_slot_id_ == s.id);
        if (armed) {
            r.confirming = true;
            r.tone = MenuRowTone::Danger;
            r.value_text = tr.get(str_id::kHostSlotsReady);
        } else if (s.empty) {
            r.value_text = tr.get(str_id::kHostSlotsEmpty);
            r.tone = MenuRowTone::Neutral;
        } else if (s.id == save_slot_id_) {
            r.value_text = tr.get(str_id::kCharsActive);
            r.tone = MenuRowTone::Active;
        } else {
            r.value_text = tr.get(str_id::kHostSlotsReady);
            r.tone = MenuRowTone::Positive;
        }
        rows.push_back(std::move(r));
    }
    return rows;
}

std::vector<MenuRow> HostProfilePanelsController::build_profile_rows(const OverlayHostSnapshot& snapshot) const {
    const StringCatalog& tr = effective_strings();
    std::vector<MenuRow> rows;
    const std::string id_grp = tr.get(str_id::kProfileGroupIdentity);
    {
        MenuRow r;
        r.id = kRowProfName;
        r.group = id_grp;
        r.label = tr.get(str_id::kProfileRowName);
        r.value_text = player_name_.empty() ? tr.get(str_id::kProfileDefaultName) : player_name_;
        rows.push_back(std::move(r));
    }
    {
        MenuRow r;
        r.id = kRowProfChar;
        r.group = id_grp;
        r.label = tr.get(str_id::kProfileRowCharacter);
        const CharacterEntry* c = find_character(snapshot, character_id_);
        r.value_text = (c != nullptr && !c->name.empty()) ? c->name
                                                          : (character_id_.empty() ? tr.get(str_id::kHostValueUnknown)
                                                                                   : character_id_);
        rows.push_back(std::move(r));
    }
    if (config_.show_server_row) {
        MenuRow r;
        r.id = kRowProfServer;
        r.group = tr.get(str_id::kProfileGroupNetwork);
        r.label = tr.get(str_id::kProfileRowServer);
        r.description = tr.get(str_id::kProfileRowServerDesc);
        r.value_text = snapshot.lobby.active_server;
        rows.push_back(std::move(r));
    }
    return rows;
}

std::vector<MenuRow> HostProfilePanelsController::build_character_rows(const OverlayHostSnapshot& snapshot) const {
    const StringCatalog& tr = effective_strings();
    std::vector<MenuRow> rows;

    const std::string rec_grp = tr.get(str_id::kCharsGroupRecent);
    const std::string all_grp = tr.get(str_id::kCharsGroupAll);
    std::vector<std::string> shown_recent;
    for (const std::string& rid : recent_characters_) {
        const CharacterEntry* c = find_character(snapshot, rid);
        if (c == nullptr) continue;
        if (!ascii_contains_ci(c->name, character_search_) && !ascii_contains_ci(c->group, character_search_)) {
            continue;
        }
        shown_recent.push_back(c->id);
        MenuRow r;
        r.id = std::string(kPrefixChar) + c->id;
        r.group = rec_grp;
        r.label = c->name.empty() ? c->id : c->name;
        if (c->id == character_id_) {
            r.value_text = tr.get(str_id::kCharsActive);
            r.tone = MenuRowTone::Active;
        }
        rows.push_back(std::move(r));
    }
    std::vector<std::string> group_order;
    std::vector<std::vector<const CharacterEntry*>> grouped;
    for (const CharacterEntry& c : snapshot.catalog.characters) {
        if (std::find(shown_recent.begin(), shown_recent.end(), c.id) != shown_recent.end()) continue;
        if (!ascii_contains_ci(c.name, character_search_) && !ascii_contains_ci(c.group, character_search_)) {
            continue;
        }
        const std::string grp = c.group.empty() ? all_grp : c.group;
        auto it = std::find(group_order.begin(), group_order.end(), grp);
        if (it == group_order.end()) {
            group_order.push_back(grp);
            grouped.push_back({&c});
        } else {
            const std::size_t idx = static_cast<std::size_t>(it - group_order.begin());
            grouped[idx].push_back(&c);
        }
    }
    for (std::size_t gi = 0u; gi < group_order.size(); ++gi) {
        for (const CharacterEntry* c : grouped[gi]) {
            MenuRow r;
            r.id = std::string(kPrefixChar) + c->id;
            r.group = group_order[gi];
            r.label = c->name.empty() ? c->id : c->name;
            if (c->id == character_id_) {
                r.value_text = tr.get(str_id::kCharsActive);
                r.tone = MenuRowTone::Active;
            }
            rows.push_back(std::move(r));
        }
    }
    if (rows.empty()) {
        MenuRow e;
        e.id = kRowCharsEmpty;
        e.label = tr.get(str_id::kCharsEmpty);
        rows.push_back(std::move(e));
    }
    if (char_search_kb_open_ && keyboard_.should_show_on_screen(device_tracker_.device())) {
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

std::vector<MenuRow> HostProfilePanelsController::build_discard_rows() const {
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

std::vector<MenuRow> HostProfilePanelsController::build_text_input_rows() const {
    const StringCatalog& tr = effective_strings();
    std::vector<MenuRow> rows;
    if (view_ == HostProfileView::HostRoomNameInput) {
        MenuRow f;
        f.id = kRowInputField;
        f.label = tr.get(str_id::kHostNameInputTitle);
        f.value_text = text_buffer_.empty() ? tr.get(str_id::kHostNameInputPlaceholder) : text_buffer_;
        f.tone = MenuRowTone::Active;
        rows.push_back(std::move(f));
        MenuRow s;
        s.id = kRowInputSubmit;
        s.label = tr.get(str_id::kHostNameSubmit);
        rows.push_back(std::move(s));
    } else if (view_ == HostProfileView::HostRoomCodeInput) {
        MenuRow f;
        f.id = kRowInputField;
        f.label = tr.get(str_id::kHostCodeTitle);
        f.value_text = text_buffer_.empty() ? tr.get(str_id::kHostCodePlaceholder) : text_buffer_;
        f.tone = MenuRowTone::Active;
        rows.push_back(std::move(f));
        MenuRow rnd;
        rnd.id = kRowInputRandom;
        rnd.label = tr.get(str_id::kHostCodeRandom);
        rows.push_back(std::move(rnd));
        MenuRow s;
        s.id = kRowInputSubmit;
        s.label = tr.get(str_id::kHostCodeSubmit);
        rows.push_back(std::move(s));
    } else if (view_ == HostProfileView::HostPasswordInput) {
        MenuRow f;
        f.id = kRowInputField;
        f.label = tr.get(str_id::kHostRowPassword);
        f.value_text = password_edit_field_.empty() ? tr.get(str_id::kHostPwPlaceholder)
                                                    : password_edit_field_.display_for_draw_list();
        f.tone = MenuRowTone::Active;
        rows.push_back(std::move(f));
        MenuRow s;
        s.id = kRowInputSubmit;
        s.label = tr.get(str_id::kHostPwSubmit);
        rows.push_back(std::move(s));
    } else if (view_ == HostProfileView::HostRuleTextInput) {
        const HostingRule* hr = find_rule(editing_rule_key_);
        MenuRow f;
        f.id = kRowInputField;
        f.label = hr ? resolve_game_text(hr->label_key, hr->key) : editing_rule_key_;
        f.value_text = text_buffer_;
        f.tone = MenuRowTone::Active;
        rows.push_back(std::move(f));
        MenuRow s;
        s.id = kRowInputSubmit;
        s.label = tr.get(str_id::kHostRuleTextTitle);
        rows.push_back(std::move(s));
    } else if (view_ == HostProfileView::ProfileNameInput) {
        MenuRow f;
        f.id = kRowInputField;
        f.label = tr.get(str_id::kProfileNameTitle);
        f.value_text = text_buffer_.empty() ? tr.get(str_id::kProfileNamePlaceholder) : text_buffer_;
        f.tone = MenuRowTone::Active;
        rows.push_back(std::move(f));
        MenuRow s;
        s.id = kRowInputSubmit;
        s.label = tr.get(str_id::kProfileNameSubmit);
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

std::vector<MenuRow> HostProfilePanelsController::build_active_rows(const OverlayHostSnapshot& snapshot,
                                                                    const InputBindings& bindings) const {
    switch (view_) {
    case HostProfileView::HostQuick: return build_host_quick_rows(snapshot, bindings);
    case HostProfileView::HostAdvanced: return build_host_advanced_rows(snapshot, bindings);
    case HostProfileView::HostModes: return build_mode_rows(snapshot);
    case HostProfileView::HostWorlds: return build_world_rows(snapshot);
    case HostProfileView::HostRules: return build_rule_rows();
    case HostProfileView::HostSaveSlots: return build_save_slot_rows(snapshot);
    case HostProfileView::Profile: return build_profile_rows(snapshot);
    case HostProfileView::Characters: return build_character_rows(snapshot);
    case HostProfileView::ConfirmDiscard: return build_discard_rows();
    case HostProfileView::HostRoomNameInput:
    case HostProfileView::HostRoomCodeInput:
    case HostProfileView::HostPasswordInput:
    case HostProfileView::HostRuleTextInput:
    case HostProfileView::ProfileNameInput: return build_text_input_rows();
    case HostProfileView::Closed:
    default: return {};
    }
}

void HostProfilePanelsController::sync_selection(const std::vector<MenuRow>& rows) {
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

void HostProfilePanelsController::move_selection(int delta, const std::vector<MenuRow>& rows) {
    if (rows.empty() || delta == 0) return;
    int cur = 0;
    for (std::size_t i = 0u; i < rows.size(); ++i) {
        if (rows[i].id == selected_row_id_) {
            cur = static_cast<int>(i);
            break;
        }
    }
    const int n = static_cast<int>(rows.size());
    int next = cur;
    const int step_dir = delta > 0 ? 1 : -1;
    for (int step = 0; step < n; ++step) {
        next = (next + step_dir + n) % n;
        const MenuRow& cand = rows[static_cast<std::size_t>(next)];
        if (!cand.disabled && !is_info_row(cand.id)) {
            selected_row_id_ = cand.id;
            return;
        }
    }
}

void HostProfilePanelsController::jump_character_group(int delta, const std::vector<MenuRow>& rows) {
    std::vector<std::size_t> group_starts;
    std::string prev_grp;
    for (std::size_t i = 0u; i < rows.size(); ++i) {
        if (!is_row_prefix(rows[i].id, kPrefixChar)) continue;
        if (group_starts.empty() || rows[i].group != prev_grp) {
            group_starts.push_back(i);
            prev_grp = rows[i].group;
        }
    }
    if (group_starts.empty()) return;
    int cur_g = 0;
    for (std::size_t i = 0u; i < rows.size(); ++i) {
        if (rows[i].id == selected_row_id_) {
            for (std::size_t g = 0u; g < group_starts.size(); ++g) {
                if (i >= group_starts[g]) cur_g = static_cast<int>(g);
            }
            break;
        }
    }
    const int gn = static_cast<int>(group_starts.size());
    const int target_g = (cur_g + (delta >= 0 ? 1 : -1) + gn) % gn;
    selected_row_id_ = rows[group_starts[static_cast<std::size_t>(target_g)]].id;
}

HostProfileStepResult HostProfilePanelsController::handle_input(const InputFrame& frame,
                                                                const OverlayHostSnapshot& snapshot,
                                                                IOverlayHost& host, const InputBindings& bindings,
                                                                const RepeatConfig& repeat) {
    HostProfileStepResult res;
    res.open = open();
    res.view = view_;
    if (!open()) {
        prev_pad_ = frame.pad_buttons;
        last_system_keyboard_available_ = frame.system_keyboard_available;
        return res;
    }

    last_system_keyboard_available_ = frame.system_keyboard_available;
    ensure_defaults(snapshot);
    apply_action_updates(snapshot.action_updates);
    device_tracker_.update(frame);

    const bool is_text_view =
        (view_ == HostProfileView::HostRoomNameInput || view_ == HostProfileView::HostRoomCodeInput ||
         view_ == HostProfileView::HostPasswordInput || view_ == HostProfileView::HostRuleTextInput ||
         view_ == HostProfileView::ProfileNameInput ||
         (view_ == HostProfileView::Characters));
    const ProcessedInput proc = input_processor_.process(frame, true, is_text_view, bindings, repeat);
    res.hide_input_from_game = proc.hide_input_from_game;

    const std::vector<MenuRow> rows = build_active_rows(snapshot, bindings);
    sync_selection(rows);
    const StringCatalog& tr = effective_strings();

    if (clear_needs_release_) {
        const bool held = bindings.is_action_held(UiAction::Extra, frame.keys, frame.pad_buttons, frame.mouse, false) ||
                          bindings.is_action_held(UiAction::Secondary, frame.keys, frame.pad_buttons, frame.mouse,
                                                  false);
        if (!held) clear_needs_release_ = false;
    }

    if (view_ == HostProfileView::ConfirmDiscard) {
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
                const HostProfileView orig = discard_return_view_;
                discard_return_view_ = HostProfileView::Closed;
                view_ = orig;
                secure_wipe(text_buffer_);
                if (orig == HostProfileView::HostPasswordInput) {
                    password_edit_field_.close();
                }
                input_dirty_ = false;
                pop_view();
            }
        }
    } else if (view_ == HostProfileView::Characters) {
        keyboard_.set_field_kind(KeyboardFieldKind::Text, frame.system_keyboard_available);
        const bool sk_active = char_search_kb_open_ && keyboard_.should_show_on_screen(device_tracker_.device());
        if (char_search_kb_open_ && keyboard_.should_request_system_keyboard(device_tracker_.device())) {
            res.request_system_keyboard = true;
        }

        if (sk_active) {
            const ScreenKeyboard::Result kr = keyboard_.tick(frame.pad_buttons, prev_pad_, frame.dt_sec);
            if (!kr.text.empty()) append_utf8_bounded(character_search_, kr.text, 64u);
            if (kr.erase) erase_last_utf8_codepoint(character_search_);
            if (kr.done) char_search_kb_open_ = false;
            if (proc.is_triggered(UiAction::Back)) char_search_kb_open_ = false;
        } else {
            if (proc.is_triggered(UiAction::Back)) {
                if (!character_search_.empty()) {
                    character_search_.clear();
                    selected_row_id_.clear();
                } else {
                    pop_view();
                }
            } else if (proc.is_triggered(UiAction::Secondary)) {
                char_search_kb_open_ = !char_search_kb_open_;
                if (char_search_kb_open_) keyboard_.reset();
            } else if (proc.is_triggered(UiAction::Up) || proc.is_triggered(UiAction::Down)) {
                move_selection(proc.is_triggered(UiAction::Down) ? 1 : -1, rows);
            } else if (proc.is_triggered(UiAction::Left) || proc.is_triggered(UiAction::Right)) {
                jump_character_group(proc.is_triggered(UiAction::Right) ? 1 : -1, rows);
            } else if (proc.is_triggered(UiAction::Extra)) {
                std::vector<std::string> visible;
                for (const MenuRow& r : rows) {
                    if (is_row_prefix(r.id, kPrefixChar)) {
                        visible.push_back(r.id.substr(std::string_view(kPrefixChar).size()));
                    }
                }
                if (!visible.empty()) {
                    const std::string& pick = visible[static_cast<std::size_t>(next_prng() % visible.size())];
                    selected_row_id_ = std::string(kPrefixChar) + pick;
                    dispatch_pick_character(pick, snapshot.services, host, res);
                    if (const CharacterEntry* ce = find_character(snapshot, pick)) {
                        notice_text_ = tr.format(str_id::kCharsNoticeRandom, {{"name", ce->name}});
                        res.notice = notice_text_;
                    }
                }
            } else if (proc.is_triggered(UiAction::Backspace)) {
                erase_last_utf8_codepoint(character_search_);
                selected_row_id_.clear();
            } else if (!proc.typed_utf8.empty()) {
                append_utf8_bounded(character_search_, proc.typed_utf8, 64u);
                selected_row_id_.clear();
            } else if (proc.is_triggered(UiAction::Confirm)) {
                if (is_row_prefix(selected_row_id_, kPrefixChar)) {
                    const std::string cid = selected_row_id_.substr(std::string_view(kPrefixChar).size());
                    dispatch_pick_character(cid, snapshot.services, host, res);
                    pop_view();
                }
            }
        }
        update_character_preview(snapshot, frame.dt_sec);
    } else if (view_ == HostProfileView::HostRoomNameInput || view_ == HostProfileView::HostRoomCodeInput ||
               view_ == HostProfileView::HostPasswordInput || view_ == HostProfileView::HostRuleTextInput ||
               view_ == HostProfileView::ProfileNameInput) {
        const bool sk_active = keyboard_.should_show_on_screen(device_tracker_.device());
        if (keyboard_.should_request_system_keyboard(device_tracker_.device())) {
            res.request_system_keyboard = true;
        }
        bool sk_done = false;
        if (sk_active) {
            const ScreenKeyboard::Result kr = keyboard_.tick(frame.pad_buttons, prev_pad_, frame.dt_sec);
            if (!kr.text.empty()) {
                if (view_ == HostProfileView::HostPasswordInput) {
                    append_password_bounded(password_edit_field_, kr.text, kMaxPasswordBytes);
                } else if (view_ == HostProfileView::HostRoomCodeInput) {
                    append_utf8_bounded(text_buffer_, kr.text, kMaxRoomCodeLen);
                } else if (view_ == HostProfileView::HostRoomNameInput) {
                    append_utf8_bounded(text_buffer_, kr.text, kMaxRoomNameBytes);
                } else if (view_ == HostProfileView::ProfileNameInput) {
                    append_utf8_bounded(text_buffer_, kr.text, kMaxPlayerNameBytes);
                } else {
                    append_utf8_bounded(text_buffer_, kr.text, kMaxRuleTextBytes);
                }
                input_dirty_ = true;
            }
            if (kr.erase) {
                if (view_ == HostProfileView::HostPasswordInput) password_edit_field_.backspace();
                else erase_last_utf8_codepoint(text_buffer_);
                input_dirty_ = true;
            }
            sk_done = kr.done;
        }

        if (proc.is_triggered(UiAction::Back)) {
            request_back_from_input();
        } else if (view_ == HostProfileView::HostRoomCodeInput && proc.is_triggered(UiAction::PrevTab)) {
            text_buffer_ = generate_random_room_code(visibility_ == HostVisibility::PublicOnline,
                                                     config_.room_code_words, next_prng());
            input_dirty_ = true;
            notice_text_ = tr.format(str_id::kHostNoticeCodeRandom, {{"code", text_buffer_}});
            res.notice = notice_text_;
        } else {
            if (!sk_active && (proc.is_triggered(UiAction::Up) || proc.is_triggered(UiAction::Down))) {
                move_selection(proc.is_triggered(UiAction::Down) ? 1 : -1, rows);
            }
            if (proc.is_triggered(UiAction::Backspace)) {
                if (view_ == HostProfileView::HostPasswordInput) password_edit_field_.backspace();
                else erase_last_utf8_codepoint(text_buffer_);
                input_dirty_ = true;
            }
            if (proc.paste_triggered && !proc.pasted_utf8.empty()) {
                if (view_ == HostProfileView::HostPasswordInput) {
                    std::string clean_pw = sanitize_paste_text(proc.pasted_utf8, kMaxPasswordBytes);
                    append_password_bounded(password_edit_field_, clean_pw, kMaxPasswordBytes);
                    secure_wipe(clean_pw);
                } else {
                    const std::size_t cap = view_ == HostProfileView::HostRoomCodeInput
                                                ? kMaxRoomCodeLen
                                                : (view_ == HostProfileView::HostRoomNameInput
                                                       ? kMaxRoomNameBytes
                                                       : (view_ == HostProfileView::ProfileNameInput
                                                              ? kMaxPlayerNameBytes
                                                              : kMaxRuleTextBytes));
                    append_utf8_bounded(text_buffer_, sanitize_paste_text(proc.pasted_utf8, cap), cap);
                }
                input_dirty_ = true;
            }
            if (!proc.typed_utf8.empty()) {
                if (view_ == HostProfileView::HostPasswordInput) {
                    append_password_bounded(password_edit_field_, proc.typed_utf8, kMaxPasswordBytes);
                } else {
                    const std::size_t cap = view_ == HostProfileView::HostRoomCodeInput
                                                ? kMaxRoomCodeLen
                                                : (view_ == HostProfileView::HostRoomNameInput
                                                       ? kMaxRoomNameBytes
                                                       : (view_ == HostProfileView::ProfileNameInput
                                                              ? kMaxPlayerNameBytes
                                                              : kMaxRuleTextBytes));
                    append_utf8_bounded(text_buffer_, proc.typed_utf8, cap);
                }
                input_dirty_ = true;
            }

            const bool click_submit = !sk_active && proc.is_triggered(UiAction::Confirm);
            if (sk_done || click_submit) {
                if (view_ == HostProfileView::HostRoomCodeInput && !sk_active &&
                    selected_row_id_ == kRowInputRandom) {
                    text_buffer_ = generate_random_room_code(visibility_ == HostVisibility::PublicOnline,
                                                             config_.room_code_words, next_prng());
                    input_dirty_ = true;
                    notice_text_ = tr.format(str_id::kHostNoticeCodeRandom, {{"code", text_buffer_}});
                    res.notice = notice_text_;
                } else if (view_ == HostProfileView::HostRoomCodeInput) {
                    const RoomCodeValidation v = validate_host_room_code(text_buffer_, config_.blocked_names);
                    if (!v.ok) {
                        notice_text_ = room_code_error_text(v.error);
                        res.notice = notice_text_;
                    } else {
                        room_code_ = v.normalized;
                        save_to_host(snapshot.services);
                        res.settings_changed = true;
                        input_dirty_ = false;
                        pop_view();
                        if (room_code_.empty()) {
                            notice_text_ = tr.get(str_id::kHostNoticeCodeCleared);
                            res.notice = notice_text_;
                        }
                    }
                } else if (view_ == HostProfileView::HostRoomNameInput) {
                    room_name_ = sanitize_single_line(text_buffer_, kMaxRoomNameBytes);
                    save_to_host(snapshot.services);
                    res.settings_changed = true;
                    input_dirty_ = false;
                    pop_view();
                } else if (view_ == HostProfileView::HostPasswordInput) {
                    const bool clearing = password_edit_field_.empty();
                    host_password_.close();
                    if (!clearing) {
                        copy_secret_field(password_edit_field_, host_password_);
                    }
                    password_edit_field_.close();
                    input_dirty_ = false;
                    pop_view();
                    if (clearing) {
                        notice_text_ = tr.get(str_id::kHostPwCleared);
                        res.notice = notice_text_;
                    }
                } else if (view_ == HostProfileView::HostRuleTextInput) {
                    if (const HostingRule* hr = find_rule(editing_rule_key_)) {
                        const HostingValue val =
                            HostingValue::make_string(sanitize_single_line(text_buffer_, kMaxRuleTextBytes));
                        std::string err;
                        if (!validate_rule_value(*hr, val, err)) {
                            notice_text_ = tr.format(str_id::kHostRuleInvalid, {{"reason", err}});
                            res.notice = notice_text_;
                        } else {
                            rule_values_[hr->key] = val;
                            save_to_host(snapshot.services);
                            res.settings_changed = true;
                            input_dirty_ = false;
                            pop_view();
                        }
                    } else {
                        input_dirty_ = false;
                        pop_view();
                    }
                } else if (view_ == HostProfileView::ProfileNameInput) {
                    dispatch_profile_save(host, snapshot.services, res);
                }
            }
        }
    } else if (view_ == HostProfileView::HostQuick || view_ == HostProfileView::HostAdvanced) {
        if (proc.is_triggered(UiAction::Back)) {
            pop_view();
        } else if (proc.is_triggered(UiAction::Up) || proc.is_triggered(UiAction::Down)) {
            move_selection(proc.is_triggered(UiAction::Down) ? 1 : -1, rows);
        } else if (proc.is_triggered(UiAction::Left) || proc.is_triggered(UiAction::Right)) {
            const int dir = proc.is_triggered(UiAction::Right) ? 1 : -1;
            if (selected_row_id_ == kRowHostVis) {
                visibility_ = static_cast<HostVisibility>((static_cast<int>(visibility_) + dir + 3) % 3);
                save_to_host(snapshot.services);
                res.settings_changed = true;
            } else if (selected_row_id_ == kRowHostMode && !config_.hosting_options.modes.empty()) {
                int idx = 0;
                const auto& modes = config_.hosting_options.modes;
                for (std::size_t i = 0u; i < modes.size(); ++i) {
                    if (modes[i].id == mode_id_) {
                        idx = static_cast<int>(i);
                        break;
                    }
                }
                const int n = static_cast<int>(modes.size());
                apply_mode_selection(modes[static_cast<std::size_t>((idx + dir + n) % n)].id);
                save_to_host(snapshot.services);
                res.settings_changed = true;
            }
        } else if (proc.is_triggered(UiAction::Extra)) {
            if (selected_row_id_ == kRowHostPw) {
                host_password_.close();
                notice_text_ = tr.get(str_id::kHostPwCleared);
                res.notice = notice_text_;
            } else if (selected_row_id_ == kRowHostCode) {
                room_code_.clear();
                save_to_host(snapshot.services);
                res.settings_changed = true;
                notice_text_ = tr.get(str_id::kHostNoticeCodeCleared);
                res.notice = notice_text_;
            }
        } else if (proc.is_triggered(UiAction::Pick) || proc.is_triggered(UiAction::Confirm)) {
            if (selected_row_id_ == kRowHostMode) push_view(HostProfileView::HostModes);
            else if (selected_row_id_ == kRowHostWorld) push_view(HostProfileView::HostWorlds);
            else if (selected_row_id_ == kRowHostRules) push_view(HostProfileView::HostRules);
            else if (selected_row_id_ == kRowHostSlot) push_view(HostProfileView::HostSaveSlots);
            else if (selected_row_id_ == kRowHostName) push_view(HostProfileView::HostRoomNameInput);
            else if (selected_row_id_ == kRowHostCode) push_view(HostProfileView::HostRoomCodeInput);
            else if (selected_row_id_ == kRowHostPw) push_view(HostProfileView::HostPasswordInput);
            else if (selected_row_id_ == kRowHostAdv) push_view(HostProfileView::HostAdvanced);
            else if (selected_row_id_ == kRowHostVis) {
                visibility_ = static_cast<HostVisibility>((static_cast<int>(visibility_) + 1) % 3);
                save_to_host(snapshot.services);
                res.settings_changed = true;
            } else if (selected_row_id_ == kRowHostStart) {
                dispatch_host_start(snapshot, host, res);
            }
        }
    } else if (view_ == HostProfileView::HostModes) {
        if (proc.is_triggered(UiAction::Back)) pop_view();
        else if (proc.is_triggered(UiAction::Up) || proc.is_triggered(UiAction::Down)) {
            move_selection(proc.is_triggered(UiAction::Down) ? 1 : -1, rows);
        } else if (proc.is_triggered(UiAction::Pick) || proc.is_triggered(UiAction::Confirm)) {
            if (is_row_prefix(selected_row_id_, kPrefixMode)) {
                apply_mode_selection(selected_row_id_.substr(std::string_view(kPrefixMode).size()));
                save_to_host(snapshot.services);
                res.settings_changed = true;
                pop_view();
            }
        }
    } else if (view_ == HostProfileView::HostWorlds) {
        if (proc.is_triggered(UiAction::Back)) pop_view();
        else if (proc.is_triggered(UiAction::Up) || proc.is_triggered(UiAction::Down)) {
            move_selection(proc.is_triggered(UiAction::Down) ? 1 : -1, rows);
        } else if (proc.is_triggered(UiAction::Pick) || proc.is_triggered(UiAction::Confirm)) {
            if (is_row_prefix(selected_row_id_, kPrefixWorld)) {
                world_id_ = selected_row_id_.substr(std::string_view(kPrefixWorld).size());
                save_to_host(snapshot.services);
                res.settings_changed = true;
                pop_view();
            }
        }
    } else if (view_ == HostProfileView::HostRules) {
        if (proc.is_triggered(UiAction::Back)) pop_view();
        else if (proc.is_triggered(UiAction::Up) || proc.is_triggered(UiAction::Down)) {
            move_selection(proc.is_triggered(UiAction::Down) ? 1 : -1, rows);
        } else if (is_row_prefix(selected_row_id_, kPrefixRule)) {
            const std::string key = selected_row_id_.substr(std::string_view(kPrefixRule).size());
            if (const HostingRule* hr = find_rule(key)) {
                if (proc.is_triggered(UiAction::Left) || proc.is_triggered(UiAction::Right)) {
                    step_rule(*hr, proc.is_triggered(UiAction::Right) ? 1 : -1, snapshot.services, res);
                } else if (proc.is_triggered(UiAction::Extra)) {
                    rule_values_[hr->key] = hr->default_value;
                    save_to_host(snapshot.services);
                    res.settings_changed = true;
                    notice_text_ = tr.get(str_id::kHostRulesRestored);
                    res.notice = notice_text_;
                } else if (proc.is_triggered(UiAction::Pick) || proc.is_triggered(UiAction::Confirm)) {
                    if (hr->type == HostingRuleType::Text) {
                        editing_rule_key_ = hr->key;
                        auto it = rule_values_.find(hr->key);
                        text_buffer_ = (it != rule_values_.end()) ? it->second.string_val : hr->default_value.string_val;
                        push_view(HostProfileView::HostRuleTextInput);
                    } else {
                        step_rule(*hr, 1, snapshot.services, res);
                    }
                }
            }
        }
    } else if (view_ == HostProfileView::HostSaveSlots) {
        if (proc.is_triggered(UiAction::Back)) {
            pop_view();
        } else if (proc.is_triggered(UiAction::Up) || proc.is_triggered(UiAction::Down)) {
            clear_slot_arm();
            move_selection(proc.is_triggered(UiAction::Down) ? 1 : -1, rows);
        } else if (proc.is_triggered(UiAction::Extra) || proc.is_triggered(UiAction::Secondary)) {
            if (is_row_prefix(selected_row_id_, kPrefixSlot)) {
                const std::string sid = selected_row_id_.substr(std::string_view(kPrefixSlot).size());
                const SaveSlotEntry* slot = nullptr;
                for (const SaveSlotEntry& s : snapshot.catalog.save_slots) {
                    if (s.id == sid) {
                        slot = &s;
                        break;
                    }
                }
                if (slot != nullptr && !slot->empty) {
                    if (armed_clear_slot_id_ == sid) {
                        if (!clear_needs_release_) {
                            OverlayAction act;
                            act.request_id = next_request_id_++;
                            act.kind = OverlayActionKind::ClearSaveSlot;
                            act.action_id = kActClearSlot;
                            act.target_id = sid;
                            act.confirmed = true;
                            res.action_dispatched = true;
                            res.action_status = host.dispatch(act);
                            clear_slot_arm();
                            notice_text_ = tr.get(str_id::kHostSlotsCleared);
                            res.notice = notice_text_;
                        }
                    } else {
                        armed_clear_slot_id_ = sid;
                        clear_needs_release_ = true;
                        const std::string sname = slot->label.empty() ? slot->id : slot->label;
                        notice_text_ = format_hint_template(
                            tr.format(str_id::kHostSlotsConfirmClear, {{"slot", sname}}), device_tracker_.device(),
                            device_tracker_.gamepad_style(), bindings);
                        res.notice = notice_text_;
                    }
                }
            }
        } else if (proc.is_triggered(UiAction::Pick) || proc.is_triggered(UiAction::Confirm)) {
            if (is_row_prefix(selected_row_id_, kPrefixSlot)) {
                save_slot_id_ = selected_row_id_.substr(std::string_view(kPrefixSlot).size());
                save_to_host(snapshot.services);
                res.settings_changed = true;
                pop_view();
            }
        }
    } else if (view_ == HostProfileView::Profile) {
        if (proc.is_triggered(UiAction::Back)) pop_view();
        else if (proc.is_triggered(UiAction::Up) || proc.is_triggered(UiAction::Down)) {
            move_selection(proc.is_triggered(UiAction::Down) ? 1 : -1, rows);
        } else if (proc.is_triggered(UiAction::Pick) || proc.is_triggered(UiAction::Confirm)) {
            if (selected_row_id_ == kRowProfName) {
                push_view(HostProfileView::ProfileNameInput);
            } else if (selected_row_id_ == kRowProfChar) {
                push_view(HostProfileView::Characters);
            } else if (selected_row_id_ == kRowProfServer) {
                OverlayAction act;
                act.request_id = next_request_id_++;
                act.kind = OverlayActionKind::CustomGameAction;
                act.action_id = kActOpenServers;
                res.action_dispatched = true;
                res.open_servers_requested = true;
                res.action_status = host.dispatch(act);
            }
        }
    }

    if (open()) {
        sync_selection(build_active_rows(snapshot, bindings));
        emit_announcements(snapshot, bindings);
    }
    res.open = open();
    res.view = view_;
    if (res.notice.empty()) res.notice = notice_text_;
    prev_pad_ = frame.pad_buttons;
    return res;
}

void HostProfilePanelsController::emit_announcements(const OverlayHostSnapshot& snapshot,
                                                     const InputBindings& bindings) {
    if (announcer_ == nullptr || !open()) return;
    if (!notice_text_.empty() && notice_text_ != last_announced_notice_) {
        last_announced_notice_ = notice_text_;
        announcer_->push(AnnouncementKind::Notice, AnnouncementPriority::Assertive, notice_text_);
    }
    const std::vector<MenuRow> rows = build_active_rows(snapshot, bindings);
    if (rows.empty()) return;
    int idx = 0;
    for (std::size_t i = 0u; i < rows.size(); ++i) {
        if (rows[i].id == selected_row_id_) {
            idx = static_cast<int>(i);
            break;
        }
    }
    const std::string focus =
        describe_menu_row_plain_text(rows[static_cast<std::size_t>(idx)], idx, static_cast<int>(rows.size()), strings_);
    if (focus != last_announced_focus_) {
        last_announced_focus_ = focus;
        announcer_->push(AnnouncementKind::FocusChanged, AnnouncementPriority::Polite, focus);
    }
}

OverlayFrameState HostProfilePanelsController::build_frame(const OverlayHostSnapshot& snapshot, int screen_w,
                                                           int screen_h, int ui_scale_percent, float time_sec,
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
    QuickMenuOverlayState& qm = frame.quick_menu;
    qm.open = true;
    qm.steady = true;
    qm.steady_width = config_.steady_width;
    qm.show_row_numbers = false;
    qm.rows = build_active_rows(snapshot, bindings);

    int sel_idx = 0;
    for (std::size_t i = 0u; i < qm.rows.size(); ++i) {
        if (qm.rows[i].id == selected_row_id_) {
            sel_idx = static_cast<int>(i);
            break;
        }
    }
    qm.selected_index = sel_idx;

    const bool kb_on = keyboard_.should_show_on_screen(device_tracker_.device());
    switch (view_) {
    case HostProfileView::HostQuick:
        qm.title = tr.get(str_id::kHostQuickTitle);
        qm.subtitle = notice_text_.empty() ? tr.get(str_id::kHostQuickSubtitle) : notice_text_;
        qm.footer_hint = format_hint(str_id::kHostFooterMain, bindings);
        break;
    case HostProfileView::HostAdvanced:
        qm.title = tr.get(str_id::kHostAdvTitle);
        qm.subtitle = notice_text_.empty() ? tr.get(str_id::kHostAdvSubtitle) : notice_text_;
        qm.footer_hint = format_hint(str_id::kHostFooterMain, bindings);
        break;
    case HostProfileView::HostModes:
        qm.title = tr.get(str_id::kHostModesTitle);
        qm.subtitle = tr.get(str_id::kHostModesSubtitle);
        qm.footer_hint = format_hint(str_id::kHostFooterSub, bindings);
        break;
    case HostProfileView::HostWorlds:
        qm.title = tr.get(str_id::kHostWorldsTitle);
        qm.subtitle = tr.get(str_id::kHostWorldsSubtitle);
        qm.footer_hint = format_hint(str_id::kHostFooterSub, bindings);
        break;
    case HostProfileView::HostRules:
        qm.title = tr.get(str_id::kHostRulesTitle);
        qm.subtitle = notice_text_.empty()
                          ? format_hint_template(
                                tr.format(str_id::kHostRulesSubtitle,
                                          {{"mode", mode_display_name(snapshot, mode_id_)}}),
                                device_tracker_.device(), device_tracker_.gamepad_style(), bindings)
                          : notice_text_;
        qm.footer_hint = format_hint(str_id::kHostFooterRules, bindings);
        break;
    case HostProfileView::HostSaveSlots:
        qm.title = tr.get(str_id::kHostSlotsTitle);
        qm.subtitle = notice_text_.empty() ? format_hint(str_id::kHostSlotsSubtitle, bindings) : notice_text_;
        qm.footer_hint = format_hint(str_id::kHostFooterSlots, bindings);
        break;
    case HostProfileView::HostRoomNameInput:
        qm.title = tr.get(str_id::kHostNameInputTitle);
        qm.subtitle = notice_text_.empty() ? tr.get(str_id::kHostNameInputSubtitle) : notice_text_;
        qm.footer_hint = format_hint(kb_on ? str_id::kHostFooterInputKb : str_id::kHostFooterInput, bindings);
        break;
    case HostProfileView::HostRoomCodeInput:
        qm.title = tr.get(str_id::kHostCodeTitle);
        qm.subtitle = notice_text_.empty() ? tr.get(str_id::kHostCodeSubtitle) : notice_text_;
        qm.footer_hint = format_hint(kb_on ? str_id::kHostFooterInputKb : str_id::kHostFooterInput, bindings);
        break;
    case HostProfileView::HostPasswordInput:
        qm.title = tr.get(str_id::kHostPwTitle);
        qm.subtitle = notice_text_.empty() ? tr.get(str_id::kHostPwSubtitle) : notice_text_;
        qm.footer_hint = format_hint(kb_on ? str_id::kHostFooterInputKb : str_id::kHostFooterInput, bindings);
        break;
    case HostProfileView::HostRuleTextInput: {
        const HostingRule* hr = find_rule(editing_rule_key_);
        qm.title = tr.get(str_id::kHostRuleTextTitle);
        qm.subtitle = notice_text_.empty()
                          ? tr.format(str_id::kHostRuleTextSubtitle,
                                      {{"rule", hr ? resolve_game_text(hr->label_key, hr->key) : editing_rule_key_}})
                          : notice_text_;
        qm.footer_hint = format_hint(kb_on ? str_id::kHostFooterInputKb : str_id::kHostFooterInput, bindings);
        break;
    }
    case HostProfileView::Profile:
        qm.title = tr.get(str_id::kProfileTitle);
        qm.subtitle = notice_text_.empty() ? tr.get(str_id::kProfileSubtitle) : notice_text_;
        qm.footer_hint = format_hint(str_id::kHostFooterSub, bindings);
        break;
    case HostProfileView::ProfileNameInput:
        qm.title = tr.get(str_id::kProfileNameTitle);
        qm.subtitle = notice_text_.empty() ? tr.get(str_id::kProfileNameSubtitle) : notice_text_;
        qm.footer_hint = format_hint(kb_on ? str_id::kHostFooterInputKb : str_id::kHostFooterInput, bindings);
        break;
    case HostProfileView::Characters:
        qm.dock_left = config_.dock_characters_left;
        qm.title = tr.get(str_id::kCharsTitle);
        qm.subtitle = !notice_text_.empty()
                          ? notice_text_
                          : (character_search_.empty()
                                 ? tr.get(str_id::kCharsSubtitle)
                                 : tr.format(str_id::kCharsSubtitleSearch, {{"query", character_search_}}));
        if (character_search_.empty() && char_search_kb_open_) {
            qm.subtitle = tr.get(str_id::kCharsSearchPlaceholder);
        }
        qm.footer_hint = format_hint(str_id::kCharsFooter, bindings);
        break;
    case HostProfileView::ConfirmDiscard:
        qm.title = tr.get(str_id::kLobbyDiscardTitle);
        qm.subtitle = tr.get(str_id::kLobbyDiscardSubtitle);
        qm.footer_hint = format_hint(str_id::kLobbyFooterDiscard, bindings);
        break;
    case HostProfileView::Closed:
    default:
        break;
    }
    return frame;
}

} // namespace psynet_ui
