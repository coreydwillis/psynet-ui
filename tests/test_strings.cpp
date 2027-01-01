#include "check.h"

#include "psynet_ui/draw_list.h"
#include "psynet_ui/font.h"
#include "psynet_ui/host_interface.h"
#include "psynet_ui/layout.h"
#include "psynet_ui/screen_keyboard.h"
#include "psynet_ui/strings.h"
#include "psynet_ui/theme.h"

#include <cstdint>
#include <fstream>
#include <limits>
#include <sstream>
#include <string>
#include <vector>

using namespace psynet_ui;

namespace {

bool ends_with(const std::string& s, const std::string& suffix) {
    return s.size() >= suffix.size() && s.compare(s.size() - suffix.size(), suffix.size(), suffix) == 0;
}

bool starts_with(const std::string& s, const std::string& prefix) {
    return s.size() >= prefix.size() && s.compare(0u, prefix.size(), prefix) == 0;
}

void verify_draw_list_strict(const DrawList& list, const TextMeasurer& measurer) {
    constexpr float kEps = 0.5f;
    std::vector<Rect> clip_stack;
    for (const DrawCommand& cmd : list.commands) {
        if (cmd.kind == DrawCommandKind::PushClip) {
            clip_stack.push_back(cmd.rect);
            continue;
        }
        if (cmd.kind == DrawCommandKind::PopClip) {
            CHECK(!clip_stack.empty());
            if (!clip_stack.empty()) clip_stack.pop_back();
            continue;
        }
        if (cmd.kind == DrawCommandKind::FillRect || cmd.kind == DrawCommandKind::OutlineRect ||
            cmd.kind == DrawCommandKind::TextRun) {
            CHECK(cmd.rect.x >= -kEps);
            CHECK(cmd.rect.y >= -kEps);
            CHECK(cmd.rect.right() <= list.layout_w + kEps);
            CHECK(cmd.rect.bottom() <= list.layout_h + kEps);
            if (!clip_stack.empty()) {
                const Rect& clip = clip_stack.back();
                CHECK(cmd.rect.x >= clip.x - kEps);
                CHECK(cmd.rect.y >= clip.y - kEps);
                CHECK(cmd.rect.right() <= clip.right() + kEps);
                CHECK(cmd.rect.bottom() <= clip.bottom() + kEps);
            }
        }
        if (cmd.kind == DrawCommandKind::TextRun) {
            const float measured = measurer.measure(cmd.text, cmd.font_size, cmd.bold).width;
            CHECK(measured <= cmd.rect.w + 0.15f);
        }
    }
    CHECK(clip_stack.empty());
}

void check_no_chop_without_ellipsis(const DrawList& list, const char* role,
                                    const std::vector<std::string>& originals) {
    for (const DrawCommand& cmd : list.commands) {
        if (cmd.role != role || cmd.kind != DrawCommandKind::TextRun) continue;
        bool exact = false;
        for (const std::string& orig : originals) {
            if (cmd.text == orig) {
                exact = true;
                break;
            }
        }
        if (!exact) {
            CHECK(ends_with(cmd.text, "..."));
        }
    }
}

OverlayHostSnapshot make_sample_snapshot(bool is_host) {
    OverlayHostSnapshot snap;
    snap.session.connection = ConnectionState::Connected;
    snap.session.is_host = is_host;
    snap.session.room_code = "SKY-482";
    snap.session.relay_ping_ms = 38;
    snap.session.max_players = 8;
    snap.session.players = {
        PlayerEntry{"p1", "Zo\xC3\xAB", "Navigator", "Deck A", 1, 240, 22, true, is_host, true, true},
        PlayerEntry{"p2", "J\xC3\xBCrgen", "Engineer", "Bay 2", 1, 1, 41, false, !is_host, false, false},
    };
    snap.catalog.modes = {
        ModeEntry{"m1", "Beacon Run", "Race through three checkpoints.", 2, 8, ModeHudAccent::Cyan},
    };
    snap.catalog.worlds = {
        WorldEntry{"w1", "Cloud Deck", "Core", true},
        WorldEntry{"w2", "Outer Ring", "Core", false},
    };
    snap.catalog.characters = {
        CharacterEntry{"c1", "Navigator", "Crew", true},
        CharacterEntry{"c2", "Engineer", "Crew", false},
    };
    snap.catalog.save_slots = {
        SaveSlotEntry{"s1", "Slot 1", "Cycle 3", false},
        SaveSlotEntry{"s2", "Slot 2", "Empty", true},
    };
    snap.catalog.rules = {
        RuleEntry{"r1", "Friendly Fire", "On", "Risky setting.", MenuRowTone::Positive, true, true},
        RuleEntry{"r2", "Radar", "Off", "Compass toggle.", MenuRowTone::Negative, false, false},
    };
    snap.hud.fps = 60;
    snap.hud.safe_zones = SafeZones::standard_hud_example();
    snap.hud.mode_panel.visible = true;
    snap.hud.mode_panel.accent = ModeHudAccent::Cyan;
    snap.hud.mode_panel.title = "Beacon Run";
    snap.hud.mode_panel.subtitle = "Cloud Deck";
    snap.hud.mode_panel.role_banner = "Runner";
    snap.hud.mode_panel.progress_fraction = 0.5f;
    snap.hud.mode_panel.progress_label = "1:30 left";
    snap.hud.mode_panel.show_radar = true;
    snap.hud.mode_panel.radar_blips = {
        RadarBlip{0.2f, 0.5f, 18.0f, RadarBlipKind::Objective, false, false, false, "BCN"},
    };
    snap.hud.mode_panel.hotkey_strip = "[F2] Menu | [F3] Chat";
    snap.hud.toasts = {
        HudToast{"Host verified", MessageKind::Success, 1.0f, 10.0f, ""},
        HudToast{"Watch west ramp", MessageKind::Chat, 1.0f, 10.0f, "\xC5\x81ukasz"},
    };
    snap.hud.chat.open = true;
    snap.hud.chat.is_command_mode = false;
    snap.hud.chat.hint_line = "Tab complete | Enter send";
    MenuTab tab;
    tab.id = "play";
    tab.label = "Play";
    MenuRow r;
    r.id = "leave";
    r.label = "Leave Session";
    r.needs_confirm = true;
    r.confirming = true;
    r.action_id = "session.leave";
    tab.rows = {r};
    snap.tabs = {tab};
    return snap;
}

void test_embedded_english_and_schema_loading() {
    const std::string root = PSYNET_UI_SOURCE_DIR;
    StringCatalog from_file;
    const StringLoadResult en_res = from_file.load_locale_file(root + "/strings/en.strings.json", false);
    CHECK(en_res.ok && en_res.locale == "en" && en_res.loaded_count > 50u);

    const StringCatalog& embedded = default_english_catalog();
    CHECK(embedded.get(str_id::kMenuTitleDefault) == "Quick menu");
    CHECK(embedded.get(str_id::kStatusOnline) == "Online");
    CHECK(embedded.get(str_id::kMessageTagChat) == "[Chat]");
    CHECK(from_file.get(str_id::kMenuTitleDefault) == embedded.get(str_id::kMenuTitleDefault));
    CHECK(from_file.get(str_id::kServerErrorRateLimit) == embedded.get(str_id::kServerErrorRateLimit));

    // Rich Psylaunch entry object ({text, keywords, comment})
    StringCatalog cat;
    const StringLoadResult rich = cat.load_locale_json(R"({
        "schemaVersion": 1,
        "locale": "de",
        "strings": {
            "menu.title.default": {
                "text": "Schnellmenue",
                "keywords": ["menu", "quick"],
                "comment": "Main F2 overlay title"
            }
        }
    })");
    CHECK(rich.ok && rich.locale == "de" && rich.loaded_count == 1u);
    cat.set_locale("de");
    CHECK(cat.get(str_id::kMenuTitleDefault) == "Schnellmenue");
    const StringEntry* entry = cat.find_entry(str_id::kMenuTitleDefault);
    CHECK(entry != nullptr && entry->keywords.size() == 2u && !entry->comment.empty());

