// Deterministic and timed fuzz harness covering all untrusted psynet-ui parsers:
// text sanitizer, bug-report redactor, invite parser, theme JSON, overlay manifest JSON,
// and provisional session/status JSON files.

#include "psynet_ui/font.h"
#include "psynet_ui/manifest.h"
#include "psynet_ui/session_files.h"
#include "psynet_ui/strings.h"
#include "psynet_ui/theme.h"
#include "psynet_ui/untrusted.h"

#include <chrono>
#include <cstdint>
#include <cstdlib>
#include <iostream>
#include <string>
#include <vector>

using namespace psynet_ui;

namespace {

struct Rng {
    std::uint64_t state = 0x9E3779B97F4A7C15ULL;

    std::uint64_t next() noexcept {
        std::uint64_t x = state;
        x ^= x << 13u;
        x ^= x >> 7u;
        x ^= x << 17u;
        state = x;
        return x;
    }

    std::size_t range(std::size_t n) noexcept {
        return n == 0u ? 0u : static_cast<std::size_t>(next() % n);
    }
};

std::string mutate_seed(Rng& rng, const std::vector<std::string>& seeds) {
    std::string s = seeds[rng.range(seeds.size())];
    const std::size_t ops = 1u + rng.range(8u);
    for (std::size_t i = 0u; i < ops; ++i) {
        const std::size_t op = rng.range(5u);
        if (op == 0u && !s.empty()) {
            const std::size_t idx = rng.range(s.size());
            s[idx] = static_cast<char>(rng.next() & 0xFFu);
        } else if (op == 1u && s.size() < 4096u) {
            const std::size_t idx = rng.range(s.size() + 1u);
            s.insert(idx, 1u, static_cast<char>(rng.next() & 0xFFu));
        } else if (op == 2u && !s.empty()) {
            const std::size_t idx = rng.range(s.size());
            s.erase(idx, 1u);
        } else if (op == 3u && s.size() < 2048u) {
            static constexpr const char* kSnippets[] = {
                "\xE2\x80\xAE", "\xE2\x80\x8B", "\xCC\x81", "\x80", "\xC0\xAF", "\r\n",
                "\"password\":\"CANARY\"", "://", "@127.0.0.1:7777", "{pick}", "{{{{", "]]]]",
            };
            s.insert(rng.range(s.size() + 1u), kSnippets[rng.range(sizeof(kSnippets) / sizeof(kSnippets[0]))]);
        } else if (!s.empty()) {
            const std::size_t cut = rng.range(s.size());
            s.resize(cut);
        }
    }
    return s;
}

bool check_sanitized_invariants(const std::string& out, std::size_t max_cps, bool strip_zw) {
    std::size_t pos = 0u;
    std::size_t cps = 0u;
    int comb = 0;
    while (pos < out.size()) {
        const Utf8Step st = decode_utf8_next(out, pos);
        if (!st.valid || st.next <= pos) return false;
        pos = st.next;
        ++cps;
        if (st.codepoint == '\n' || st.codepoint == '\r') return false;
        if (st.codepoint < 0x20u || (st.codepoint >= 0x7Fu && st.codepoint <= 0x9Fu)) return false;
        if (is_bidi_control(st.codepoint)) return false;
        if (strip_zw && is_zero_width_or_invisible(st.codepoint)) return false;
        if (is_combining_mark(st.codepoint)) {
            ++comb;
            if (comb > 2) return false;
        } else {
            comb = 0;
        }
    }
    return cps <= max_cps;
}

} // namespace

