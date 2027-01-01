#include "check.h"

#include "psynet_ui/chat_console.h"
#include "psynet_ui/draw_list.h"
#include "psynet_ui/font.h"
#include "psynet_ui/host_interface.h"
#include "psynet_ui/hud_controller.h"
#include "psynet_ui/input.h"
#include "psynet_ui/layout.h"
#include "psynet_ui/mode_hud_types.h"
#include "psynet_ui/strings.h"
#include "psynet_ui/theme.h"
#include "psynet_ui/untrusted.h"

#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <fstream>
#include <sstream>
#include <string>
#include <vector>

using namespace psynet_ui;

namespace {

std::string source_path(const char* rel) {
#ifdef PSYNET_UI_SOURCE_DIR
    return std::string(PSYNET_UI_SOURCE_DIR) + "/" + rel;
#else
    return std::string(rel);
#endif
}

std::string read_text(const std::string& path) {
    std::ifstream in(path, std::ios::binary);
    std::ostringstream ss;
    ss << in.rdbuf();
    return ss.str();
}

void write_text(const std::string& path, const std::string& content) {
    std::ofstream out(path, std::ios::binary);
    out << content;
}

struct TestHost final : IOverlayHost {
    std::vector<OverlayAction> actions;
    ActionResultState next_state = ActionResultState::Succeeded;
    std::string next_message;
    std::string next_error_code;