    // Non-canonical valid BCP 47 tags canonicalize on load so set_locale() finds them.
    const StringLoadResult non_canon = cat.load_locale_json(R"({
        "schemaVersion": 1,
        "locale": "de-at",
        "strings": { "status.online": "Servus" }
    })");
    CHECK(non_canon.ok && non_canon.locale == "de-AT");
    cat.set_locale("de-at");
    CHECK(cat.get(str_id::kStatusOnline) == "Servus");
    const StringLoadResult ploc_case = cat.load_locale_json(R"({
        "schemaVersion": 1,
        "locale": "qps-PLOC",
        "strings": { "status.online": "[Öñłîñé]" }
    })");
    CHECK(ploc_case.ok && ploc_case.locale == "qps-ploc");
    cat.set_locale("qps-PLOC");
    CHECK(cat.get(str_id::kStatusOnline) == "[Öñłîñé]");

    // Invalid catalogs are rejected without corrupting state.
    CHECK(!cat.load_locale_json("{bad").ok);
    CHECK(!cat.load_locale_json(R"({"schemaVersion": 2, "locale": "de", "strings": {}})").ok);
    CHECK(!cat.load_locale_json(R"({"schemaVersion": 1, "locale": "BAD", "strings": {}})").ok);
    CHECK(!cat.load_locale_json(R"({"schemaVersion": 1, "locale": "de", "strings": {"BadKey": "x"}})").ok);
    CHECK(!cat.load_locale_json(R"({"schemaVersion": 1, "locale": "de", "strings": {"a.b": ""}})").ok);
    CHECK(!cat.load_locale_json(R"({"schemaVersion": 1, "locale": "de", "strings": {"a.b": "x"}, "extra": 1})").ok);
    CHECK(!cat.load_locale_json(R"({"schemaVersion": 1, "locale": "de", "strings": {"a.b": {"text": "x", "bad": 1}}})").ok);
    cat.set_locale("de");
    CHECK(cat.get(str_id::kMenuTitleDefault) == "Schnellmenue");
}