int main(int argc, char** argv) {
    std::size_t max_iters = 0u;
    int duration_sec = 0;
    std::uint64_t seed = 0x51A7C0DECAFEBABEULL;

    for (int i = 1; i < argc; ++i) {
        const std::string arg = argv[i];
        if (arg == "--iterations" && i + 1 < argc) {
            max_iters = static_cast<std::size_t>(std::strtoull(argv[++i], nullptr, 10));
        } else if (arg == "--duration-sec" && i + 1 < argc) {
            duration_sec = std::atoi(argv[++i]);
        } else if (arg == "--seed" && i + 1 < argc) {
            seed = static_cast<std::uint64_t>(std::strtoull(argv[++i], nullptr, 10));
        }
    }
    if (max_iters == 0u && duration_sec <= 0) {
        max_iters = 1000u;
    }

    const std::vector<std::string> text_seeds = {
        "Hello", "Zo\xC3\xAB", "{pick}", "A\xCC\x81\xCC\x81\xCC\x81\xCC\x81",
        "pw=CANARY_SECRET /password CANARY_SECRET ROOM: SKY-482 203.0.113.9:7777",
        "{player} joined {other}", "de_AT.UTF-8", "PSYRELAY1|RATE_LIMIT|extra",
    };
    const std::vector<std::string> invite_seeds = {
        "SKY-482", "SKY-482@play.example.org:7777", "skyline://host:9000/CODE#FP", "[::1]:7777",
    };
    const std::vector<std::string> json_seeds = {
        "{\"schemaVersion\":1,\"name\":\"T\",\"colors\":{\"accent.lime\":\"#A6FF4DFF\"}}",
        "{\"schemaVersion\":1,\"gameId\":\"demo\",\"displayName\":\"Demo\",\"protocolVersion\":1}",
        "{\"schemaVersion\":1,\"gameId\":\"demo\",\"protocolVersion\":1,\"action\":\"host\",\"createdAtUnix\":10}",
        "{\"schemaVersion\":1,\"gameId\":\"demo\",\"state\":\"connected\",\"players\":1,\"maxPlayers\":4}",
        "{\"schemaVersion\":1,\"locale\":\"de\",\"strings\":{\"menu.title.default\":\"Schnellmenue\"}}",
    };

    RedactionContext rctx;
    rctx.passwords = {"CANARY_SECRET"};

    Rng rng{seed ? seed : 1ULL};
    const auto start = std::chrono::steady_clock::now();
    std::size_t iters = 0u;
    const StringCatalog& en = default_english_catalog();

    while (true) {
        if (max_iters > 0u && iters >= max_iters) break;
        if (duration_sec > 0) {
            const auto elapsed = std::chrono::duration_cast<std::chrono::seconds>(
                std::chrono::steady_clock::now() - start);
            if (elapsed.count() >= duration_sec) break;
        }

        const std::string t = mutate_seed(rng, text_seeds);
        const std::string pn = sanitize_player_name(t);
        if (!check_sanitized_invariants(pn, 32u, true)) {
            std::cerr << "FAIL sanitize_player_name invariant at iter " << iters << "\n";
            return 1;
        }
        const std::string msg = sanitize_untrusted_message(t);
        if (!check_sanitized_invariants(msg, 256u, false)) {
            std::cerr << "FAIL sanitize_untrusted_message invariant at iter " << iters << "\n";
            return 1;
        }
        const std::string scrubbed = redact_for_bug_report(t + " CANARY_SECRET", rctx);
        if (scrubbed.find("CANARY_SECRET") != std::string::npos) {
            std::cerr << "FAIL redact_for_bug_report leaked canary at iter " << iters << "\n";
            return 1;
        }

        (void)normalize_bcp47_locale(t);
        (void)apply_text_case(t, true);
        (void)format_named_template(t, {{"player", "{other}"}, {"other", "X"}});
        (void)en.server_error_text(t);

        const std::string inv = mutate_seed(rng, invite_seeds);
        (void)parse_invite(inv);

        const std::string j = mutate_seed(rng, json_seeds);
        (void)resolve_theme(j, "");
        (void)parse_overlay_manifest_json(j);
        (void)parse_session_request_json(j, 100);
        SessionStatusFile sf;
        std::vector<ConfigDiagnostic> diags;
        (void)parse_session_status_json(j, sf, diags);
        StringCatalog tmp_cat;
        (void)tmp_cat.load_locale_json(j);

        ++iters;
    }

    std::cout << "fuzz_parsers completed " << iters << " iterations cleanly\n";
    return 0;
}
