#pragma once

// Translated string catalog matching Psylaunch's schemas/strings.schema.json.
// Supports layered game overrides, per-string fallback to English, named
// {placeholder} substitution (single-pass, non-recursive), locale plural rules,
// live language switching without restart, UTF-8 uppercase transforms for theme
// labels, and server error code mapping.

#include "psynet_ui/mode_hud_types.h"

#include <cstddef>
#include <cstdint>
#include <initializer_list>
#include <map>
#include <string>
#include <string_view>
#include <vector>

namespace psynet_ui {

inline constexpr int kStringsSchemaVersion = 1;
inline constexpr std::size_t kMaxStringsFileBytes = 512u * 1024u;
inline constexpr int kMaxStringsJsonDepth = 12;
inline constexpr std::size_t kMaxStringsEntries = 4096u;

// Every core UI string ID (mirrors strings/en.strings.json).
// Plural base IDs resolve "<base>.zero" (when count == 0 and present),
// "<base>.<category>" for the active locale, "<base>.other", then "<base>".
namespace str_id {

inline constexpr const char* kStatusOff = "status.off";
inline constexpr const char* kStatusConnecting = "status.connecting";
inline constexpr const char* kStatusOnline = "status.online";
inline constexpr const char* kStatusProblem = "status.problem";
inline constexpr const char* kStatusRoom = "status.room";
inline constexpr const char* kStatusPlayersCapacity = "status.players_capacity";
inline constexpr const char* kStatusPlayers = "status.players";
inline constexpr const char* kStatusPing = "status.ping";
inline constexpr const char* kStatusFailure = "status.failure";
inline constexpr const char* kStatusJoin = "status.join";

inline constexpr const char* kMessageTagInfo = "message.tag.info";
inline constexpr const char* kMessageTagSuccess = "message.tag.success";
inline constexpr const char* kMessageTagAlert = "message.tag.alert";
inline constexpr const char* kMessageTagCelebrate = "message.tag.celebrate";
inline constexpr const char* kMessageTagChat = "message.tag.chat";
inline constexpr const char* kMessageTagWhisper = "message.tag.whisper";
inline constexpr const char* kMessageTagJoinLeave = "message.tag.join_leave";
inline constexpr const char* kMessageTagEvent = "message.tag.event";
inline constexpr const char* kMessageFormatPlain = "message.format.plain";
inline constexpr const char* kMessageFormatSender = "message.format.sender";
inline constexpr const char* kMessageFormatSenderOnly = "message.format.sender_only";

inline constexpr const char* kHudFps = "hud.fps";
inline constexpr const char* kHudRadarRange = "hud.radar.range";
inline constexpr const char* kHudRadarDefaultFooter = "hud.radar.default_footer";

inline constexpr const char* kChatTitleDefault = "chat.title.default";
inline constexpr const char* kChatTitleCommand = "chat.title.command";
inline constexpr const char* kChatEmpty = "chat.empty";
inline constexpr const char* kChatPlaceholderDefault = "chat.placeholder.default";
inline constexpr const char* kChatPlaceholderPassword = "chat.placeholder.password";
inline constexpr const char* kChatSenderDefault = "chat.sender.default";
inline constexpr const char* kChatHintBytes = "chat.hint.bytes";
inline constexpr const char* kChatHintLimit = "chat.hint.limit";
inline constexpr const char* kChatHintCompleteOne = "chat.hint.complete_one";
inline constexpr const char* kChatHintCompleteMany = "chat.hint.complete_many";
inline constexpr const char* kChatHintCompleteCycle = "chat.hint.complete_cycle";
inline constexpr const char* kChatErrorUnknownCommand = "chat.error.unknown_command";
inline constexpr const char* kChatErrorHostOnly = "chat.error.host_only";
inline constexpr const char* kChatErrorFiltered = "chat.error.filtered";
inline constexpr const char* kChatErrorRateLimited = "chat.error.rate_limited";
inline constexpr const char* kChatErrorSendFailed = "chat.error.send_failed";
inline constexpr const char* kChatErrorCommandFailed = "chat.error.command_failed";
inline constexpr const char* kChatHelpHeader = "chat.help.header";
inline constexpr const char* kChatHelpDetail = "chat.help.detail";
inline constexpr const char* kChatHelpDetailNoDesc = "chat.help.detail_no_desc";
inline constexpr const char* kChatHelpBuiltin = "chat.help.builtin";
inline constexpr const char* kChatCommandSecretNote = "chat.command.secret_hidden";

inline constexpr const char* kMenuTitleDefault = "menu.title.default";
inline constexpr const char* kMenuConfirmPill = "menu.confirm.pill";
inline constexpr const char* kMenuConfirmPrompt = "menu.confirm.prompt";
inline constexpr const char* kMenuConfirmBanner = "menu.confirm.banner";
inline constexpr const char* kMenuUnavailableBanner = "menu.unavailable.banner";
inline constexpr const char* kMenuRoomSubtitle = "menu.room_subtitle";
inline constexpr const char* kMenuFooterCatalog = "menu.footer.catalog";
inline constexpr const char* kMenuFooterTabbed = "menu.footer.tabbed";
inline constexpr const char* kMenuPanelModes = "menu.panel.modes";
inline constexpr const char* kMenuPanelWorlds = "menu.panel.worlds";
inline constexpr const char* kMenuPanelCharacters = "menu.panel.characters";
inline constexpr const char* kMenuPanelSaveSlots = "menu.panel.save_slots";
inline constexpr const char* kMenuPanelRules = "menu.panel.rules";
inline constexpr const char* kMenuModePlayersRange = "menu.mode.players_range";
inline constexpr const char* kMenuWorldUnavailable = "menu.world.unavailable";
inline constexpr const char* kMenuCharacterActive = "menu.character.active";
inline constexpr const char* kMenuSaveSlotEmpty = "menu.save_slot.empty";
inline constexpr const char* kMenuSaveSlotReady = "menu.save_slot.ready";
inline constexpr const char* kMenuRuleHostOnly = "menu.rule.host_only";
inline constexpr const char* kMenuRiskyValue = "menu.risky_value";
inline constexpr const char* kMenuRiskyBadge = "menu.risky_badge";
inline constexpr const char* kMenuScrollPrefix = "menu.scroll_prefix";

inline constexpr const char* kActionStatusPending = "action.status.pending";
inline constexpr const char* kActionStatusFailed = "action.status.failed";
inline constexpr const char* kActionStatusDenied = "action.status.denied";
inline constexpr const char* kActionDeniedDefault = "action.denied.default";
inline constexpr const char* kActionErrorMenuClosed = "action.error.menu_closed";
inline constexpr const char* kActionErrorNoTabs = "action.error.no_tabs";
inline constexpr const char* kActionErrorNoRows = "action.error.no_rows";
inline constexpr const char* kActionErrorUnavailable = "action.error.unavailable";

inline constexpr const char* kServiceMissingClipboard = "service.missing.clipboard";
inline constexpr const char* kServiceMissingClipboardRead = "service.missing.clipboard_read";
inline constexpr const char* kServiceMissingSettings = "service.missing.settings";
inline constexpr const char* kServiceMissingOpenLink = "service.missing.open_link";
inline constexpr const char* kServiceMissingLog = "service.missing.log";
inline constexpr const char* kServiceMissingGeneric = "service.missing.generic";

inline constexpr const char* kRosterTitle = "roster.title";
inline constexpr const char* kRosterTagHost = "roster.tag.host";
inline constexpr const char* kRosterTagReady = "roster.tag.ready";
inline constexpr const char* kRosterTagDown = "roster.tag.down";
inline constexpr const char* kRosterScore = "roster.score";
inline constexpr const char* kRosterPing = "roster.ping";

inline constexpr const char* kKeyboardActionShift = "keyboard.action.shift";
inline constexpr const char* kKeyboardActionShiftOn = "keyboard.action.shift_on";
inline constexpr const char* kKeyboardActionPage = "keyboard.action.page";
inline constexpr const char* kKeyboardActionShow = "keyboard.action.show";
inline constexpr const char* kKeyboardActionHide = "keyboard.action.hide";
inline constexpr const char* kKeyboardActionSpace = "keyboard.action.space";
inline constexpr const char* kKeyboardActionDelete = "keyboard.action.delete";
inline constexpr const char* kKeyboardActionDone = "keyboard.action.done";
inline constexpr const char* kKeyboardHint = "keyboard.hint";

inline constexpr const char* kServerErrorTaken = "server.error.taken";
inline constexpr const char* kServerErrorFull = "server.error.full";
inline constexpr const char* kServerErrorUnsupportedGame = "server.error.unsupported_game";
inline constexpr const char* kServerErrorRoomClosed = "server.error.room_closed";
inline constexpr const char* kServerErrorUpdateRequired = "server.error.update_required";
inline constexpr const char* kServerErrorInvalidName = "server.error.invalid_name";
inline constexpr const char* kServerErrorInvalidRoom = "server.error.invalid_room";
inline constexpr const char* kServerErrorBlockedName = "server.error.blocked_name";
inline constexpr const char* kServerErrorRateLimit = "server.error.rate_limit";
inline constexpr const char* kServerErrorNotFound = "server.error.not_found";
inline constexpr const char* kServerErrorRoomBusy = "server.error.room_busy";
inline constexpr const char* kServerErrorBadSignature = "server.error.bad_signature";
inline constexpr const char* kServerErrorWrongPassword = "server.error.wrong_password";
inline constexpr const char* kServerErrorFingerprintMismatch = "server.error.fingerprint_mismatch";
inline constexpr const char* kServerErrorTimeout = "server.error.timeout";
inline constexpr const char* kServerErrorOffline = "server.error.offline";
inline constexpr const char* kServerErrorBanned = "server.error.banned";
inline constexpr const char* kServerErrorKicked = "server.error.kicked";
inline constexpr const char* kServerErrorUnknown = "server.error.unknown";

inline constexpr const char* kRulesTitle = "rules.title";
inline constexpr const char* kRulesTabHowToPlay = "rules.tab.how_to_play";
inline constexpr const char* kRulesTabChanged = "rules.tab.changed";
inline constexpr const char* kRulesTabThisMode = "rules.tab.this_mode";
inline constexpr const char* kRulesTabEveryone = "rules.tab.everyone";
inline constexpr const char* kRulesAboutHowToPlay = "rules.about.how_to_play";
inline constexpr const char* kRulesAboutChanged = "rules.about.changed";
inline constexpr const char* kRulesAboutThisMode = "rules.about.this_mode";
inline constexpr const char* kRulesAboutEveryone = "rules.about.everyone";
inline constexpr const char* kRulesChangedNone = "rules.changed.none";
inline constexpr const char* kRulesThisModeNone = "rules.this_mode.none";
inline constexpr const char* kRulesEveryoneNone = "rules.everyone.none";
inline constexpr const char* kRulesHowToPlayNone = "rules.how_to_play.none";
inline constexpr const char* kRulesGroupHowToPlay = "rules.group.how_to_play";
inline constexpr const char* kRulesGroupChanged = "rules.group.changed";
inline constexpr const char* kRulesGroupGeneral = "rules.group.general";
inline constexpr const char* kRulesValueOn = "rules.value.on";
inline constexpr const char* kRulesValueOff = "rules.value.off";
inline constexpr const char* kRulesValueNone = "rules.value.none";
inline constexpr const char* kRulesDescNormal = "rules.desc.normal";
inline constexpr const char* kRulesDescNormalHelp = "rules.desc.normal_help";
inline constexpr const char* kRulesPopupTitle = "rules.popup.title";
inline constexpr const char* kRulesPopupMore = "rules.popup.more";
inline constexpr const char* kRulesPopupFooter = "rules.popup.footer";
inline constexpr const char* kRulesFooter = "rules.footer";

inline constexpr const char* kQmenuTitle = "qmenu.title";
inline constexpr const char* kQmenuTabRoom = "qmenu.tab.room";
inline constexpr const char* kQmenuTabInvite = "qmenu.tab.invite";
inline constexpr const char* kQmenuTabSettings = "qmenu.tab.settings";
inline constexpr const char* kQmenuTabHost = "qmenu.tab.host";
inline constexpr const char* kQmenuGroupRoom = "qmenu.group.room";
inline constexpr const char* kQmenuGroupSession = "qmenu.group.session";
inline constexpr const char* kQmenuGroupInvite = "qmenu.group.invite";
inline constexpr const char* kQmenuGroupSettings = "qmenu.group.settings";
inline constexpr const char* kQmenuGroupHost = "qmenu.group.host";
inline constexpr const char* kQmenuGroupPlayers = "qmenu.group.players";
inline constexpr const char* kQmenuRowPlayers = "qmenu.row.players";
inline constexpr const char* kQmenuRowPlayersDesc = "qmenu.row.players.desc";
inline constexpr const char* kQmenuRowRules = "qmenu.row.rules";
inline constexpr const char* kQmenuRowRulesDesc = "qmenu.row.rules.desc";
inline constexpr const char* kQmenuRowRulesChanged = "qmenu.row.rules.changed";
inline constexpr const char* kQmenuRowChat = "qmenu.row.chat";
inline constexpr const char* kQmenuRowChatDesc = "qmenu.row.chat.desc";
inline constexpr const char* kQmenuRowLeave = "qmenu.row.leave";
inline constexpr const char* kQmenuRowLeaveDesc = "qmenu.row.leave.desc";
inline constexpr const char* kQmenuRowCopyInvite = "qmenu.row.copy_invite";
inline constexpr const char* kQmenuRowCopyInviteDesc = "qmenu.row.copy_invite.desc";
inline constexpr const char* kQmenuRowCopyInviteNoPw = "qmenu.row.copy_invite_no_pw";
inline constexpr const char* kQmenuRowCopyInviteWithPw = "qmenu.row.copy_invite_with_pw";
inline constexpr const char* kQmenuRowCopyInviteWithPwDesc = "qmenu.row.copy_invite_with_pw.desc";
inline constexpr const char* kQmenuRowThemeSettings = "qmenu.row.theme_settings";
inline constexpr const char* kQmenuRowThemeSettingsDesc = "qmenu.row.theme_settings.desc";
inline constexpr const char* kQmenuRowUiSettings = "qmenu.row.ui_settings";
inline constexpr const char* kQmenuRowUiSettingsDesc = "qmenu.row.ui_settings.desc";
inline constexpr const char* kQmenuRowRulesPopup = "qmenu.row.rules_popup";
inline constexpr const char* kQmenuRowRulesPopupDesc = "qmenu.row.rules_popup.desc";
inline constexpr const char* kQmenuRowShowRulesAll = "qmenu.row.show_rules_all";
inline constexpr const char* kQmenuRowShowRulesAllDesc = "qmenu.row.show_rules_all.desc";
inline constexpr const char* kQmenuInviteCopiedNoPw = "qmenu.invite.copied_no_pw";
inline constexpr const char* kQmenuInviteCopiedWithPw = "qmenu.invite.copied_with_pw";
inline constexpr const char* kQmenuInviteCopyFailed = "qmenu.invite.copy_failed";
inline constexpr const char* kQmenuConfirmLeaveHostEnd = "qmenu.confirm.leave_host_end";
inline constexpr const char* kQmenuConfirmLeaveHostMigrate = "qmenu.confirm.leave_host_migrate";
inline constexpr const char* kQmenuConfirmLeaveGuest = "qmenu.confirm.leave_guest";
inline constexpr const char* kQmenuConfirmKick = "qmenu.confirm.kick";
inline constexpr const char* kQmenuConfirmBan = "qmenu.confirm.ban";
inline constexpr const char* kQmenuConfirmRisky = "qmenu.confirm.risky";
inline constexpr const char* kQmenuConfirmRiskyDefault = "qmenu.confirm.risky_default";
inline constexpr const char* kQmenuNoticeHostChanged = "qmenu.notice.host_changed";
inline constexpr const char* kQmenuNoticeRowGone = "qmenu.notice.row_gone";
inline constexpr const char* kQmenuNoticePlayerLeft = "qmenu.notice.player_left";
inline constexpr const char* kQmenuPlayersTitle = "qmenu.players.title";
inline constexpr const char* kQmenuPlayersEmpty = "qmenu.players.empty";
inline constexpr const char* kQmenuPlayersSubtitle = "qmenu.players.subtitle";
inline constexpr const char* kQmenuPlayersTagYou = "qmenu.players.tag_you";
inline constexpr const char* kQmenuPlayersTagMuted = "qmenu.players.tag_muted";
inline constexpr const char* kQmenuPlayersSelfStatus = "qmenu.players.self_status";
inline constexpr const char* kQmenuPlayersPingUnknown = "qmenu.players.ping_unknown";
inline constexpr const char* kQmenuPlayersHostMark = "qmenu.players.host_mark";
inline constexpr const char* kQmenuPlayersActionMute = "qmenu.players.action.mute";
inline constexpr const char* kQmenuPlayersActionMuteDesc = "qmenu.players.action.mute.desc";
inline constexpr const char* kQmenuPlayersActionUnmute = "qmenu.players.action.unmute";
inline constexpr const char* kQmenuPlayersActionUnmuteDesc = "qmenu.players.action.unmute.desc";
inline constexpr const char* kQmenuPlayersActionKick = "qmenu.players.action.kick";
inline constexpr const char* kQmenuPlayersActionKickDesc = "qmenu.players.action.kick.desc";
inline constexpr const char* kQmenuPlayersActionBan = "qmenu.players.action.ban";
inline constexpr const char* kQmenuPlayersActionBanDesc = "qmenu.players.action.ban.desc";
inline constexpr const char* kQmenuFooterTabs = "qmenu.footer.tabs";
inline constexpr const char* kQmenuFooterSub = "qmenu.footer.sub";
inline constexpr const char* kQmenuFooterConfirm = "qmenu.footer.confirm";
inline constexpr const char* kQmenuPopupToggledOn = "qmenu.popup.toggled_on";
inline constexpr const char* kQmenuPopupToggledOff = "qmenu.popup.toggled_off";
inline constexpr const char* kQmenuPlayerMuted = "qmenu.player.muted";
inline constexpr const char* kQmenuPlayerUnmuted = "qmenu.player.unmuted";
inline constexpr const char* kQmenuPlayerSelfActionDisabled = "qmenu.player.self_action_disabled";

inline constexpr const char* kWheelTitleDefault = "wheel.title.default";
inline constexpr const char* kWheelCenterCancel = "wheel.center.cancel";
inline constexpr const char* kWheelCenterMoveToPick = "wheel.center.move_to_pick";
inline constexpr const char* kWheelStatusEquipped = "wheel.status.equipped";
inline constexpr const char* kWheelStatusUnavailable = "wheel.status.unavailable";
inline constexpr const char* kWheelFooterHold = "wheel.footer.hold";
inline constexpr const char* kWheelFooterToggle = "wheel.footer.toggle";
inline constexpr const char* kWheelFooterDisabled = "wheel.footer.disabled";

inline constexpr const char* kTsetTitle = "tset.title";
inline constexpr const char* kTsetSubtitleMain = "tset.subtitle.main";
inline constexpr const char* kTsetFooterMain = "tset.footer.main";
inline constexpr const char* kTsetFooterEditor = "tset.footer.editor";
inline constexpr const char* kTsetFooterHex = "tset.footer.hex";
inline constexpr const char* kTsetFooterConfirm = "tset.footer.confirm";
inline constexpr const char* kTsetTabTheme = "tset.tab.theme";
inline constexpr const char* kTsetTabColors = "tset.tab.colors";
inline constexpr const char* kTsetTabFontSize = "tset.tab.font_size";
inline constexpr const char* kTsetTabManage = "tset.tab.manage";
inline constexpr const char* kTsetGroupPresets = "tset.group.presets";
inline constexpr const char* kTsetGroupColors = "tset.group.colors";
inline constexpr const char* kTsetGroupFontSize = "tset.group.font_size";
inline constexpr const char* kTsetGroupManage = "tset.group.manage";
inline constexpr const char* kTsetPresetGame = "tset.preset.game";
inline constexpr const char* kTsetPresetDefault = "tset.preset.default";
inline constexpr const char* kTsetPresetHighContrast = "tset.preset.high_contrast";
inline constexpr const char* kTsetValueActive = "tset.value.active";
inline constexpr const char* kTsetColorSurfacePanel = "tset.color.surface_panel";
inline constexpr const char* kTsetColorSurfaceCard = "tset.color.surface_card";
inline constexpr const char* kTsetColorTextPrimary = "tset.color.text_primary";
inline constexpr const char* kTsetColorTextSecondary = "tset.color.text_secondary";
inline constexpr const char* kTsetColorAccentLime = "tset.color.accent_lime";
inline constexpr const char* kTsetColorAccentRed = "tset.color.accent_red";
inline constexpr const char* kTsetColorAccentCyan = "tset.color.accent_cyan";
inline constexpr const char* kTsetColorAccentGold = "tset.color.accent_gold";
inline constexpr const char* kTsetColorBorderFocus = "tset.color.border_focus";
inline constexpr const char* kTsetRowPanelOpacity = "tset.row.panel_opacity";
inline constexpr const char* kTsetRowFontFamily = "tset.row.font_family";
inline constexpr const char* kTsetRowUiScale = "tset.row.ui_scale";
inline constexpr const char* kTsetRowTextSize = "tset.row.text_size";
inline constexpr const char* kTsetRowTextScale = "tset.row.text_scale";
inline constexpr const char* kTsetRowUppercase = "tset.row.uppercase_labels";
inline constexpr const char* kTsetRowExport = "tset.row.export";
inline constexpr const char* kTsetRowExportDesc = "tset.row.export.desc";
inline constexpr const char* kTsetRowImport = "tset.row.import";
inline constexpr const char* kTsetRowImportDesc = "tset.row.import.desc";
inline constexpr const char* kTsetRowResetGame = "tset.row.reset_game";
inline constexpr const char* kTsetRowResetDefault = "tset.row.reset_default";
inline constexpr const char* kTsetEditorRed = "tset.editor.red";
inline constexpr const char* kTsetEditorGreen = "tset.editor.green";
inline constexpr const char* kTsetEditorBlue = "tset.editor.blue";
inline constexpr const char* kTsetEditorAlpha = "tset.editor.alpha";
inline constexpr const char* kTsetEditorTypeHex = "tset.editor.type_hex";
inline constexpr const char* kTsetEditorContrast = "tset.editor.contrast";
inline constexpr const char* kTsetEditorUseNearest = "tset.editor.use_nearest";
inline constexpr const char* kTsetEditorResetColor = "tset.editor.reset_color";
inline constexpr const char* kTsetEditorApply = "tset.editor.apply";
inline constexpr const char* kTsetHexTitle = "tset.hex.title";
inline constexpr const char* kTsetHexSubtitle = "tset.hex.subtitle";
inline constexpr const char* kTsetHexPlaceholder = "tset.hex.placeholder";
inline constexpr const char* kTsetConfirmTitle = "tset.confirm.title";
inline constexpr const char* kTsetConfirmBanner = "tset.confirm.banner";
inline constexpr const char* kTsetConfirmKeep = "tset.confirm.keep";
inline constexpr const char* kTsetConfirmRevert = "tset.confirm.revert";
inline constexpr const char* kTsetPreviewTitle = "tset.preview.title";
inline constexpr const char* kTsetPreviewMessage = "tset.preview.message";
inline constexpr const char* kTsetPreviewCardTitle = "tset.preview.card_title";
inline constexpr const char* kTsetPreviewCardBody = "tset.preview.card_body";
inline constexpr const char* kTsetPreviewRowLabel = "tset.preview.row_label";
inline constexpr const char* kTsetPreviewFontSample = "tset.preview.font_sample";
inline constexpr const char* kTsetFontBundled = "tset.font.bundled";
inline constexpr const char* kTsetFontGame = "tset.font.game";
inline constexpr const char* kTsetFontInstalled = "tset.font.installed";
inline constexpr const char* kTsetContrastOk = "tset.contrast.ok";
inline constexpr const char* kTsetContrastWarn = "tset.contrast.warn";
inline constexpr const char* kTsetContrastAllOk = "tset.contrast.all_ok";
inline constexpr const char* kTsetContrastIssues = "tset.contrast.issues";
inline constexpr const char* kTsetNoticeSaved = "tset.notice.saved";
inline constexpr const char* kTsetNoticeResetOne = "tset.notice.reset_one";
inline constexpr const char* kTsetNoticeResetGame = "tset.notice.reset_game";
inline constexpr const char* kTsetNoticeResetDefault = "tset.notice.reset_default";
inline constexpr const char* kTsetNoticeResetSafe = "tset.notice.reset_safe";
inline constexpr const char* kTsetNoticeExported = "tset.notice.exported";
inline constexpr const char* kTsetNoticeExportFailed = "tset.notice.export_failed";
inline constexpr const char* kTsetNoticeImported = "tset.notice.imported";
inline constexpr const char* kTsetNoticeImportedNoFonts = "tset.notice.imported_no_fonts";
inline constexpr const char* kTsetNoticeImportFailed = "tset.notice.import_failed";
inline constexpr const char* kTsetNoticeInvalidHex = "tset.notice.invalid_hex";
inline constexpr const char* kTsetNoticeAdjusted = "tset.notice.adjusted";
inline constexpr const char* kTsetNoticeUnreadable = "tset.notice.unreadable";
inline constexpr const char* kTsetNoticeKept = "tset.notice.kept";
inline constexpr const char* kTsetNoticeReverted = "tset.notice.reverted";
inline constexpr const char* kTsetTabAccessibility = "tset.tab.accessibility";
inline constexpr const char* kTsetGroupAccessibility = "tset.group.accessibility";
inline constexpr const char* kTsetPresetColorblind = "tset.preset.colorblind_safe";

inline constexpr const char* kMenuDisabledBadge = "menu.disabled_badge";
inline constexpr const char* kQmenuConfirmHold = "qmenu.confirm.hold";
inline constexpr const char* kQmenuFooterHold = "qmenu.footer.hold";

inline constexpr const char* kA11ySep = "a11y.sep";
inline constexpr const char* kA11yStateConfirming = "a11y.state.confirming";
inline constexpr const char* kA11yStateRisky = "a11y.state.risky";
inline constexpr const char* kA11yStateUnavailable = "a11y.state.unavailable";
inline constexpr const char* kA11yPosition = "a11y.position";
inline constexpr const char* kA11yKindInfo = "a11y.kind.info";
inline constexpr const char* kA11yKindSuccess = "a11y.kind.success";
inline constexpr const char* kA11yKindAlert = "a11y.kind.alert";
inline constexpr const char* kA11yKindCelebrate = "a11y.kind.celebrate";
inline constexpr const char* kA11yKindChat = "a11y.kind.chat";
inline constexpr const char* kA11yKindWhisper = "a11y.kind.whisper";
inline constexpr const char* kA11yKindJoinLeave = "a11y.kind.join_leave";
inline constexpr const char* kA11yKindEvent = "a11y.kind.event";
inline constexpr const char* kA11yToastPlain = "a11y.toast.plain";
inline constexpr const char* kA11yToastSender = "a11y.toast.sender";
inline constexpr const char* kA11yRecentTitle = "a11y.recent.title";
inline constexpr const char* kA11yRecentSubtitle = "a11y.recent.subtitle";
inline constexpr const char* kA11yRecentEmpty = "a11y.recent.empty";
inline constexpr const char* kA11yRowReducedMotion = "a11y.row.reduced_motion";
inline constexpr const char* kA11yRowBoldText = "a11y.row.bold_text";
inline constexpr const char* kA11yRowMessageDuration = "a11y.row.message_duration";
inline constexpr const char* kA11yRowConfirmMode = "a11y.row.confirm_mode";
inline constexpr const char* kA11yRowOneHanded = "a11y.row.one_handed";
inline constexpr const char* kA11yMotionSystem = "a11y.motion.system";
inline constexpr const char* kA11yDurationSeconds = "a11y.duration.seconds";
inline constexpr const char* kA11yConfirmPressTwice = "a11y.confirm.press_twice";
inline constexpr const char* kA11yConfirmHold = "a11y.confirm.hold";
inline constexpr const char* kA11yHandStandard = "a11y.hand.standard";
inline constexpr const char* kA11yHandLeft = "a11y.hand.left";
inline constexpr const char* kA11yHandRight = "a11y.hand.right";
inline constexpr const char* kA11yHelpMove = "a11y.help.move";
inline constexpr const char* kA11yHelpPickBack = "a11y.help.pick_back";
inline constexpr const char* kA11yHelpTabsReset = "a11y.help.tabs_reset";
inline constexpr const char* kA11yHelpPanels = "a11y.help.panels";


inline constexpr const char* kLobbyJoinTitle = "lobby.join.title";
inline constexpr const char* kLobbyTabOnline = "lobby.tab.online";
inline constexpr const char* kLobbyTabLocal = "lobby.tab.local";
inline constexpr const char* kLobbyTabSaved = "lobby.tab.saved";
inline constexpr const char* kLobbyGroupFavorites = "lobby.group.favorites";
inline constexpr const char* kLobbyGroupRooms = "lobby.group.rooms";
inline constexpr const char* kLobbyGroupRecent = "lobby.group.recent";
inline constexpr const char* kLobbyGroupOptions = "lobby.group.options";
inline constexpr const char* kLobbyGroupDetails = "lobby.group.details";
inline constexpr const char* kLobbyGroupWarnings = "lobby.group.warnings";
inline constexpr const char* kLobbyGroupActions = "lobby.group.actions";
inline constexpr const char* kLobbyGroupServers = "lobby.group.servers";
inline constexpr const char* kLobbyGroupRecentServers = "lobby.group.recent_servers";
inline constexpr const char* kLobbyPingServer = "lobby.ping.server";
inline constexpr const char* kLobbyPingServerNone = "lobby.ping.server_none";
inline constexpr const char* kLobbyPingEst = "lobby.ping.est";
inline constexpr const char* kLobbyPingLan = "lobby.ping.lan";
inline constexpr const char* kLobbyPingUnavailable = "lobby.ping.unavailable";
inline constexpr const char* kLobbyPingMs = "lobby.ping.ms";
inline constexpr const char* kLobbyPingChecking = "lobby.ping.checking";
inline constexpr const char* kLobbyPingNoAnswer = "lobby.ping.no_answer";
inline constexpr const char* kLobbySubtitleJoin = "lobby.subtitle.join";
inline constexpr const char* kLobbySubtitleSearch = "lobby.subtitle.search";
inline constexpr const char* kLobbyRoomMeta = "lobby.room.meta";
inline constexpr const char* kLobbyRoomMetaNoWorld = "lobby.room.meta_no_world";
inline constexpr const char* kLobbyRoomMetaHost = "lobby.room.meta_host";
inline constexpr const char* kLobbyRoomFavPrefix = "lobby.room.fav_prefix";
inline constexpr const char* kLobbyRoomBadgeFull = "lobby.room.badge.full";
inline constexpr const char* kLobbyRoomBadgePass = "lobby.room.badge.pass";
inline constexpr const char* kLobbyRoomBadgeOtherVer = "lobby.room.badge.other_ver";
inline constexpr const char* kLobbyRoomBadgeNotListed = "lobby.room.badge.not_listed";
inline constexpr const char* kLobbyRoomBadgePing = "lobby.room.badge.ping";
inline constexpr const char* kLobbyRoomBadgeLanPing = "lobby.room.badge.lan_ping";
inline constexpr const char* kLobbyRoomPlayersCap = "lobby.room.players_cap";
inline constexpr const char* kLobbyRoomNotListedDesc = "lobby.room.not_listed_desc";
inline constexpr const char* kLobbyStateLoading = "lobby.state.loading";
inline constexpr const char* kLobbyStateEmptyOnline = "lobby.state.empty_online";
inline constexpr const char* kLobbyStateEmptyLocal = "lobby.state.empty_local";
inline constexpr const char* kLobbyStateEmptySaved = "lobby.state.empty_saved";
inline constexpr const char* kLobbyStateFilteredEmpty = "lobby.state.filtered_empty";
inline constexpr const char* kLobbyStateOffline = "lobby.state.offline";
inline constexpr const char* kLobbyStateSlow = "lobby.state.slow";
inline constexpr const char* kLobbyStateError = "lobby.state.error";
inline constexpr const char* kLobbyOptJoinByCode = "lobby.opt.join_by_code";
inline constexpr const char* kLobbyOptJoinByCodeDesc = "lobby.opt.join_by_code.desc";
inline constexpr const char* kLobbyOptSearch = "lobby.opt.search";
inline constexpr const char* kLobbyOptSearchClear = "lobby.opt.search_clear";
inline constexpr const char* kLobbyOptFilter = "lobby.opt.filter";
inline constexpr const char* kLobbyOptFilterAll = "lobby.opt.filter.all";
inline constexpr const char* kLobbyOptFilterHideFull = "lobby.opt.filter.hide_full";
inline constexpr const char* kLobbyOptFilterOpenNoPw = "lobby.opt.filter.open_no_pw";
inline constexpr const char* kLobbyOptSort = "lobby.opt.sort";
inline constexpr const char* kLobbyOptSortPlayers = "lobby.opt.sort.players";
inline constexpr const char* kLobbyOptSortName = "lobby.opt.sort.name";
inline constexpr const char* kLobbyOptSortPing = "lobby.opt.sort.ping";
inline constexpr const char* kLobbyOptRefresh = "lobby.opt.refresh";
inline constexpr const char* kLobbyOptServer = "lobby.opt.server";
inline constexpr const char* kLobbyOptServerDesc = "lobby.opt.server.desc";
inline constexpr const char* kLobbySearchTitle = "lobby.search.title";
inline constexpr const char* kLobbySearchSubtitle = "lobby.search.subtitle";
inline constexpr const char* kLobbySearchPlaceholder = "lobby.search.placeholder";
inline constexpr const char* kLobbyCodeTitle = "lobby.code.title";
inline constexpr const char* kLobbyCodeSubtitle = "lobby.code.subtitle";
inline constexpr const char* kLobbyCodeField = "lobby.code.field";
inline constexpr const char* kLobbyCodePlaceholder = "lobby.code.placeholder";
inline constexpr const char* kLobbyCodeClipboardOffer = "lobby.code.clipboard_offer";
inline constexpr const char* kLobbyCodeClipboardDesc = "lobby.code.clipboard_desc";
inline constexpr const char* kLobbyCodeSubmit = "lobby.code.submit";
inline constexpr const char* kLobbyCodeInvalid = "lobby.code.invalid";
inline constexpr const char* kLobbyCodeInvalidDetail = "lobby.code.invalid_detail";
inline constexpr const char* kLobbyDetailsTitle = "lobby.details.title";
inline constexpr const char* kLobbyDetailsSubtitle = "lobby.details.subtitle";
inline constexpr const char* kLobbyDetailsName = "lobby.details.name";
inline constexpr const char* kLobbyDetailsHost = "lobby.details.host";
inline constexpr const char* kLobbyDetailsMode = "lobby.details.mode";
inline constexpr const char* kLobbyDetailsWorld = "lobby.details.world";
inline constexpr const char* kLobbyDetailsPlayers = "lobby.details.players";
inline constexpr const char* kLobbyDetailsPing = "lobby.details.ping";
inline constexpr const char* kLobbyDetailsVersion = "lobby.details.version";
inline constexpr const char* kLobbyDetailsServer = "lobby.details.server";
inline constexpr const char* kLobbyDetailsPassword = "lobby.details.password";
inline constexpr const char* kLobbyDetailsPasswordRequired = "lobby.details.password_required";
inline constexpr const char* kLobbyDetailsPasswordIncluded = "lobby.details.password_included";
inline constexpr const char* kLobbyDetailsPasswordNone = "lobby.details.password_none";
inline constexpr const char* kLobbyDetailsFingerprint = "lobby.details.fingerprint";
inline constexpr const char* kLobbyDetailsFingerprintExpected = "lobby.details.fingerprint_expected";
inline constexpr const char* kLobbyDetailsFingerprintVerified = "lobby.details.fingerprint_verified";
inline constexpr const char* kLobbyDetailsFingerprintMismatch = "lobby.details.fingerprint_mismatch";
inline constexpr const char* kLobbyDetailsOtherServer = "lobby.details.other_server";
inline constexpr const char* kLobbyDetailsOtherGame = "lobby.details.other_game";
inline constexpr const char* kLobbyDetailsNotFound = "lobby.details.not_found";
inline constexpr const char* kLobbyDetailsNoAnswer = "lobby.details.no_answer";
inline constexpr const char* kLobbyDetailsSearching = "lobby.details.searching";
inline constexpr const char* kLobbyDetailsError = "lobby.details.error";
inline constexpr const char* kLobbyDetailsVerClientUpdate = "lobby.details.ver_client_update";
inline constexpr const char* kLobbyDetailsVerHostUpdate = "lobby.details.ver_host_update";
inline constexpr const char* kLobbyDetailsVerIncompatible = "lobby.details.ver_incompatible";
inline constexpr const char* kLobbyDetailsVerCompatible = "lobby.details.ver_compatible";
inline constexpr const char* kLobbyDetailsFullError = "lobby.details.full_error";
inline constexpr const char* kLobbyDetailsJoin = "lobby.details.join";
inline constexpr const char* kLobbyDetailsJoinAnyway = "lobby.details.join_anyway";
inline constexpr const char* kLobbyDetailsEnterPassword = "lobby.details.enter_password";
inline constexpr const char* kLobbyDetailsBack = "lobby.details.back";
inline constexpr const char* kLobbyDetailsAddFav = "lobby.details.add_fav";
inline constexpr const char* kLobbyDetailsRemoveFav = "lobby.details.remove_fav";
inline constexpr const char* kLobbyDetailsUnknownValue = "lobby.details.unknown_value";
inline constexpr const char* kLobbyPwTitle = "lobby.pw.title";
inline constexpr const char* kLobbyPwSubtitle = "lobby.pw.subtitle";
inline constexpr const char* kLobbyPwField = "lobby.pw.field";
inline constexpr const char* kLobbyPwPlaceholder = "lobby.pw.placeholder";
inline constexpr const char* kLobbyPwSubmit = "lobby.pw.submit";
inline constexpr const char* kLobbyPwWrong = "lobby.pw.wrong";
inline constexpr const char* kLobbySrvTitle = "lobby.srv.title";
inline constexpr const char* kLobbySrvSubtitle = "lobby.srv.subtitle";
inline constexpr const char* kLobbySrvActive = "lobby.srv.active";
inline constexpr const char* kLobbySrvDefaultTag = "lobby.srv.default_tag";
inline constexpr const char* kLobbySrvCustom = "lobby.srv.custom";
inline constexpr const char* kLobbySrvCustomDesc = "lobby.srv.custom.desc";
inline constexpr const char* kLobbySrvPingAll = "lobby.srv.ping_all";
inline constexpr const char* kLobbySrvInputTitle = "lobby.srv.input_title";
inline constexpr const char* kLobbySrvInputSubtitle = "lobby.srv.input_subtitle";
inline constexpr const char* kLobbySrvInputPlaceholder = "lobby.srv.input_placeholder";
inline constexpr const char* kLobbySrvInvalid = "lobby.srv.invalid";
inline constexpr const char* kLobbySrvSelected = "lobby.srv.selected";
inline constexpr const char* kLobbySrvRoomsCount = "lobby.srv.rooms_count";
inline constexpr const char* kLobbyDiscardTitle = "lobby.discard.title";
inline constexpr const char* kLobbyDiscardSubtitle = "lobby.discard.subtitle";
inline constexpr const char* kLobbyDiscardKeep = "lobby.discard.keep";
inline constexpr const char* kLobbyDiscardConfirm = "lobby.discard.confirm";
inline constexpr const char* kLobbyNoticeFavAdded = "lobby.notice.fav_added";
inline constexpr const char* kLobbyNoticeFavRemoved = "lobby.notice.fav_removed";
inline constexpr const char* kLobbyNoticeRefreshed = "lobby.notice.refreshed";
inline constexpr const char* kLobbyNoticeJoining = "lobby.notice.joining";
inline constexpr const char* kLobbyFooterJoin = "lobby.footer.join";
inline constexpr const char* kLobbyFooterJoinOpt = "lobby.footer.join_opt";
inline constexpr const char* kLobbyFooterSub = "lobby.footer.sub";
inline constexpr const char* kLobbyFooterInput = "lobby.footer.input";
inline constexpr const char* kLobbyFooterInputKb = "lobby.footer.input_kb";
inline constexpr const char* kLobbyFooterDiscard = "lobby.footer.discard";

inline constexpr const char* kLobbyRoomLabelModeWorld = "lobby.room.label_mode_world";
inline constexpr const char* kLobbyRoomLabelMode = "lobby.room.label_mode";
inline constexpr const char* kLobbyRoomPlayersAndPing = "lobby.room.players_and_ping";
inline constexpr const char* kLobbyRoomPlayersAndLanPing = "lobby.room.players_and_lan_ping";


inline constexpr const char* kHostQuickTitle = "host.quick.title";
inline constexpr const char* kHostQuickSubtitle = "host.quick.subtitle";
inline constexpr const char* kHostAdvTitle = "host.adv.title";
inline constexpr const char* kHostAdvSubtitle = "host.adv.subtitle";
inline constexpr const char* kHostModesTitle = "host.modes.title";
inline constexpr const char* kHostModesSubtitle = "host.modes.subtitle";
inline constexpr const char* kHostWorldsTitle = "host.worlds.title";
inline constexpr const char* kHostWorldsSubtitle = "host.worlds.subtitle";
inline constexpr const char* kHostRulesTitle = "host.rules.title";
inline constexpr const char* kHostRulesSubtitle = "host.rules.subtitle";
inline constexpr const char* kHostRulesEmpty = "host.rules.empty";
inline constexpr const char* kHostRulesActiveCount = "host.rules.active_count";
inline constexpr const char* kHostRulesChangedCount = "host.rules.changed_count";
inline constexpr const char* kHostRulesRestored = "host.rules.restored";
inline constexpr const char* kHostRuleTextTitle = "host.rule_text.title";
inline constexpr const char* kHostRuleTextSubtitle = "host.rule_text.subtitle";
inline constexpr const char* kHostRuleInvalid = "host.rule.invalid";
inline constexpr const char* kHostSlotsTitle = "host.slots.title";
inline constexpr const char* kHostSlotsSubtitle = "host.slots.subtitle";
inline constexpr const char* kHostSlotsEmptyList = "host.slots.empty_list";
inline constexpr const char* kHostSlotsEmpty = "host.slots.empty";
inline constexpr const char* kHostSlotsReady = "host.slots.ready";
inline constexpr const char* kHostSlotsConfirmClear = "host.slots.confirm_clear";
inline constexpr const char* kHostSlotsCleared = "host.slots.cleared";
inline constexpr const char* kHostSlotsNoneSelected = "host.slots.none_selected";
inline constexpr const char* kHostGroupSetup = "host.group.setup";
inline constexpr const char* kHostGroupRoom = "host.group.room";
inline constexpr const char* kHostGroupActions = "host.group.actions";
inline constexpr const char* kHostGroupGeneral = "host.group.general";
inline constexpr const char* kHostRowMode = "host.row.mode";
inline constexpr const char* kHostRowWorld = "host.row.world";
inline constexpr const char* kHostRowRules = "host.row.rules";
inline constexpr const char* kHostRowSaveSlot = "host.row.save_slot";
inline constexpr const char* kHostRowRoomName = "host.row.room_name";
inline constexpr const char* kHostRowRoomNameDefault = "host.row.room_name_default";
inline constexpr const char* kHostRowVisibility = "host.row.visibility";
inline constexpr const char* kHostRowRoomCode = "host.row.room_code";
inline constexpr const char* kHostRowRoomCodeAuto = "host.row.room_code_auto";
inline constexpr const char* kHostRowPassword = "host.row.password";
inline constexpr const char* kHostRowPasswordSet = "host.row.password_set";
inline constexpr const char* kHostRowPasswordNone = "host.row.password_none";
inline constexpr const char* kHostRowPasswordDesc = "host.row.password.desc";
inline constexpr const char* kHostRowStart = "host.row.start";
inline constexpr const char* kHostRowAllSettings = "host.row.all_settings";
inline constexpr const char* kHostVisPublic = "host.vis.public";
inline constexpr const char* kHostVisUnlisted = "host.vis.unlisted";
inline constexpr const char* kHostVisLocal = "host.vis.local";
inline constexpr const char* kHostNameInputTitle = "host.name.title";
inline constexpr const char* kHostNameInputSubtitle = "host.name.subtitle";
inline constexpr const char* kHostNameInputPlaceholder = "host.name.placeholder";
inline constexpr const char* kHostNameSubmit = "host.name.submit";
inline constexpr const char* kHostCodeTitle = "host.code.title";
inline constexpr const char* kHostCodeSubtitle = "host.code.subtitle";
inline constexpr const char* kHostCodePlaceholder = "host.code.placeholder";
inline constexpr const char* kHostCodeRandom = "host.code.random";
inline constexpr const char* kHostCodeSubmit = "host.code.submit";
inline constexpr const char* kHostCodeErrTooShort = "host.code.err_short";
inline constexpr const char* kHostCodeErrTooLong = "host.code.err_long";
inline constexpr const char* kHostCodeErrChars = "host.code.err_chars";
inline constexpr const char* kHostCodeErrLeadingDash = "host.code.err_dash";
inline constexpr const char* kHostCodeErrAllDigits = "host.code.err_digits";
inline constexpr const char* kHostCodeErrReserved = "host.code.err_reserved";
inline constexpr const char* kHostCodeErrBlocked = "host.code.err_blocked";
inline constexpr const char* kHostCodeErrTaken = "host.code.err_taken";
inline constexpr const char* kHostPwTitle = "host.pw.title";
inline constexpr const char* kHostPwSubtitle = "host.pw.subtitle";
inline constexpr const char* kHostPwPlaceholder = "host.pw.placeholder";
inline constexpr const char* kHostPwSubmit = "host.pw.submit";
inline constexpr const char* kHostPwCleared = "host.pw.cleared";
inline constexpr const char* kHostNoticeStarted = "host.notice.started";
inline constexpr const char* kHostNoticeCodeRandom = "host.notice.code_random";
inline constexpr const char* kHostNoticeCodeCleared = "host.notice.code_cleared";
inline constexpr const char* kHostToggleOn = "host.toggle.on";
inline constexpr const char* kHostToggleOff = "host.toggle.off";
inline constexpr const char* kHostFooterMain = "host.footer.main";
inline constexpr const char* kHostFooterRules = "host.footer.rules";
inline constexpr const char* kHostFooterSlots = "host.footer.slots";
inline constexpr const char* kHostFooterSub = "host.footer.sub";
inline constexpr const char* kHostFooterInput = "host.footer.input";
inline constexpr const char* kHostFooterInputKb = "host.footer.input_kb";
inline constexpr const char* kHostValueUnknown = "host.value.unknown";
inline constexpr const char* kProfileTitle = "profile.title";
inline constexpr const char* kProfileSubtitle = "profile.subtitle";
inline constexpr const char* kProfileGroupIdentity = "profile.group.identity";
inline constexpr const char* kProfileGroupNetwork = "profile.group.network";
inline constexpr const char* kProfileRowName = "profile.row.name";
inline constexpr const char* kProfileRowCharacter = "profile.row.character";
inline constexpr const char* kProfileRowServer = "profile.row.server";
inline constexpr const char* kProfileRowServerDesc = "profile.row.server.desc";
inline constexpr const char* kProfileNameTitle = "profile.name.title";
inline constexpr const char* kProfileNameSubtitle = "profile.name.subtitle";
inline constexpr const char* kProfileNamePlaceholder = "profile.name.placeholder";
inline constexpr const char* kProfileNameSubmit = "profile.name.submit";
inline constexpr const char* kProfileNameSaved = "profile.name.saved";
inline constexpr const char* kProfileNameErrEmpty = "profile.name.err_empty";
inline constexpr const char* kProfileNameErrTooLong = "profile.name.err_long";
inline constexpr const char* kProfileNameErrChars = "profile.name.err_chars";
inline constexpr const char* kProfileNameErrBlocked = "profile.name.err_blocked";
inline constexpr const char* kProfileDefaultName = "profile.default_name";
inline constexpr const char* kCharsTitle = "chars.title";
inline constexpr const char* kCharsSubtitle = "chars.subtitle";
inline constexpr const char* kCharsSubtitleSearch = "chars.subtitle_search";
inline constexpr const char* kCharsSearchPlaceholder = "chars.search.placeholder";
inline constexpr const char* kCharsGroupRecent = "chars.group.recent";
inline constexpr const char* kCharsGroupAll = "chars.group.all";
inline constexpr const char* kCharsEmpty = "chars.empty";
inline constexpr const char* kCharsActive = "chars.active";
inline constexpr const char* kCharsNoticeRandom = "chars.notice.random";
inline constexpr const char* kCharsFooter = "chars.footer";

} // namespace str_id

struct StringEntry {
    std::string text;
    std::vector<std::string> keywords;
    std::string comment;
};

struct StringDiagnostic {
    std::string key;
    std::string message;
};

struct StringLoadResult {
    bool ok = false;
    std::string locale;
    std::size_t loaded_count = 0u;
    std::vector<StringDiagnostic> diagnostics;
};

struct StringArg {
    std::string_view name;
    std::string_view value;
};

enum class PluralCategory : std::uint8_t {
    Zero = 0,
    One,
    Few,
    Many,
    Other,
};

// Normalizes POSIX or BCP 47 locale tags (e.g. "de_AT.UTF-8" -> "de-AT").
// Returns "en" for empty, "C", "POSIX", or invalid tags.
std::string normalize_bcp47_locale(std::string_view raw);

// Returns fallback chain from most specific to "en" (e.g. ["de-AT", "de", "en"]).
std::vector<std::string> locale_fallback_chain(std::string_view locale);

// Detects system locale from env_override (when non-empty), LC_ALL, LC_MESSAGES, LANG,
// or std::locale("").name(), normalized to BCP 47 with "en" fallback.
std::string detect_system_locale(std::string_view env_override = {});

// CLDR-style cardinal plural category for supported languages (handles INT64_MIN safely).
PluralCategory plural_category_for_locale(std::string_view locale, std::int64_t count) noexcept;

// Returns lowercase plural suffix ("zero", "one", "few", "many", "other").
const char* plural_category_suffix(PluralCategory category) noexcept;

// UTF-8 aware casing helper used when theme.typography.uppercase_labels is enabled.
// Returns text unchanged when uppercase is false.
std::string apply_text_case(std::string_view text, bool uppercase);

// Single-pass, non-recursive "{name}" replacement. Unknown placeholders are kept verbatim.
std::string format_named_template(std::string_view tmpl, std::initializer_list<StringArg> args);

// Maps a psynet-server or client error code (or raw "PSYRELAY1|CODE|..." line) to a string ID.
const char* server_error_string_id(std::string_view error_code) noexcept;

// Maps structured message and status enums to their string IDs.
const char* message_kind_string_id(MessageKind kind) noexcept;
const char* status_state_string_id(StatusState state) noexcept;

class StringCatalog {
public:
    StringCatalog();