void test_fallback_overrides_and_placeholders() {
    StringCatalog cat;
    CHECK(cat.set_string("de", "menu.title.default", "Schnellmenue"));
    CHECK(cat.set_string("de-at", "status.online", "Verbunden"));
    CHECK(cat.set_string("de", "custom.joined", "Beigetreten: {player}"));
    CHECK(cat.set_string("en", "custom.joined", "{player} joined {other}"));
    CHECK(!cat.set_string("de", "InvalidKey", "x"));
    CHECK(!cat.set_string("de", "a.b", ""));
    CHECK(!cat.set_string("BAD", "status.online", "Corrupted"));
    CHECK(!cat.set_string("", "status.online", "Corrupted"));
    CHECK(cat.get(str_id::kStatusOnline) == "Online");

    const auto chain = locale_fallback_chain("de_AT.UTF-8");
    CHECK(chain.size() == 3u && chain[0] == "de-AT" && chain[1] == "de" && chain[2] == "en");

    cat.set_locale("de-AT");
    CHECK(cat.get(str_id::kStatusOnline) == "Verbunden");           // exact de-AT
    CHECK(cat.get(str_id::kMenuTitleDefault) == "Schnellmenue");    // fallback de
    CHECK(cat.get(str_id::kMenuPanelRules) == "Rules");             // fallback en

    // Reordering and non-recursive substitution
    CHECK(cat.format("custom.joined", {{"player", "{other}"}, {"other", "EVIL"}}) == "Beigetreten: {other}");
    cat.set_locale("en");
    CHECK(cat.format("custom.joined", {{"player", "{other}"}, {"other", "Room"}}) == "{other} joined Room");

    // Unknown hint placeholder tokens remain untouched
    CHECK(format_named_template(cat.get(str_id::kKeyboardHint), {{"unused", "x"}}) == cat.get(str_id::kKeyboardHint));
}

