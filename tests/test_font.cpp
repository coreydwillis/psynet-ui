#include "check.h"

#include "psynet_ui/font.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <limits>
#include <string>
#include <vector>

using namespace psynet_ui;

namespace {

std::string font_dir() {
    return std::string(PSYNET_UI_SOURCE_DIR) + "/third_party/fonts";
}

std::vector<std::uint8_t> read_binary(const std::string& path) {
    std::ifstream in(path, std::ios::binary | std::ios::ate);
    if (!in) return {};
    const std::streamoff pos = in.tellg();
    if (pos <= 0) return {};
    const auto max_bytes = static_cast<std::uintmax_t>(std::numeric_limits<std::streamsize>::max());
    if (static_cast<std::uintmax_t>(pos) > max_bytes) return {};
    in.seekg(0, std::ios::beg);
    const auto byte_count = static_cast<std::size_t>(pos);
    std::vector<std::uint8_t> buf(byte_count);
    in.read(reinterpret_cast<char*>(buf.data()), static_cast<std::streamsize>(byte_count));
    return buf;
}

std::vector<std::uint8_t> extract_glyph_bitmap(const FontAtlas& atlas, const GlyphQuad& g) {
    std::vector<std::uint8_t> out(static_cast<std::size_t>(g.width) * static_cast<std::size_t>(g.height), 0u);
    const auto& px = atlas.atlas_pixels();
    const int aw = atlas.atlas_width();
    for (int y = 0; y < g.height; ++y) {
        for (int x = 0; x < g.width; ++x) {
            out[static_cast<std::size_t>(y) * static_cast<std::size_t>(g.width) + static_cast<std::size_t>(x)] =
                px[static_cast<std::size_t>(g.atlas_y + y) * static_cast<std::size_t>(aw) +
                   static_cast<std::size_t>(g.atlas_x + x)];
        }
    }
    return out;
}

void ensure_test_fonts_loaded(FontAtlas& atlas) {
    if (!has_bundled_font()) {
        const std::string dir = font_dir();
        atlas.add_trusted_game_dir(dir);
        CHECK(atlas.add_font_file("Liberation Mono", FontWeight::Regular, dir + "/LiberationMono-Regular.ttf",
                                  FontSource::GameAsset, FontTier::BundledFont)
                  .ok);
        CHECK(atlas.add_font_file("Liberation Mono", FontWeight::Bold, dir + "/LiberationMono-Bold.ttf",
                                  FontSource::GameAsset, FontTier::BundledFont)
                  .ok);
    }
}

void test_utf8_decoding_and_fuzz() {
    // Valid 1, 2, 3, and 4 byte codepoints.
    const std::string sample = "A\xC3\xAB\xC5\x81\xE2\x82\xAC\xF0\x9F\x98\x80";
    const auto cps = decode_utf8_codepoints(sample);
    CHECK(cps.size() == 5u);
    CHECK(cps[0] == 'A');
    CHECK(cps[1] == 0x00EBu); // e with diaeresis
    CHECK(cps[2] == 0x0141u); // L with stroke
    CHECK(cps[3] == 0x20ACu); // Euro sign
    CHECK(cps[4] == 0x1F600u);

    // Overlong 2-byte '/', surrogate U+D800, > U+10FFFF, stray continuation, truncated lead.
    const std::string bad_overlong("\xC0\xAF", 2);
    CHECK(!decode_utf8_next(bad_overlong, 0u).valid);
    CHECK(decode_utf8_next(bad_overlong, 0u).codepoint == kReplacementCodepoint);

    const std::string bad_surrogate("\xED\xA0\x80", 3);
    CHECK(!decode_utf8_next(bad_surrogate, 0u).valid);

    const std::string bad_above_max("\xF4\x90\x80\x80", 4);
    CHECK(!decode_utf8_next(bad_above_max, 0u).valid);

    const std::string bad_cont("\x80", 1);
    CHECK(!decode_utf8_next(bad_cont, 0u).valid);

    const std::string bad_trunc("\xE2\x82", 2);
    CHECK(!decode_utf8_next(bad_trunc, 0u).valid);

    // sanitize_utf8 replaces invalid bytes cleanly with U+FFFD.
    const std::string cleaned = sanitize_utf8(std::string("ok") + bad_cont + "!");
    const auto clean_cps = decode_utf8_codepoints(cleaned);
    CHECK(clean_cps.size() == 4u);
    CHECK(clean_cps[2] == kReplacementCodepoint);

    // Whole-codepoint navigation and editing.
    const std::string name = "Zo\xC3\xAB"; // "Zoe" with diaeresis
    CHECK(utf8_prev_boundary(name, name.size()) == 2u);
    CHECK(utf8_next_boundary(name, 2u) == 4u);
    CHECK(utf8_pop_codepoint(name) == "Zo");
    CHECK(utf8_truncate_codepoints(name, 3u) == name);
    CHECK(utf8_truncate_codepoints(name, 2u) == "Zo");

    // Deterministic PRNG fuzz: 500 random byte buffers never crash or hang and sanitize to valid UTF-8.
    std::uint32_t seed = 0x12345678u;
    auto next_byte = [&]() -> char {
        seed = seed * 1664525u + 1013904223u;
        return static_cast<char>((seed >> 24u) & 0xFFu);
    };
    for (int trial = 0; trial < 500; ++trial) {
        const std::size_t len = static_cast<std::size_t>(trial % 64);
        std::string raw;
        raw.reserve(len);
        for (std::size_t i = 0u; i < len; ++i) {
            raw.push_back(next_byte());
        }
        std::size_t pos = 0u;
        std::size_t steps = 0u;
        while (pos < raw.size()) {
            const Utf8Step st = decode_utf8_next(raw, pos);
            CHECK(st.next > pos);
            pos = st.next;
            ++steps;
            CHECK(steps <= raw.size());
        }
        const std::string sanitized = sanitize_utf8(raw);
        pos = 0u;
        while (pos < sanitized.size()) {
            const Utf8Step st = decode_utf8_next(sanitized, pos);
            CHECK(st.valid);
            CHECK(st.next > pos);
            pos = st.next;
        }
    }
}

void test_bundled_coverage_case_and_weight() {
    FontAtlas atlas;
    ensure_test_fonts_loaded(atlas);

    // Acceptance-criteria names: Zoe, Jurgen, Lukasz, Dmitry, and Greek.
    const std::string required = "Zo\xC3\xAB J\xC3\xBCrgen \xC5\x81ukasz \xD0\x94\xD0\xBC\xD0\xB8\xD1\x82\xD1\x80\xD0\xB8\xD0\xB9 \xCE\xA9\xCE\xB1\xCE\xB2\xCE\xB3";
    for (std::uint32_t cp : decode_utf8_codepoints(required)) {
        if (cp == ' ') continue;
        CHECK(atlas.has_glyph(cp, FontWeight::Regular));
        CHECK(atlas.has_glyph(cp, FontWeight::Bold));
        const GlyphQuad g = atlas.get_glyph(cp, 16, FontWeight::Regular);
        CHECK(g.tier == FontTier::BundledFont);
        CHECK(g.width > 0 && g.height > 0);
    }

    // Lowercase and uppercase look distinct.
    const GlyphQuad lower_a = atlas.get_glyph('a', 18, FontWeight::Regular);
    const GlyphQuad upper_a = atlas.get_glyph('A', 18, FontWeight::Regular);
    CHECK(lower_a.height != upper_a.height || extract_glyph_bitmap(atlas, lower_a) != extract_glyph_bitmap(atlas, upper_a));

    const GlyphQuad lower_z = atlas.get_glyph('z', 18, FontWeight::Regular);
    const GlyphQuad upper_z = atlas.get_glyph('Z', 18, FontWeight::Regular);
    CHECK(lower_z.height != upper_z.height || extract_glyph_bitmap(atlas, lower_z) != extract_glyph_bitmap(atlas, upper_z));

    // Regular and bold bitmaps differ.
    const GlyphQuad reg_h = atlas.get_glyph('H', 20, FontWeight::Regular);
    const GlyphQuad bold_h = atlas.get_glyph('H', 20, FontWeight::Bold);
    CHECK(extract_glyph_bitmap(atlas, reg_h) != extract_glyph_bitmap(atlas, bold_h));

    // Real pixel-size rasterization scales dimensions cleanly.
    const GlyphQuad h12 = atlas.get_glyph('H', 12, FontWeight::Regular);
    const GlyphQuad h24 = atlas.get_glyph('H', 24, FontWeight::Regular);
    CHECK(h24.height > h12.height);
    CHECK(h24.advance_px > h12.advance_px);
}

void test_metrics_and_wrapping() {
    FontAtlas atlas;
    ensure_test_fonts_loaded(atlas);
    TextMeasurer measurer = atlas.make_text_measurer();

    const TextMetrics m1 = atlas.measure_text("Hello", 14.0f, false);
    const TextMetrics m2 = atlas.measure_text("Hello", 14.0f, false);
    CHECK(m1.width == m2.width);
    CHECK(m1.height == m2.height);
    CHECK(m1.width > 0.0f);

    // 1/64th-pixel quantized advance is exact in binary float.
    const float scaled = m1.width * 64.0f;
    CHECK(std::fabs(scaled - std::round(scaled)) < 0.0001f);

    // Word wrapping and explicit newline normalization.
    const auto wrapped = wrap_text_utf8("alpha beta gamma delta", 90.0f, 14.0f, false, measurer);
    CHECK(wrapped.size() >= 2u);
    for (const std::string& line : wrapped) {
        CHECK(measurer.measure(line, 14.0f, false).width <= 90.01f);
    }

    const auto nl = wrap_text_utf8("one\r\ntwo\rthree\n", 400.0f, 14.0f, false, measurer);
    CHECK(nl.size() == 4u);
    CHECK(nl[0] == "one");
    CHECK(nl[1] == "two");
    CHECK(nl[2] == "three");
    CHECK(nl[3].empty());

    // Long UTF-8 word breaks cleanly on codepoint boundaries even for tiny max_width.
    const std::string accent_word = "\xC3\xAB\xC3\xBC\xC5\x81\xC3\xAB\xC3\xBC\xC5\x81";
    const auto tiny = wrap_text_utf8(accent_word, 1.0f, 14.0f, false, measurer);
    CHECK(tiny.size() == 6u);
    for (const std::string& line : tiny) {
        CHECK(decode_utf8_codepoints(line).size() == 1u);
    }
}

void test_fallback_tiers_and_eviction() {
    // No bundled font: missing glyphs fall back to visible MissingBox, distinct from U+FFFD.
    FontAtlasConfig empty_cfg;
    empty_cfg.load_bundled_font = false;
    FontAtlas empty_atlas(empty_cfg);
    CHECK(!empty_atlas.has_glyph('A'));
    const GlyphQuad missing_a = empty_atlas.get_glyph('A', 16, FontWeight::Regular);
    const GlyphQuad repl = empty_atlas.get_glyph(kReplacementCodepoint, 16, FontWeight::Regular);
    CHECK(missing_a.tier == FontTier::MissingBox);
    CHECK(!missing_a.is_replacement);
    CHECK(missing_a.width > 0 && missing_a.height > 0);
    CHECK(repl.tier == FontTier::MissingBox);
    CHECK(repl.is_replacement);
    CHECK(extract_glyph_bitmap(empty_atlas, missing_a) != extract_glyph_bitmap(empty_atlas, repl));

    // ThemeFont > BundledFont > SystemFallback precedence.
    FontAtlas layered;
    ensure_test_fonts_loaded(layered);
    const auto reg_bytes = read_binary(font_dir() + "/LiberationMono-Regular.ttf");
    CHECK(!reg_bytes.empty());
    CHECK(layered.add_font_memory("GameCustom", FontWeight::Regular, reg_bytes.data(), reg_bytes.size(),
                                  FontSource::GameAsset, FontTier::ThemeFont)
              .ok);
    layered.set_theme_font_preferences({"GameCustom"});
    CHECK(layered.get_glyph('A', 16, FontWeight::Regular).tier == FontTier::ThemeFont);

    // Bounded LRU eviction on a small 128x128 atlas.
    FontAtlasConfig small_cfg;
    small_cfg.atlas_width = 128;
    small_cfg.atlas_height = 128;
    FontAtlas small_atlas(small_cfg);
    ensure_test_fonts_loaded(small_atlas);
    const std::uint64_t initial_gen = small_atlas.atlas_generation();
    for (std::uint32_t cp = 0x21u; cp <= 0x7Eu; ++cp) {
        (void)small_atlas.get_glyph(cp, 24, FontWeight::Regular);
    }
    CHECK(small_atlas.atlas_pixels().size() == static_cast<std::size_t>(128 * 128));
    CHECK(small_atlas.eviction_count() > 0u);
    CHECK(small_atlas.atlas_generation() > initial_gen);
    // Re-fetching an evicted glyph works cleanly.
    const GlyphQuad re = small_atlas.get_glyph('!', 24, FontWeight::Regular);
    CHECK(re.width > 0 && re.height > 0);
}

void test_trust_policy() {
    FontAtlas atlas;
    const auto bytes = read_binary(font_dir() + "/LiberationMono-Regular.ttf");
    CHECK(!bytes.empty());

    // Untrusted memory rejected.
    CHECK(!atlas.add_font_memory("Evil", FontWeight::Regular, bytes.data(), bytes.size(), FontSource::Untrusted).ok);

    // Corrupt memory rejected.
    const std::uint8_t junk[16] = {1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 16};
    CHECK(!atlas.add_font_memory("Junk", FontWeight::Regular, junk, sizeof(junk), FontSource::GameAsset).ok);

    // URLs, UNC shares, traversal, and unregistered paths rejected.
    const std::string ttf_path = font_dir() + "/LiberationMono-Regular.ttf";
    CHECK(!atlas.add_font_file("Net", FontWeight::Regular, "https://example.org/font.ttf", FontSource::GameAsset).ok);
    CHECK(!atlas.add_font_file("Unc", FontWeight::Regular, "\\\\server\\share\\font.ttf", FontSource::GameAsset).ok);
    CHECK(!atlas.add_font_file("Trav", FontWeight::Regular, font_dir() + "/../fonts/LiberationMono-Regular.ttf",
                               FontSource::GameAsset)
               .ok);
    CHECK(!atlas.add_font_file("Unreg", FontWeight::Regular, ttf_path, FontSource::GameAsset).ok);
    CHECK(!atlas.add_font_file("Untrusted", FontWeight::Regular, ttf_path, FontSource::Untrusted).ok);

    // Registered trusted game dir succeeds.
    atlas.add_trusted_game_dir(font_dir());
    CHECK(atlas.add_font_file("Trusted", FontWeight::Regular, ttf_path, FontSource::GameAsset, FontTier::ThemeFont).ok);
}

} // namespace

int main() {
    test_utf8_decoding_and_fuzz();
    test_bundled_coverage_case_and_weight();
    test_metrics_and_wrapping();
    test_fallback_tiers_and_eviction();
    test_trust_policy();
    return failures ? 1 : 0;
}