    static StringCatalog with_system_locale(std::string_view env_override = {});

    // Validates and loads a catalog JSON document matching schemas/strings.schema.json.
    // Game overrides take precedence over built-in entries for the same locale and ID.
    StringLoadResult load_locale_json(const std::string& json, bool is_game_override = true);
    StringLoadResult load_locale_file(const std::string& path, bool is_game_override = true);

    // Sets a single entry in the given locale (treated as a game override).
    // Returns false if locale or id fails schema validation or text is empty.
    bool set_string(std::string_view locale, std::string_view id, std::string text);

    // Switches active locale immediately without restart (normalized to BCP 47).
    void set_locale(std::string_view bcp47_locale);
    const std::string& locale() const noexcept { return active_locale_; }

    std::vector<std::string> available_locales() const;

    bool has(std::string_view id) const;
    const StringEntry* find_entry(std::string_view id) const;
    std::string get(std::string_view id) const;

    std::string format(std::string_view id, std::initializer_list<StringArg> args) const;
    std::string format_plural(std::string_view base_id, std::int64_t count,
                              std::initializer_list<StringArg> extra_args = {}) const;

    // Translates a server/connection error code into a user-facing message.
    // Unknown codes use server.error.unknown with a sanitized code token, never raw English prose.
    std::string server_error_text(std::string_view error_code) const;

private:
    using LocaleTable = std::map<std::string, StringEntry, std::less<>>;

    const StringEntry* lookup_in_chain(const std::vector<std::string>& chain, std::string_view id) const;
    std::string format_with_args(std::string_view tmpl, const std::vector<StringArg>& args) const;

    std::string active_locale_ = "en";
    std::map<std::string, LocaleTable, std::less<>> base_locales_;
    std::map<std::string, LocaleTable, std::less<>> override_locales_;
};

// Shared read-only English catalog used when callers pass no custom StringCatalog.
const StringCatalog& default_english_catalog();

std::string status_state_text(StatusState state, const StringCatalog& strings);
std::string format_hud_message(const HudToast& toast, const StringCatalog& strings, bool uppercase_tag = false);

} // namespace psynet_ui