void test_plurals_and_locales() {
    CHECK(normalize_bcp47_locale("") == "en");
    CHECK(normalize_bcp47_locale("C") == "en");
    CHECK(normalize_bcp47_locale("POSIX") == "en");
    CHECK(normalize_bcp47_locale("de_AT.UTF-8") == "de-AT");
    CHECK(normalize_bcp47_locale("zh_hans_cn.utf8") == "zh-Hans-CN");
    CHECK(normalize_bcp47_locale("qps_PLOC") == "qps-ploc");
    CHECK(detect_system_locale("fr_FR.UTF-8") == "fr-FR");
    CHECK(detect_system_locale("C") == "en");

    CHECK(plural_category_for_locale("en", 0) == PluralCategory::Other);
    CHECK(plural_category_for_locale("en", 1) == PluralCategory::One);
    CHECK(plural_category_for_locale("en", 2) == PluralCategory::Other);
    CHECK(plural_category_for_locale("en", std::numeric_limits<std::int64_t>::min()) == PluralCategory::Other);
    CHECK(plural_category_for_locale("fr", 0) == PluralCategory::One);
    CHECK(plural_category_for_locale("fr", 2) == PluralCategory::Other);
    CHECK(plural_category_for_locale("pl", 1) == PluralCategory::One);
    CHECK(plural_category_for_locale("pl", 3) == PluralCategory::Few);
    CHECK(plural_category_for_locale("pl", 12) == PluralCategory::Many);
    CHECK(plural_category_for_locale("pl", 22) == PluralCategory::Few);
    CHECK(plural_category_for_locale("ru", 21) == PluralCategory::One);
    CHECK(plural_category_for_locale("ru", 11) == PluralCategory::Many);
    CHECK(plural_category_for_locale("ru", 24) == PluralCategory::Few);
    CHECK(plural_category_for_locale("ja", 1) == PluralCategory::Other);

    StringCatalog cat;
    CHECK(cat.set_string("en", "roster.title.zero", "No players"));
    CHECK(cat.format_plural(str_id::kRosterTitle, 0) == "No players");
    CHECK(cat.format_plural(str_id::kRosterTitle, 1) == "Roster (1 player)");
    CHECK(cat.format_plural(str_id::kRosterTitle, 4) == "Roster (4 players)");
    CHECK(cat.format_plural(str_id::kRosterScore, 1) == "1 pt");
    CHECK(cat.format_plural(str_id::kRosterScore, 25) == "25 pts");
}