    ActionStatus dispatch(const OverlayAction& action) override {
        actions.push_back(action);
        ActionStatus st;
        st.request_id = action.request_id;
        st.action_id = action.action_id;
        st.state = next_state;
        st.message = next_message;
        st.error_code = next_error_code;
        return st;
    }
};

struct LogCapture {
    std::vector<std::string> lines;
    static void write(int /*level*/, const char* msg, void* ud) {
        if (ud != nullptr && msg != nullptr) {
            static_cast<LogCapture*>(ud)->lines.push_back(msg);
        }
    }
};

InputFrame empty_frame(float dt = 0.05f) {
    InputFrame f;
    f.dt_sec = dt;
    return f;
}

InputFrame key_frame(PhysicalKey key, float dt = 0.05f) {
    InputFrame f = empty_frame(dt);
    f.keys.set(key, true);
    return f;
}

InputFrame text_frame(const std::string& utf8, float dt = 0.05f) {
    InputFrame f = empty_frame(dt);
    f.text_from_os = true;
    f.utf8_text = utf8;
    return f;
}

bool draw_list_contains_text(const DrawList& dl, const std::string& needle) {
    for (const DrawCommand& cmd : dl.commands) {
        if (cmd.kind == DrawCommandKind::TextRun && cmd.text.find(needle) != std::string::npos) {
            return true;
        }
    }
    return false;
}

bool draw_list_has_role(const DrawList& dl, const std::string& role) {
    for (const DrawCommand& cmd : dl.commands) {
        if (cmd.role == role) return true;
    }
    return false;
}

struct RoleRect {
    std::string role;
    Rect rect;
};

std::vector<RoleRect> collect_panel_rects(const DrawList& dl) {
    std::vector<RoleRect> out;
    auto push_first_outline = [&](const std::string& role) {
        for (const DrawCommand& cmd : dl.commands) {
            if (cmd.role == role && cmd.kind == DrawCommandKind::OutlineRect) {
                out.push_back(RoleRect{role, cmd.rect});
                return;
            }
        }
    };
    push_first_outline("fps");
    push_first_outline("status");
    push_first_outline("mode_card");
    push_first_outline("radar");
    push_first_outline("alert_banner");
    push_first_outline("hotkey_strip");
    push_first_outline("chat");
    for (const DrawCommand& cmd : dl.commands) {
        if (cmd.role == "toast" && cmd.kind == DrawCommandKind::OutlineRect) {
            out.push_back(RoleRect{"toast", cmd.rect});
        } else if (cmd.role == "custom_panel" && cmd.kind == DrawCommandKind::PushClip) {
            out.push_back(RoleRect{"custom_panel", cmd.rect});
        }
    }
    return out;
}

void check_no_pairwise_overlap(const DrawList& dl, const SafeZones& zones, const char* label) {
    const float vw = dl.layout_w;
    const float vh = dl.layout_h;
    int clip_depth = 0;
    for (const DrawCommand& cmd : dl.commands) {
        if (cmd.kind == DrawCommandKind::PushClip) {
            ++clip_depth;
        } else if (cmd.kind == DrawCommandKind::PopClip) {
            CHECK(clip_depth > 0);
            --clip_depth;
        } else if (cmd.kind == DrawCommandKind::FillRect || cmd.kind == DrawCommandKind::OutlineRect) {
            CHECK(cmd.rect.x >= -0.5f);
            CHECK(cmd.rect.y >= -0.5f);
            CHECK(cmd.rect.right() <= vw + 0.5f);
            CHECK(cmd.rect.bottom() <= vh + 0.5f);
        }
    }
    CHECK(clip_depth == 0);

    const std::vector<RoleRect> panels = collect_panel_rects(dl);
    for (std::size_t i = 0u; i < panels.size(); ++i) {
        if (panels[i].role == "radar" || panels[i].role == "custom_panel" || panels[i].role == "alert_banner" ||
            panels[i].role == "fps" || panels[i].role == "status") {
            CHECK(!zones.overlaps_any(panels[i].rect, vw, vh));
        }
        for (std::size_t j = i + 1u; j < panels.size(); ++j) {
            if (panels[i].rect.intersects(panels[j].rect)) {
                std::fprintf(stderr, "OVERLAP [%s]: %s (%.1f,%.1f %.1fx%.1f) vs %s (%.1f,%.1f %.1fx%.1f)\n", label,
                             panels[i].role.c_str(), panels[i].rect.x, panels[i].rect.y, panels[i].rect.w,
                             panels[i].rect.h, panels[j].role.c_str(), panels[j].rect.x, panels[j].rect.y,
                             panels[j].rect.w, panels[j].rect.h);
                CHECK(false);
            }
        }
    }
}

OverlayHostSnapshot make_sample_snapshot() {
    OverlayHostSnapshot snap;
    snap.session.connection = ConnectionState::Connected;
    snap.session.is_host = true;
    snap.session.room_code = "SKY-482";
    snap.session.max_players = 8;
    snap.session.relay_ping_ms = 28;
    snap.session.players = {
        PlayerEntry{"p1", "Alex", "Host", "Hub", 0, 120, 22, true, true, true, true},
        PlayerEntry{"p2", "Bea", "Scout", "Deck", 0, 90, 35, false, false, true, true},
        PlayerEntry{"p3", "Carl", "Guard", "Dock", 1, 45, 51, false, false, false, false},
    };
    snap.hud.fps = 144;
    snap.hud.safe_zones = SafeZones::standard_hud_example();
    snap.hud.mode_panel.visible = true;
    snap.hud.mode_panel.accent = ModeHudAccent::Cyan;
    snap.hud.mode_panel.title = "Beacon Run";
    snap.hud.mode_panel.subtitle = "Cloud Deck";
    snap.hud.mode_panel.role_banner = "Runner";
    snap.hud.mode_panel.center_alert = "Beacon active";
    snap.hud.mode_panel.progress_fraction = 0.65f;
    snap.hud.mode_panel.progress_label = "1:20 left";
    snap.hud.mode_panel.local_rank_index = 0;
    snap.hud.mode_panel.scoreboard_lines = {"1. Alex 120", "2. Bea 90", "3. Carl 45"};
    snap.hud.mode_panel.hotkey_strip = "[F2] Menu  [F3] Chat  [Tab] Roster  |  [E] Ping";
    snap.hud.mode_panel.show_radar = true;
    snap.hud.mode_panel.radar_footer = "Beacon 18m";
    snap.hud.mode_panel.radar_blips = {
        RadarBlip{0.25f, 0.55f, 18.0f, RadarBlipKind::Ping, true, false, false, "BCN"},
        RadarBlip{-0.45f, 0.15f, 12.0f, RadarBlipKind::Seeker, false, true, false, "TAG"},
        RadarBlip{0.4f, -0.3f, 9.0f, RadarBlipKind::Objective, false, false, false, "OBJ"},
        RadarBlip{-0.15f, -0.5f, 6.0f, RadarBlipKind::Teammate, false, false, true, "Bea"},
    };
    snap.hud.toasts = {
        HudToast{"Host verified", MessageKind::Success, 1.0f, 10.0f, ""},
        HudToast{"Ready up", MessageKind::Chat, 2.0f, 10.0f, "Bea"},
    };
    return snap;
}

CustomHudPanel make_custom_card() {
    CustomHudPanel cp;
    cp.id = "gear";
    cp.visible = true;
    cp.anchor = CustomHudAnchor::TopRight;
    cp.accent = ModeHudAccent::Gold;
    cp.title = "Loadout";
    cp.subtitle = "Slot 1";
    cp.progress_fraction = 0.75f;
    cp.progress_label = "3/4";
    return cp;
}

void test_utf8_cursor_and_96_byte_limit() {
    StringCatalog tr;
    ChatController chat;
    chat.set_strings(&tr);
    OverlayHostSnapshot snap = make_sample_snapshot();
    TestHost host;

    chat.set_open(true, false);
    // Insert "cafe\xC3\xA9" (e-acute = 2 bytes) -> 6 bytes total.
    chat.handle_input(text_frame("caf\xC3\xA9"), 1.0f, snap, &host);
    CHECK(chat.input_byte_length() == 5u);
    CHECK(chat.cursor_pos() == 5u);

    // Move left over 2-byte 'e-acute' to byte 3.
    chat.handle_input(key_frame(PhysicalKey::ArrowLeft), 1.1f, snap, &host);
    CHECK(chat.cursor_pos() == 3u);
    chat.handle_input(empty_frame(), 1.15f, snap, &host);

    // Insert '!' at byte 3 -> "caf!\xC3\xA9".
    chat.handle_input(text_frame("!"), 1.2f, snap, &host);
    CHECK(chat.cursor_pos() == 4u);
    const ChatOverlayState st1 = chat.build_chat_state(snap);
    CHECK(st1.input_text == "caf!\xC3\xA9");
    CHECK(st1.cursor_pos == 4);

    // Delete removes the whole 2-byte 'e-acute' at the cursor.
    chat.handle_input(key_frame(PhysicalKey::Delete), 1.25f, snap, &host);
    CHECK(chat.build_chat_state(snap).input_text == "caf!");

    // Home jumps to 0, End jumps to end.
    chat.handle_input(key_frame(PhysicalKey::Home), 1.3f, snap, &host);
    CHECK(chat.cursor_pos() == 0u);
    chat.handle_input(key_frame(PhysicalKey::End), 1.35f, snap, &host);
    CHECK(chat.cursor_pos() == 4u);

    // Cyrillic text: each letter is 2 UTF-8 bytes; 96-byte limit stops at whole codepoints.
    chat.set_open(true, false);
    std::string cyr;
    for (int i = 0; i < 60; ++i) cyr += "\xD0\x96"; // 120 bytes total (60 x 2-byte Cyrillic letters)
    InputFrame paste = empty_frame();
    paste.paste_requested = true;
    paste.pasted_utf8 = cyr;
    const ChatStepResult paste_res = chat.handle_input(paste, 2.0f, snap, &host);
    CHECK(paste_res.hit_byte_limit);
    CHECK(chat.input_byte_length() == 96u);
    const ChatOverlayState st_lim = chat.build_chat_state(snap);
    CHECK(st_lim.hint_line.find("96/96") != std::string::npos);
    CHECK(st_lim.hint_line.find("Limit") != std::string::npos);
    CHECK(st_lim.input_text == sanitize_utf8(st_lim.input_text));
    // sanitize_chat_line also obeys 96-byte UTF-8 boundary cap.
    const std::string clamped = sanitize_chat_line(cyr + "Z", 96u);
    CHECK(clamped.size() == 96u);
    CHECK(clamped == sanitize_utf8(clamped));
}

bool custom_block_spoiler(std::string_view text, std::string& out_filtered, void* /*ud*/) {
    out_filtered = std::string(text);
    return text.find("spoiler") == std::string_view::npos;
}

void test_anti_spoofing_mute_word_filter_and_feedback() {
    StringCatalog tr;
    ChatController chat;
    chat.set_strings(&tr);
    OverlayHostSnapshot snap = make_sample_snapshot();

    // Anti-spoofing forces player messages to Chat (or Whisper), never Alert/Info/Event.
    CHECK(chat.push_player_message("p2", "", "Fake\x07\nAlert", MessageKind::Alert, 1.0f, &snap.session) ==
          ChatIngestResult::Accepted);
    CHECK(chat.messages().back().kind == MessageKind::Chat);
    CHECK(chat.messages().back().sender == "Player");
    CHECK(chat.messages().back().text.find('\n') == std::string::npos);

    CHECK(chat.push_player_message("p2", "Bea", "Psst", MessageKind::Whisper, 1.1f, &snap.session) ==
          ChatIngestResult::Accepted);
    CHECK(chat.messages().back().kind == MessageKind::Whisper);

    // Local and session muting drop messages cleanly.
    chat.mute_player("p2");
    CHECK(chat.push_player_message("p2", "Bea", "Muted msg", MessageKind::Chat, 1.2f, &snap.session) ==
          ChatIngestResult::Muted);
    chat.unmute_player("p2");
    snap.session.muted_player_ids.push_back("p3");
    CHECK(chat.push_player_message("p3", "Carl", "Session muted", MessageKind::Chat, 1.3f, &snap.session) ==
          ChatIngestResult::Muted);

    // Word filter whole-word masking ("bad" masked, "badge" preserved) and block mode + custom callback.
    ChatWordFilter wf;
    wf.mode = ChatWordFilterMode::Mask;
    wf.blocked_words = {"bad"};
    std::string sample = "A bad badge is BAD";
    CHECK(chat_mask_blocked_words(sample, wf.blocked_words) == 2);
    CHECK(sample == "A *** badge is ***");

    wf.mode = ChatWordFilterMode::Block;
    wf.custom_filter = custom_block_spoiler;
    chat.set_word_filter(wf);
    CHECK(chat.push_player_message("p2", "Bea", "Nice badge", MessageKind::Chat, 1.4f, &snap.session) ==
          ChatIngestResult::Accepted);
    CHECK(chat.push_player_message("p2", "Bea", "That was bad", MessageKind::Chat, 1.5f, &snap.session) ==
          ChatIngestResult::BlockedByFilter);
    CHECK(chat.push_player_message("p2", "Bea", "No spoiler here", MessageKind::Chat, 1.6f, &snap.session) ==
          ChatIngestResult::BlockedByFilter);

    // Local rate limit + async error_code feedback.
    ChatWordFilter off;
    chat.set_word_filter(off);
    ChatConsoleConfig cfg;
    cfg.rate_limit_max_messages = 1;
    cfg.rate_limit_window_sec = 5.0f;
    chat.set_config(cfg);

    TestHost host;
    host.next_state = ActionResultState::Pending;
    chat.set_open(true, false);
    chat.handle_input(text_frame("First"), 10.0f, snap, &host);
    const ChatStepResult s1 = chat.handle_input(key_frame(PhysicalKey::Enter), 10.1f, snap, &host);
    CHECK(s1.submitted);
    CHECK(host.actions.size() == 1u);
    const std::uint64_t req_id = host.actions[0].request_id;

    chat.handle_input(empty_frame(), 10.2f, snap, &host);
    chat.set_open(true, false);
    chat.handle_input(text_frame("Too soon"), 10.3f, snap, &host);
    const ChatStepResult s2 = chat.handle_input(key_frame(PhysicalKey::Enter), 10.4f, snap, &host);
    CHECK(s2.blocked_local);
    CHECK(host.actions.size() == 1u);
    CHECK(chat.messages().back().kind == MessageKind::Alert);

    // Async rate_limit failure reported through action_updates surfaces as Alert.
    snap.action_updates.push_back(ActionStatus{req_id, "chat.send", ActionResultState::Failed, "", "rate_limit"});
    chat.sync_action_updates(snap, 10.5f);
    CHECK(chat.messages().back().kind == MessageKind::Alert);
    CHECK(chat.messages().back().text.find("Too many") != std::string::npos);
}

void test_slash_commands_autocomplete_and_password_secrecy() {
    StringCatalog tr;
    Theme theme = default_theme();
    LogCapture logs;
    OverlayHostSnapshot snap = make_sample_snapshot();
    snap.services.log = LogCapture::write;
    snap.services.user_data = &logs;

    ChatController chat;
    chat.set_strings(&tr);

    SlashCommandDef kick_cmd;
    kick_cmd.name = "kick";
    kick_cmd.help_text = "Remove a player";
    kick_cmd.host_only = true;
    kick_cmd.args.push_back(SlashCommandArg{"player", SlashArgKind::PlayerName, true, {}});
    CHECK(chat.commands().register_command(kick_cmd));

    SlashCommandDef mode_cmd;
    mode_cmd.name = "mode";
    mode_cmd.help_text = "Pick mode";
    mode_cmd.args.push_back(SlashCommandArg{"mode", SlashArgKind::Choice, true, {"tag", "race"}});
    CHECK(chat.commands().register_command(mode_cmd));

    SlashCommandDef auth_cmd;
    auth_cmd.name = "auth";
    auth_cmd.help_text = "Authenticate";
    auth_cmd.args.push_back(SlashCommandArg{"user", SlashArgKind::Text, true, {}});
    auth_cmd.args.push_back(SlashCommandArg{"password", SlashArgKind::Password, true, {}});
    CHECK(chat.commands().register_command(auth_cmd));

    SlashCommandDef setpw_cmd;
    setpw_cmd.name = "setpw";
    setpw_cmd.help_text = "Set room password";
    setpw_cmd.secret_args = true;
    setpw_cmd.args.push_back(SlashCommandArg{"password", SlashArgKind::Password, true, {}});
    CHECK(chat.commands().register_command(setpw_cmd));

    // Built-in /help cannot be overridden.
    SlashCommandDef fake_help;
    fake_help.name = "help";
    CHECK(!chat.commands().register_command(fake_help));

    TestHost host;
    // Built-in /help runs locally.
    chat.set_open(true, false);
    chat.handle_input(text_frame("/help"), 1.0f, snap, &host);
    chat.handle_input(key_frame(PhysicalKey::Enter), 1.1f, snap, &host);
    CHECK(host.actions.empty());
    CHECK(chat.messages().back().text.find("/mode") != std::string::npos);

    // Non-host cannot see or invoke host-only /kick.
    OverlayHostSnapshot guest_snap = snap;
    guest_snap.session.is_host = false;
    chat.set_open(true, false);
    chat.handle_input(text_frame("/kick Bea"), 1.2f, guest_snap, &host);
    const ChatStepResult denied_host = chat.handle_input(key_frame(PhysicalKey::Enter), 1.3f, guest_snap, &host);
    CHECK(denied_host.blocked_local);
    CHECK(host.actions.empty());

    // Unknown command stays local, never echoes arguments, never sends chat.
    chat.set_open(true, false);
    chat.handle_input(text_frame("/nope secret_arg_xyz"), 1.4f, snap, &host);
    const ChatStepResult unk = chat.handle_input(key_frame(PhysicalKey::Enter), 1.5f, snap, &host);
    CHECK(unk.blocked_local);
    CHECK(host.actions.empty());
    CHECK(chat.messages().back().text.find("nope") != std::string::npos);
    CHECK(chat.messages().back().text.find("secret_arg_xyz") == std::string::npos);

    // Autocomplete completes command names, player names, and choice values.
    chat.set_open(true, false);
    chat.handle_input(text_frame("/ki"), 2.0f, snap, &host);
    chat.handle_input(key_frame(PhysicalKey::Tab), 2.1f, snap, &host);
    CHECK(chat.build_chat_state(snap).input_text == "/kick");
    chat.handle_input(empty_frame(), 2.15f, snap, &host);
    chat.handle_input(text_frame(" B"), 2.2f, snap, &host);
    chat.handle_input(key_frame(PhysicalKey::Tab), 2.3f, snap, &host);
    CHECK(chat.build_chat_state(snap).input_text == "/kick Bea");

    chat.set_open(true, false);
    chat.handle_input(text_frame("/mode r"), 2.4f, snap, &host);
    chat.handle_input(key_frame(PhysicalKey::Tab), 2.5f, snap, &host);
    CHECK(chat.build_chat_state(snap).input_text == "/mode race");

    // Password command secrecy: multi-arg /auth, /setpw, and built-in /password never leak anywhere.
    const std::string secret = "SuperSecret99\xC3\xA9";
    chat.set_open(true, false);
    chat.handle_input(text_frame("/auth alice " + secret), 3.0f, snap, &host);
    const ChatOverlayState auth_st = chat.build_chat_state(snap);
    CHECK(auth_st.input_text.find("SuperSecret99") == std::string::npos);
    CHECK(auth_st.input_text.find("/auth alice ") == 0u);
    CHECK(auth_st.input_text.find('*') != std::string::npos);
    CHECK(auth_st.autocomplete_matches.empty());
    CHECK(auth_st.ghost_suffix.empty());

    OverlayFrameState auth_frame;
    auth_frame.chat_overlay = auth_st;
    const DrawList auth_dl = build_overlay_draw_list(auth_frame, theme, {}, &tr);
    CHECK(!draw_list_contains_text(auth_dl, "SuperSecret99"));
    CHECK(!draw_list_contains_text(auth_dl, secret));

    // Failure echo for secret command must NOT leak raw ActionStatus::message.
    host.next_state = ActionResultState::Failed;
    host.next_message = "Bad password " + secret;
    const ChatStepResult auth_res = chat.handle_input(key_frame(PhysicalKey::Enter), 3.1f, snap, &host);
    CHECK(auth_res.submitted);
    CHECK(auth_res.dispatched_action.arg.empty());
    for (const std::string& h : chat.history()) {
        CHECK(h.find("SuperSecret99") == std::string::npos);
    }
    for (const ChatMessageEntry& m : chat.messages()) {
        CHECK(m.text.find("SuperSecret99") == std::string::npos);
    }
    for (const HudToast& t : chat.active_toasts(3.2f, 20u)) {
        CHECK(t.text.find("SuperSecret99") == std::string::npos);
    }
    CHECK(logs.lines.empty());

    // Direct /setpw and built-in /password check.
    chat.set_open(true, false);
    chat.handle_input(text_frame("/setpw HiddenPass123"), 4.0f, snap, &host);
    CHECK(chat.build_chat_state(snap).input_text.find("HiddenPass123") == std::string::npos);
    chat.handle_input(key_frame(PhysicalKey::Enter), 4.1f, snap, &host);
    for (const std::string& h : chat.history()) {
        CHECK(h.find("HiddenPass123") == std::string::npos);
    }

    OverlayFrameState raw_pw_frame;
    raw_pw_frame.chat_overlay.open = true;
    raw_pw_frame.chat_overlay.input_text = "/password DirectRawPw";
    raw_pw_frame.chat_overlay.cursor_pos = 18;
    const DrawList pw_dl = build_overlay_draw_list(raw_pw_frame, theme, {}, &tr);
    CHECK(!draw_list_contains_text(pw_dl, "DirectRawPw"));

    // Leading spaces before a secret command stay masked and never leak to DrawList.
    chat.set_open(true, false);
    chat.handle_input(text_frame(" /setpw LeadingSpaceSecret"), 4.5f, snap, &host);
    const ChatOverlayState lead_st = chat.build_chat_state(snap);
    CHECK(lead_st.is_command_mode);
    CHECK(lead_st.input_text.find("LeadingSpaceSecret") == std::string::npos);
    OverlayFrameState lead_frame;
    lead_frame.chat_overlay = lead_st;
    CHECK(!draw_list_contains_text(build_overlay_draw_list(lead_frame, theme, {}, &tr), "LeadingSpaceSecret"));

    // Pressing Up/Down while editing a secret command does not save the partial password as draft.
    chat.set_open(true, false);
    chat.handle_input(text_frame("/setpw PartialSecret"), 4.6f, snap, &host);
    chat.handle_input(key_frame(PhysicalKey::ArrowUp), 4.7f, snap, &host);
    chat.handle_input(empty_frame(), 4.75f, snap, &host);
    chat.handle_input(key_frame(PhysicalKey::ArrowDown), 4.8f, snap, &host);
    CHECK(chat.build_chat_state(snap).input_text.empty());
}

void test_burst_150_messages_and_hud_modes() {
    StringCatalog tr;
    Theme theme = default_theme();
    OverlayHostSnapshot snap = make_sample_snapshot();
    snap.hud.fps = 1234; // Verify FPS > 999 renders cleanly instead of clamping to 999.
    ChatController chat;
    chat.set_strings(&tr);
    HudController hud;
    hud.set_strings(&tr);

    for (int i = 0; i < 150; ++i) {
        const std::string msg = "Msg #" + std::to_string(i);
        chat.push_player_message("p2", "Bea", msg, MessageKind::Chat, static_cast<float>(i) * 0.01f, &snap.session);
        HudToast t;
        t.text = msg;
        t.kind = MessageKind::Info;
        hud.push_toast(t, static_cast<float>(i) * 0.01f);
    }
    CHECK(chat.messages().size() == kMaxMessages);
    CHECK(hud.toast_count() == kMaxMessages);

    chat.set_open(true, false);
    const OverlayFrameState burst_frame =
        hud.build_frame(snap, 1280, 720, 100, 2.0f, false, &chat, {make_custom_card()});
    const DrawList burst_dl = build_overlay_draw_list(burst_frame, theme, {}, &tr);
    CHECK(draw_list_contains_text(burst_dl, "Msg #149"));
    CHECK(!draw_list_contains_text(burst_dl, "Msg #0"));
    CHECK(draw_list_contains_text(burst_dl, "1234 FPS"));
    CHECK(burst_dl.commands.size() < 400u);

    // Compact mode drops subtitle, scoreboard, and hotkeys.
    hud.set_visibility(HudVisibility::compact_preset());
    chat.set_open(false);
    const OverlayFrameState compact_frame = hud.build_frame(snap, 1280, 720, 100, 2.0f, false, &chat);
    CHECK(compact_frame.mode_panel.subtitle.empty());
    CHECK(compact_frame.mode_panel.scoreboard_lines.empty());
    CHECK(compact_frame.mode_panel.hotkey_strip.empty());

    // Photo mode hides everything including crosshair even when center alert persists.
    hud.set_visibility(HudVisibility::photo_mode_preset());
    snap.hud.mode_panel.center_alert_persist_in_photo_mode = true;
    snap.hud.mode_panel.crosshair = 2;
    const OverlayFrameState photo_frame = hud.build_frame(snap, 1280, 720, 100, 2.0f, false, &chat);
    const DrawList photo_dl = build_overlay_draw_list(photo_frame, theme, {}, &tr);
    CHECK(draw_list_has_role(photo_dl, "alert_banner"));
    CHECK(!draw_list_has_role(photo_dl, "crosshair"));
    CHECK(!draw_list_has_role(photo_dl, "radar"));
    CHECK(!draw_list_has_role(photo_dl, "fps"));

    // Game menu open returns empty DrawList and zero input capture.
    hud.set_visibility(HudVisibility::standard());
    chat.set_open(true, false);
    const OverlayFrameState gm_frame = hud.build_frame(snap, 1280, 720, 100, 2.0f, true, &chat);
    const InputCaptureRequest gm_cap = compute_input_capture(gm_frame);
    CHECK(!gm_cap.keyboard && !gm_cap.mouse && !gm_cap.controller && !gm_cap.text_input);
    CHECK(build_overlay_draw_list(gm_frame, theme, {}, &tr).commands.empty());

    // Roster scrim hides custom HUD panels.
    hud.set_roster_open(true);
    chat.set_open(false);
    const OverlayFrameState roster_frame =
        hud.build_frame(snap, 1280, 720, 100, 2.0f, false, &chat, {make_custom_card()});
    const DrawList roster_dl = build_overlay_draw_list(roster_frame, theme, {}, &tr);
    CHECK(draw_list_has_role(roster_dl, "roster"));
    CHECK(!draw_list_has_role(roster_dl, "custom_panel"));
}

void test_radar_shapes_and_hotkeys() {
    StringCatalog tr;
    Theme theme = default_theme();
    OverlayHostSnapshot snap = make_sample_snapshot();
    snap.hud.safe_zones = SafeZones::none();
    HudController hud;
    hud.set_strings(&tr);
    const OverlayFrameState frame = hud.build_frame(snap, 1280, 720, 100, 0.25f);
    const DrawList dl = build_overlay_draw_list(frame, theme, {}, &tr);
    check_no_pairwise_overlap(dl, frame.safe_zones, "radar_no_safezone");

    // Verify all 4 blip kinds emit distinct radar primitives (Ping diamond, Seeker triangle, Objective square,
    // Teammate circle).
    int objective_rects = 0;
    int teammate_circles = 0;
    int seeker_tris = 0;
    int ping_tris = 0;
    for (const DrawCommand& cmd : dl.commands) {
        if (cmd.role != "radar") continue;
        if (cmd.kind == DrawCommandKind::FillRect && cmd.color.token == ColorToken::AccentCyan) ++objective_rects;
        if (cmd.kind == DrawCommandKind::FillCircle && cmd.color.token == ColorToken::StatusGood) ++teammate_circles;
        if (cmd.kind == DrawCommandKind::Triangle && cmd.color.token == ColorToken::StatusBad) ++seeker_tris;
        if (cmd.kind == DrawCommandKind::Triangle && cmd.color.token == ColorToken::AccentGold) ++ping_tris;
    }
    CHECK(objective_rects >= 1);
    CHECK(teammate_circles >= 1);
    CHECK(seeker_tris >= 1);
    CHECK(ping_tris >= 2);
}

OverlayFrameState make_golden_hud_scene(bool with_chat, int w, int h, int scale_pct) {
    StringCatalog tr;
    OverlayHostSnapshot snap = make_sample_snapshot();
    snap.hud.safe_zones = SafeZones::standard_hud_example();
    ChatController chat;
    chat.set_strings(&tr);
    if (with_chat) {
        SlashCommandDef mode_cmd;
        mode_cmd.name = "mode";
        mode_cmd.help_text = "Switch game mode";
        chat.commands().register_command(mode_cmd);
        SlashCommandDef mute_cmd;
        mute_cmd.name = "mute";
        mute_cmd.help_text = "Mute player";
        chat.commands().register_command(mute_cmd);
        chat.push_system_message("Connected", MessageKind::Info, 0.1f, false);
        chat.push_player_message("p2", "Bea", "On my way!", MessageKind::Chat, 0.2f, &snap.session);
        chat.set_open(true, true);
        InputFrame tf = text_frame("m");
        chat.handle_input(tf, 0.25f, snap);
    }
    HudController hud;
    hud.set_strings(&tr);
    return hud.build_frame(snap, w, h, scale_pct, 0.25f, false, with_chat ? &chat : nullptr, {make_custom_card()});
}

void test_matrix_and_goldens(bool write_goldens) {
    const std::string root = source_path("");
    StringCatalog en_tr;
    StringCatalog ploc_tr;
    CHECK(ploc_tr.load_locale_file(source_path("strings/qps-ploc.strings.json")).ok);
    ploc_tr.set_locale("qps-ploc");
    const Theme theme = default_theme();
    const TextMeasurer measurer{};

    const int sizes[][2] = {{800, 600}, {1280, 720}, {1920, 1080}};
    const int scales[] = {50, 100, 200};
    for (const auto& sz : sizes) {
        for (int scale : scales) {
            for (bool with_chat : {false, true}) {
                const OverlayFrameState f = make_golden_hud_scene(with_chat, sz[0], sz[1], scale);
                check_no_pairwise_overlap(build_overlay_draw_list(f, theme, measurer, &en_tr), f.safe_zones, "en");
                check_no_pairwise_overlap(build_overlay_draw_list(f, theme, measurer, &ploc_tr), f.safe_zones, "ploc");
            }
        }
    }

    struct GoldenCase {
        const char* rel_path;
        DrawList list;
        SafeZones zones;
    };
    const OverlayFrameState g_chat_50 = make_golden_hud_scene(true, 1280, 720, 50);
    const OverlayFrameState g_chat_200 = make_golden_hud_scene(true, 1280, 720, 200);
    const OverlayFrameState g_play_50 = make_golden_hud_scene(false, 1280, 720, 50);
    const OverlayFrameState g_play_200 = make_golden_hud_scene(false, 1280, 720, 200);
    const std::vector<GoldenCase> goldens = {
        {"tests/golden/hud_all_chat_1280x720_s50.txt", build_overlay_draw_list(g_chat_50, theme, measurer, &en_tr),
         g_chat_50.safe_zones},
        {"tests/golden/hud_all_chat_1280x720_s200.txt", build_overlay_draw_list(g_chat_200, theme, measurer, &en_tr),
         g_chat_200.safe_zones},
        {"tests/golden/hud_all_play_1280x720_s50.txt", build_overlay_draw_list(g_play_50, theme, measurer, &en_tr),
         g_play_50.safe_zones},
        {"tests/golden/hud_all_play_1280x720_s200.txt", build_overlay_draw_list(g_play_200, theme, measurer, &en_tr),
         g_play_200.safe_zones},
    };
    for (const GoldenCase& g : goldens) {
        check_no_pairwise_overlap(g.list, g.zones, g.rel_path);
        const std::string actual = format_draw_list(g.list);
        const std::string full = root + g.rel_path;
        if (write_goldens) {
            write_text(full, actual);
        } else {
            const std::string expected = read_text(full);
            CHECK(!expected.empty());
            CHECK(actual == expected);
        }
    }
}

} // namespace

int main(int argc, char** argv) {
    const bool write_goldens = (argc >= 2 && std::strcmp(argv[1], "--write-goldens") == 0);
    test_utf8_cursor_and_96_byte_limit();
    test_anti_spoofing_mute_word_filter_and_feedback();
    test_slash_commands_autocomplete_and_password_secrecy();
    test_burst_150_messages_and_hud_modes();
    test_radar_shapes_and_hotkeys();
    test_matrix_and_goldens(write_goldens);
    return failures == 0 ? 0 : 1;
}
