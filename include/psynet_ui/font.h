#pragma once

// Cross-platform UTF-8 decoding/editing, bundled SIL OFL font access, trusted font
// loading, deterministic 1/64px-quantized text measurement, shared UTF-8 word/codepoint
// line breaking, and bounded LRU shelf-packed glyph alpha atlas.
//
// Security rule: never load font files from servers or other players. FontAtlas only
// accepts bundled bytes, game-shipped files inside explicitly registered trusted game
// directories, and system fonts inside explicitly registered trusted system directories.

#include "psynet_ui/layout.h"

#include <cstddef>
#include <cstdint>
#include <memory>
#include <string>
#include <string_view>
#include <vector>

namespace psynet_ui {

inline constexpr std::uint32_t kReplacementCodepoint = 0xFFFDu;

struct Utf8Step {
    std::uint32_t codepoint = kReplacementCodepoint;
    std::size_t next = 0u;
    bool valid = true;
};

// Strict RFC 3629 UTF-8 decoder.
// Rejects overlong encodings, UTF-16 surrogates (U+D800..U+DFFF), values > U+10FFFF,
// stray continuation bytes, and truncated sequences. Always advances by at least 1 byte
// when pos < text.size() and yields kReplacementCodepoint with valid = false on error.
Utf8Step decode_utf8_next(std::string_view text, std::size_t pos) noexcept;

// Encodes a Unicode scalar value to UTF-8 (invalid scalars encode as U+FFFD).
std::string encode_utf8(std::uint32_t codepoint);

// Replaces every invalid byte sequence with UTF-8 encoded U+FFFD.
std::string sanitize_utf8(std::string_view text);

// Decodes text into Unicode codepoints (invalid sequences yield kReplacementCodepoint).
std::vector<std::uint32_t> decode_utf8_codepoints(std::string_view text);

// Returns the byte offset of the previous or next whole UTF-8 boundary relative to cursor.
std::size_t utf8_prev_boundary(std::string_view text, std::size_t cursor) noexcept;
std::size_t utf8_next_boundary(std::string_view text, std::size_t cursor) noexcept;

// Removes the last whole UTF-8 codepoint (or single trailing invalid byte sequence).
std::string utf8_pop_codepoint(std::string text);

// Truncates text to at most max_codepoints whole UTF-8 codepoints.
std::string utf8_truncate_codepoints(std::string_view text, std::size_t max_codepoints);

// Byte slice referencing an embedded font asset.
struct FontBytes {
    const std::uint8_t* data = nullptr;
    std::size_t size = 0u;
    bool empty() const noexcept { return data == nullptr || size == 0u; }
};

bool has_bundled_font() noexcept;
FontBytes bundled_font_regular() noexcept;
FontBytes bundled_font_bold() noexcept;
const char* bundled_font_name() noexcept;

enum class FontWeight : std::uint8_t {
    Regular = 0,
    Bold = 1,
};

enum class FontSource : std::uint8_t {
    Bundled = 0,
    GameAsset = 1,
    SystemFont = 2,
    Untrusted = 3,
};

enum class FontTier : std::uint8_t {
    ThemeFont = 0,
    BundledFont = 1,
    SystemFallback = 2,
    MissingBox = 3,
};

struct FontAtlasConfig {
    int atlas_width = 512;
    int atlas_height = 512;
    int glyph_padding = 1;
    std::size_t max_font_file_bytes = 32u * 1024u * 1024u;
    bool load_bundled_font = true;
};

struct FontLoadResult {
    bool ok = false;
    std::string error;
};

struct GlyphQuad {
    std::uint32_t codepoint = 0u;
    int pixel_size = 14;
    FontWeight weight = FontWeight::Regular;
    FontTier tier = FontTier::MissingBox;
    int atlas_x = 0;
    int atlas_y = 0;
    int width = 0;
    int height = 0;
    float u0 = 0.0f;
    float v0 = 0.0f;
    float u1 = 0.0f;
    float v1 = 0.0f;
    int bearing_x = 0;
    int bearing_y = 0;
    float advance_px = 0.0f;
    int baseline_px = 0;
    int line_height_px = 0;
    bool is_replacement = false;
};

struct PositionedGlyph {
    GlyphQuad glyph;
    float x = 0.0f;
    float y = 0.0f;
};

struct ShapedRun {
    std::vector<PositionedGlyph> glyphs;
    float width_px = 0.0f;
    float height_px = 0.0f;
    int baseline_px = 0;
};

class FontAtlas {
public:
    explicit FontAtlas(const FontAtlasConfig& config = {});
    ~FontAtlas();

    FontAtlas(const FontAtlas&) = delete;
    FontAtlas& operator=(const FontAtlas&) = delete;
    FontAtlas(FontAtlas&&) noexcept;
    FontAtlas& operator=(FontAtlas&&) noexcept;

    void add_trusted_game_dir(const std::string& dir_path);
    void add_trusted_system_dir(const std::string& dir_path);
    void register_default_system_font_dirs();

    // Rejects FontSource::Untrusted and validates TrueType/OpenType headers.
    FontLoadResult add_font_memory(const std::string& family_name, FontWeight weight,
                                   const std::uint8_t* data, std::size_t size,
                                   FontSource source, FontTier tier = FontTier::ThemeFont);

    // Rejects FontSource::Untrusted, URL schemes, UNC paths, traversal, and paths outside
    // registered trusted directories for the requested source.
    FontLoadResult add_font_file(const std::string& family_name, FontWeight weight,
                                 const std::string& file_path,
                                 FontSource source, FontTier tier = FontTier::ThemeFont);

    // Sets ordered ThemeFont preference names (matching ThemeTypography::fonts).
    void set_theme_font_preferences(const std::vector<std::string>& families);

    // Attempts to register CJK fallback faces from registered trusted system directories.
    std::size_t register_system_cjk_fallbacks();

    bool has_glyph(std::uint32_t codepoint, FontWeight weight = FontWeight::Regular) const;
    GlyphQuad get_glyph(std::uint32_t codepoint, int pixel_size, FontWeight weight = FontWeight::Regular);

    TextMetrics measure_text(std::string_view text, float font_size, bool bold = false);
    ShapedRun shape_text(std::string_view text, float font_size, bool bold = false);

    TextMeasurer make_text_measurer();

    int atlas_width() const noexcept;
    int atlas_height() const noexcept;
    const std::vector<std::uint8_t>& atlas_pixels() const noexcept;
    std::uint64_t atlas_generation() const noexcept;
    std::size_t cached_glyph_count() const noexcept;
    std::size_t eviction_count() const noexcept;
    std::size_t face_count() const noexcept;

private:
    struct Impl;
    std::unique_ptr<Impl> impl_;
};

// Adapts a FontAtlas to TextMeasurer when layout units differ from real pixel sizes.
struct ScaledFontMeasurer {
    FontAtlas* atlas = nullptr;
    float pixel_scale = 1.0f;

    TextMeasurer make_measurer();
};

// Shared UTF-8 line breaker used by core layout and backends.
// Normalizes CRLF/CR to LF, replaces invalid UTF-8 with U+FFFD, breaks between words on
// whitespace when possible, and splits overly long tokens cleanly on whole codepoints.
std::vector<std::string> wrap_text_utf8(std::string_view text, float max_width, float font_size, bool bold,
                                        const TextMeasurer& measurer);

} // namespace psynet_ui