void test_case_transform_and_server_errors() {
    CHECK(apply_text_case("Quick menu", false) == "Quick menu");
    CHECK(apply_text_case("Quick menu", true) == "QUICK MENU");
    CHECK(apply_text_case("\xC3\xA4\xC3\xB6\xC3\xBC\xC3\x9F", true) == "\xC3\x84\xC3\x96\xC3\x9CSS"); // äöüß -> ÄÖÜSS
    CHECK(apply_text_case("\xC5\x82ukasz", true) == "\xC5\x81UKASZ");
    CHECK(apply_text_case("\xD0\xB4\xD0\xBC\xD0\xB8\xD1\x82\xD1\x80\xD0\xB8\xD0\xB9", true) ==
          "\xD0\x94\xD0\x9C\xD0\x98\xD0\xA2\xD0\xA0\xD0\x98\xD0\x99"); // дмитрий -> ДМИТРИЙ
    CHECK(apply_text_case("\xCE\xBB\xCF\x82", true) == "\xCE\x9B\xCE\xA3"); // λς -> ΛΣ

    const StringCatalog& en = default_english_catalog();
    CHECK(std::string(server_error_string_id("TAKEN")) == str_id::kServerErrorTaken);
    CHECK(std::string(server_error_string_id("PSYRELAY1|FULL|extra")) == str_id::kServerErrorFull);
    CHECK(std::string(server_error_string_id("PSYRELAY1|UNSUPPORTED_GAME|demo")) == str_id::kServerErrorUnsupportedGame);
    CHECK(std::string(server_error_string_id("PSYRELAY1|ROOM_CLOSED|ABC")) == str_id::kServerErrorRoomClosed);
    CHECK(std::string(server_error_string_id("UPDATE_REQUIRED|demo|3")) == str_id::kServerErrorUpdateRequired);
    CHECK(std::string(server_error_string_id("INVALID_NAME")) == str_id::kServerErrorInvalidName);
    CHECK(std::string(server_error_string_id("INVALID_ROOM")) == str_id::kServerErrorInvalidRoom);
    CHECK(std::string(server_error_string_id("BLOCKED_NAME")) == str_id::kServerErrorBlockedName);
    CHECK(std::string(server_error_string_id("RATE_LIMIT")) == str_id::kServerErrorRateLimit);
    CHECK(std::string(server_error_string_id("NOTFOUND|XYZ")) == str_id::kServerErrorNotFound);
    CHECK(std::string(server_error_string_id("ROOM_BUSY|XYZ")) == str_id::kServerErrorRoomBusy);
    CHECK(std::string(server_error_string_id("BAD_SIGNATURE")) == str_id::kServerErrorBadSignature);
    CHECK(std::string(server_error_string_id("WRONG_PASSWORD")) == str_id::kServerErrorWrongPassword);
    CHECK(std::string(server_error_string_id("FINGERPRINT_MISMATCH")) == str_id::kServerErrorFingerprintMismatch);
    CHECK(std::string(server_error_string_id("TIMEOUT")) == str_id::kServerErrorTimeout);
    CHECK(std::string(server_error_string_id("OFFLINE")) == str_id::kServerErrorOffline);
    CHECK(std::string(server_error_string_id("BANNED")) == str_id::kServerErrorBanned);
    CHECK(std::string(server_error_string_id("KICKED")) == str_id::kServerErrorKicked);

    // Unknown error code must not leak raw English server prose.
    const std::string unk = en.server_error_text("WEIRD_CODE|Server sent raw English prose");
    CHECK(unk.find("WEIRD_CODE") != std::string::npos);
    CHECK(unk.find("raw English") == std::string::npos);

    // OverlayHostBridge uses failure_code / error_code instead of raw English failure_reason / message.
    StringCatalog cat;
    CHECK(cat.set_string("de", str_id::kServerErrorRateLimit, "Zu viele Anfragen."));
    cat.set_locale("de");
    OverlayHostBridge bridge;
    bridge.set_strings(&cat);
    OverlayHostSnapshot snap;
    snap.session.connection = ConnectionState::Failed;
    snap.session.failure_code = "PSYRELAY1|RATE_LIMIT";
    snap.session.failure_reason = "Raw English server text";
    const OverlayFrameState frame = bridge.build_frame(snap, 1280, 720);
    CHECK(frame.status_line.find("Zu viele Anfragen.") != std::string::npos);
    CHECK(frame.status_line.find("Raw English") == std::string::npos);

    bridge.set_menu_open(true);
    MenuTab t;
    t.id = "t";
    t.label = "T";
    MenuRow r;
    r.id = "r";
    r.label = "R";
    t.rows = {r};
    snap.tabs = {t};
    snap.action_updates = {
        ActionStatus{1u, "join", ActionResultState::Failed, "Do not display raw English", "RATE_LIMIT"}};
    const OverlayFrameState err_frame = bridge.build_frame(snap, 1280, 720);
    CHECK(err_frame.quick_menu.subtitle.find("Zu viele Anfragen.") != std::string::npos);
    CHECK(err_frame.quick_menu.subtitle.find("Do not display") == std::string::npos);

    // Denied action without message or error_code uses action.denied.default, not internal action_id.
    snap.action_updates = {ActionStatus{2u, "secret.internal_id", ActionResultState::Denied, {}, {}}};
    const OverlayFrameState denied_frame = bridge.build_frame(snap, 1280, 720);
    CHECK(denied_frame.quick_menu.subtitle.find(cat.get(str_id::kActionDeniedDefault)) != std::string::npos);
    CHECK(denied_frame.quick_menu.subtitle.find("secret.internal_id") == std::string::npos);
}

void test_live_switch_and_uppercase_theme() {
    const std::string root = PSYNET_UI_SOURCE_DIR;
    StringCatalog cat;
    CHECK(cat.load_locale_file(root + "/strings/qps-ploc.strings.json").ok);

    const OverlayHostSnapshot snap = make_sample_snapshot(true);
    OverlayHostBridge bridge;
    bridge.set_strings(&cat);
    bridge.set_active_panel(OverlayPanelKind::Modes);
    bridge.set_roster_open(true);
    Theme theme = default_theme();
    ScreenKeyboard kb;

    // English first
    cat.set_locale("en");
    const OverlayFrameState en_frame = bridge.build_frame(snap, 1280, 720);
    CHECK(en_frame.quick_menu.title == "Modes");
    CHECK(en_frame.quick_menu.footer_hint == cat.get(str_id::kMenuFooterCatalog));
    CHECK(kb.lines(&cat)[5].find("Shift") != std::string::npos);

    // Hot-switch to qps-ploc without restart
    cat.set_locale("qps-ploc");
    const OverlayFrameState ploc_frame = bridge.build_frame(snap, 1280, 720);
    CHECK(ploc_frame.quick_menu.title != "Modes");
    CHECK(ploc_frame.quick_menu.title == cat.get(str_id::kMenuPanelModes));
    CHECK(ploc_frame.quick_menu.footer_hint == cat.get(str_id::kMenuFooterCatalog));
    CHECK(kb.lines(&cat)[5].find(cat.get(str_id::kKeyboardActionShift)) != std::string::npos);

    // Theme uppercase_labels uppercases headings/pills/tabs without changing strings
    cat.set_locale("en");
    theme.typography.uppercase_labels = true;
    const DrawList upper_dl = build_overlay_draw_list(bridge.build_frame(snap, 1280, 720), theme, {}, &cat);
    bool saw_modes_upper = false;
    bool saw_chat_upper = false;
    for (const DrawCommand& cmd : upper_dl.commands) {
        if (cmd.role == "quick_menu" && cmd.kind == DrawCommandKind::TextRun && cmd.text == "MODES") {
            saw_modes_upper = true;
        }
        if (cmd.role == "toast" && cmd.kind == DrawCommandKind::TextRun &&
            starts_with(cmd.text, "[CHAT] ")) {
            saw_chat_upper = true;
        }
    }
    CHECK(saw_modes_upper && saw_chat_upper);

    // Switch back to en with uppercase_labels=false
    theme.typography.uppercase_labels = false;
    const OverlayFrameState back_en = bridge.build_frame(snap, 1280, 720);
    CHECK(back_en.quick_menu.title == "Modes");
}

void test_pseudolocale_layout_sweep() {
    const std::string root = PSYNET_UI_SOURCE_DIR;
    StringCatalog ploc;
    const StringLoadResult load_res = ploc.load_locale_file(root + "/strings/qps-ploc.strings.json");
    CHECK(load_res.ok);
    ploc.set_locale("qps-ploc");

    FontAtlasConfig font_cfg;
    font_cfg.atlas_width = 1024;
    font_cfg.atlas_height = 1024;
    FontAtlas atlas(font_cfg);
    if (!has_bundled_font()) {
        const std::string font_dir = root + "/third_party/fonts";
        atlas.add_trusted_game_dir(font_dir);
        CHECK(atlas.add_font_file("Liberation Mono", FontWeight::Regular,
                                  font_dir + "/LiberationMono-Regular.ttf",
                                  FontSource::GameAsset, FontTier::BundledFont).ok);
        CHECK(atlas.add_font_file("Liberation Mono", FontWeight::Bold,
                                  font_dir + "/LiberationMono-Bold.ttf",
                                  FontSource::GameAsset, FontTier::BundledFont).ok);
    }
    const TextMeasurer default_measurer{};
    const TextMeasurer font_measurer = atlas.make_text_measurer();

    const OverlayHostSnapshot snap = make_sample_snapshot(true);
    const OverlayPanelKind panels[] = {
        OverlayPanelKind::None,
        OverlayPanelKind::QuickMenu,
        OverlayPanelKind::Modes,
        OverlayPanelKind::Worlds,
        OverlayPanelKind::Characters,
        OverlayPanelKind::SaveSlots,
        OverlayPanelKind::Rules,
    };
    const int screens[][2] = {{640, 480}, {800, 600}, {1280, 720}, {1280, 800}, {1920, 1080}, {3840, 2160}};
    const int scales[] = {50, 100, 150, 200};

    for (bool upper : {false, true}) {
        Theme theme = default_theme();
        theme.typography.uppercase_labels = upper;

        for (OverlayPanelKind panel : panels) {
            OverlayHostBridge bridge;
            bridge.set_strings(&ploc);
            bridge.set_active_panel(panel);
            bridge.set_roster_open(panel == OverlayPanelKind::QuickMenu);

            for (const auto& sc : screens) {
                for (int pct : scales) {
                    OverlayFrameState frame = bridge.build_frame(snap, sc[0], sc[1], pct, 0.25f);
                    // Also stress empty chat + password placeholder variants at 1280x720.
                    if (panel == OverlayPanelKind::None && sc[0] == 1280 && sc[1] == 720 && pct == 100) {
                        frame.chat_overlay.recent_lines.clear();
                        frame.chat_overlay.input_text.clear();
                        frame.chat_overlay.mask_input = true;
                    }

                    const std::string fps_orig = apply_text_case(ploc.format(str_id::kHudFps, {{"fps", "60"}}), upper);
                    const std::string range_orig =
                        apply_text_case(ploc.format(str_id::kHudRadarRange, {{"meters", "24"}}), upper);
                    const std::string chat_title_orig = apply_text_case(ploc.get(str_id::kChatTitleDefault), upper);
                    const std::string qmenu_title_orig = apply_text_case(frame.quick_menu.title, upper);

                    const DrawList dl_def = build_overlay_draw_list(frame, theme, default_measurer, &ploc);
                    verify_draw_list_strict(dl_def, default_measurer);
                    check_no_chop_without_ellipsis(dl_def, "fps", {fps_orig});
                    check_no_chop_without_ellipsis(dl_def, "chat", {chat_title_orig, ploc.get(str_id::kChatEmpty),
                                                                    frame.chat_overlay.hint_line});
                    if (frame.quick_menu.open) {
                        check_no_chop_without_ellipsis(dl_def, "quick_menu",
                                                       {qmenu_title_orig, frame.quick_menu.subtitle,
                                                        frame.quick_menu.footer_hint});
                    }

                    // Run real FontAtlas measurer across representative sizes to catch wide accented glyphs.
                    if ((sc[0] == 640 && sc[1] == 480 && pct == 100) ||
                        (sc[0] == 1280 && sc[1] == 720 && (pct == 100 || pct == 200)) ||
                        (sc[0] == 1920 && sc[1] == 1080 && pct == 150)) {
                        const DrawList dl_font = build_overlay_draw_list(frame, theme, font_measurer, &ploc);
                        verify_draw_list_strict(dl_font, font_measurer);
                        check_no_chop_without_ellipsis(dl_font, "fps", {fps_orig});
                        for (const DrawCommand& cmd : dl_font.commands) {
                            if (cmd.role == "radar" && cmd.kind == DrawCommandKind::TextRun &&
                                cmd.text != "^" && cmd.text != "BCN" &&
                                cmd.text != apply_text_case(ploc.get(str_id::kHudRadarDefaultFooter), upper)) {
                                if (cmd.text != range_orig) {
                                    CHECK(ends_with(cmd.text, "..."));
                                }
                            }
                        }
                    }
                }
            }
        }
    }
}

} // namespace

int main() {
    test_embedded_english_and_schema_loading();
    test_fallback_overrides_and_placeholders();
    test_plurals_and_locales();
    test_case_transform_and_server_errors();
    test_live_switch_and_uppercase_theme();
    test_pseudolocale_layout_sweep();
    return failures == 0 ? 0 : 1;
}
