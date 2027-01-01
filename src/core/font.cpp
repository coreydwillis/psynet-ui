#include "psynet_ui/font.h"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <limits>
#include <string>
#include <string_view>
#include <unordered_map>
#include <utility>
#include <vector>

#if defined(_MSC_VER)
#pragma warning(push, 0)
#elif defined(__clang__)
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Wconversion"
#pragma clang diagnostic ignored "-Wsign-conversion"
#pragma clang diagnostic ignored "-Wshadow"
#pragma clang diagnostic ignored "-Wunused-function"
#pragma clang diagnostic ignored "-Wdouble-promotion"
#pragma clang diagnostic ignored "-Wimplicit-fallthrough"
#elif defined(__GNUC__)
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wconversion"
#pragma GCC diagnostic ignored "-Wsign-conversion"
#pragma GCC diagnostic ignored "-Wshadow"
#pragma GCC diagnostic ignored "-Wunused-function"
#pragma GCC diagnostic ignored "-Wimplicit-fallthrough"
#endif

#define STBTT_STATIC
#define STB_TRUETYPE_IMPLEMENTATION
#include "stb_truetype.h"

#if defined(_MSC_VER)
#pragma warning(pop)
#elif defined(__clang__)
#pragma clang diagnostic pop
#elif defined(__GNUC__)
#pragma GCC diagnostic pop
#endif

namespace psynet_ui {

namespace {

namespace fs = std::filesystem;

constexpr int kMinAtlasDim = 128;
constexpr int kMaxAtlasDim = 2048;
constexpr int kMinPixelSize = 6;
constexpr int kMaxPixelSize = 128;

std::string to_lower_ascii(std::string_view input) {
    std::string out;
    out.reserve(input.size());
    for (char raw : input) {
        const unsigned char c = static_cast<unsigned char>(raw);
        out.push_back(static_cast<char>(std::tolower(c)));
    }
    return out;
}

bool starts_with_ci(std::string_view text, std::string_view prefix) {
    if (text.size() < prefix.size()) return false;
    for (std::size_t i = 0u; i < prefix.size(); ++i) {
        const unsigned char a = static_cast<unsigned char>(text[i]);
        const unsigned char b = static_cast<unsigned char>(prefix[i]);
        if (std::tolower(a) != std::tolower(b)) return false;
    }
    return true;
}

bool is_url_or_unc_path(std::string_view path) {
    if (path.empty()) return true;
    if (starts_with_ci(path, "http:") || starts_with_ci(path, "https:") ||
        starts_with_ci(path, "ftp:") || starts_with_ci(path, "file:")) {
        return true;
    }
    if (path.size() >= 2u) {
        if ((path[0] == '\\' && path[1] == '\\') || (path[0] == '/' && path[1] == '/')) {
            return true;
        }
    }
    return false;
}

bool has_parent_traversal(const fs::path& p) {
    for (const fs::path& part : p) {
        if (part == "..") return true;
    }
    return false;
}

bool is_path_inside_dir(const fs::path& candidate, const fs::path& base_dir) {
    std::error_code ec;
    const fs::path canon_file = fs::weakly_canonical(candidate, ec);
    if (ec) return false;
    const fs::path canon_dir = fs::weakly_canonical(base_dir, ec);
    if (ec) return false;
    auto fi = canon_file.begin();
    auto di = canon_dir.begin();
    for (; di != canon_dir.end(); ++di, ++fi) {
        if (fi == canon_file.end() || *fi != *di) return false;
    }
    return fi != canon_file.end();
}

bool has_supported_font_magic(const std::uint8_t* data, std::size_t size) noexcept {
    if (data == nullptr || size < 12u) return false;
    // TrueType (00 01 00 00), Apple TrueType ('true'), OpenType CFF ('OTTO'), TTC ('ttcf')
    const bool ttf = (data[0] == 0x00u && data[1] == 0x01u && data[2] == 0x00u && data[3] == 0x00u);
    const bool apple_ttf = (std::memcmp(data, "true", 4) == 0);
    const bool otf = (std::memcmp(data, "OTTO", 4) == 0);
    const bool ttc = (std::memcmp(data, "ttcf", 4) == 0);
    return ttf || apple_ttf || otf || ttc;
}

std::uint16_t read_be16(const std::uint8_t* p) noexcept {
    return static_cast<std::uint16_t>((static_cast<std::uint16_t>(p[0]) << 8u) | static_cast<std::uint16_t>(p[1]));
}

std::uint32_t read_be32(const std::uint8_t* p) noexcept {
    return (static_cast<std::uint32_t>(p[0]) << 24u) |
           (static_cast<std::uint32_t>(p[1]) << 16u) |
           (static_cast<std::uint32_t>(p[2]) << 8u) |
           static_cast<std::uint32_t>(p[3]);
}

int read_units_per_em(const std::uint8_t* data, std::size_t size, int font_offset) noexcept {
    if (data == nullptr || font_offset < 0) return 0;
    const std::size_t base = static_cast<std::size_t>(font_offset);
    if (base > size || size - base < 12u) return 0;
    const std::uint16_t num_tables = read_be16(data + base + 4u);
    for (std::uint16_t i = 0u; i < num_tables; ++i) {
        const std::size_t entry = base + 12u + static_cast<std::size_t>(i) * 16u;
        if (entry > size || size - entry < 16u) return 0;
        if (std::memcmp(data + entry, "head", 4) == 0) {
            const std::uint32_t head_off = read_be32(data + entry + 8u);
            const std::uint32_t head_len = read_be32(data + entry + 12u);
            if (head_len < 20u || head_off > size || size - head_off < 20u) return 0;
            const std::uint16_t upem = read_be16(data + head_off + 18u);
            return static_cast<int>(upem);
        }
    }
    return 0;
}

std::int64_t scale_units_to_fp64(std::int64_t units, int pixel_size, int units_per_em) noexcept {
    if (units_per_em <= 0 || pixel_size <= 0) return 0;
    const std::int64_t num = units * static_cast<std::int64_t>(pixel_size) * 64;
    const std::int64_t half = static_cast<std::int64_t>(units_per_em) / 2;
    if (num >= 0) {
        return (num + half) / static_cast<std::int64_t>(units_per_em);
    }
    return -((-num + half) / static_cast<std::int64_t>(units_per_em));
}

int round_fp64_to_int(std::int64_t fp64) noexcept {
    if (fp64 >= 0) return static_cast<int>((fp64 + 32) / 64);
    return -static_cast<int>(((-fp64) + 32) / 64);
}

int clamp_pixel_size(float font_size) noexcept {
    if (!std::isfinite(font_size) || font_size <= 0.0f) return 14;
    const double rounded = std::round(static_cast<double>(font_size));
    if (rounded < static_cast<double>(kMinPixelSize)) return kMinPixelSize;
    if (rounded > static_cast<double>(kMaxPixelSize)) return kMaxPixelSize;
    return static_cast<int>(rounded);
}

bool is_whitespace_cp(std::uint32_t cp) noexcept {
    return cp == ' ' || cp == '\t';
}

bool is_cjk_fallback_filename(std::string_view lower_name) {
    if (lower_name.size() < 4u) return false;
    const bool font_ext =
        (lower_name.size() >= 4u && lower_name.substr(lower_name.size() - 4u) == ".ttf") ||
        (lower_name.size() >= 4u && lower_name.substr(lower_name.size() - 4u) == ".otf") ||
        (lower_name.size() >= 4u && lower_name.substr(lower_name.size() - 4u) == ".ttc");
    if (!font_ext) return false;
    static constexpr const char* kNeedles[] = {
        "cjk", "ipag", "sourcehan", "wqy", "unifont", "hiragino", "pingfang", "msgothic", "meiryo", "malgun", "yahei",
    };
    for (const char* needle : kNeedles) {
        if (lower_name.find(needle) != std::string_view::npos) return true;
    }
    return false;
}

struct GlyphKey {
    std::uint32_t codepoint = 0u;
    int pixel_size = 14;
    std::uint8_t weight = 0u;

    bool operator==(const GlyphKey& o) const noexcept {
        return codepoint == o.codepoint && pixel_size == o.pixel_size && weight == o.weight;
    }
};

struct GlyphKeyHash {
    std::size_t operator()(const GlyphKey& k) const noexcept {
        std::size_t h = static_cast<std::size_t>(k.codepoint) * 2654435761u;
        h ^= static_cast<std::size_t>(k.pixel_size) * 2246822519u + 0x9e3779b9u + (h << 6u) + (h >> 2u);
        h ^= static_cast<std::size_t>(k.weight) * 3266489917u + (h << 3u);
        return h;
    }
};

struct FontFace {
    std::string family;
    std::string family_lower;
    FontWeight weight = FontWeight::Regular;
    FontSource source = FontSource::Bundled;
    FontTier tier = FontTier::BundledFont;
    std::vector<std::uint8_t> owned_bytes;
    const std::uint8_t* data = nullptr;
    std::size_t size = 0u;
    stbtt_fontinfo info{};
    int units_per_em = 1000;
    int ascent = 0;
    int descent = 0;
    int line_gap = 0;
};

struct CacheEntry {
    GlyphKey key{};
    GlyphQuad quad{};
    std::vector<std::uint8_t> bitmap;
    std::uint64_t last_used_tick = 0u;
    std::size_t face_index = 0u;
    int glyph_index = 0;
};

std::vector<std::uint8_t> make_missing_box_bitmap(int w, int h, bool replacement_mark) {
    std::vector<std::uint8_t> buf(static_cast<std::size_t>(w) * static_cast<std::size_t>(h), 0u);
    for (int y = 0; y < h; ++y) {
        for (int x = 0; x < w; ++x) {
            const bool border = (x == 0 || x == w - 1 || y == 0 || y == h - 1);
            bool draw = border;
            if (replacement_mark && !border) {
                const int cx = w / 2;
                const int cy = h / 2;
                const int dx = std::abs(x - cx);
                const int dy = std::abs(y - cy);
                const bool cross = (dx == dy && dx <= std::max(1, std::min(w, h) / 2 - 1));
                draw = cross;
            }
            if (draw) {
                buf[static_cast<std::size_t>(y) * static_cast<std::size_t>(w) + static_cast<std::size_t>(x)] = 255u;
            }
        }
    }
    return buf;
}

} // namespace

Utf8Step decode_utf8_next(std::string_view text, std::size_t pos) noexcept {
    if (pos >= text.size()) {
        return Utf8Step{0u, text.size(), true};
    }
    const unsigned char b0 = static_cast<unsigned char>(text[pos]);
    if (b0 < 0x80u) {
        return Utf8Step{static_cast<std::uint32_t>(b0), pos + 1u, true};
    }
    if (b0 >= 0xC2u && b0 <= 0xDFu) {
        if (pos + 2u > text.size()) return Utf8Step{kReplacementCodepoint, pos + 1u, false};
        const unsigned char b1 = static_cast<unsigned char>(text[pos + 1u]);
        if ((b1 & 0xC0u) != 0x80u) return Utf8Step{kReplacementCodepoint, pos + 1u, false};
        const std::uint32_t cp = (static_cast<std::uint32_t>(b0 & 0x1Fu) << 6u) |
                                 static_cast<std::uint32_t>(b1 & 0x3Fu);
        return Utf8Step{cp, pos + 2u, true};
    }
    if (b0 >= 0xE0u && b0 <= 0xEFu) {
        if (pos + 3u > text.size()) return Utf8Step{kReplacementCodepoint, pos + 1u, false};
        const unsigned char b1 = static_cast<unsigned char>(text[pos + 1u]);
        const unsigned char b2 = static_cast<unsigned char>(text[pos + 2u]);
        if ((b1 & 0xC0u) != 0x80u || (b2 & 0xC0u) != 0x80u) {
            return Utf8Step{kReplacementCodepoint, pos + 1u, false};
        }
        // Reject overlong 3-byte sequences and UTF-16 surrogates.
        if (b0 == 0xE0u && b1 < 0xA0u) return Utf8Step{kReplacementCodepoint, pos + 1u, false};
        if (b0 == 0xEDu && b1 >= 0xA0u) return Utf8Step{kReplacementCodepoint, pos + 1u, false};
        const std::uint32_t cp = (static_cast<std::uint32_t>(b0 & 0x0Fu) << 12u) |
                                 (static_cast<std::uint32_t>(b1 & 0x3Fu) << 6u) |
                                 static_cast<std::uint32_t>(b2 & 0x3Fu);
        return Utf8Step{cp, pos + 3u, true};
    }
    if (b0 >= 0xF0u && b0 <= 0xF4u) {
        if (pos + 4u > text.size()) return Utf8Step{kReplacementCodepoint, pos + 1u, false};
        const unsigned char b1 = static_cast<unsigned char>(text[pos + 1u]);
        const unsigned char b2 = static_cast<unsigned char>(text[pos + 2u]);
        const unsigned char b3 = static_cast<unsigned char>(text[pos + 3u]);
        if ((b1 & 0xC0u) != 0x80u || (b2 & 0xC0u) != 0x80u || (b3 & 0xC0u) != 0x80u) {
            return Utf8Step{kReplacementCodepoint, pos + 1u, false};
        }
        // Reject overlong 4-byte sequences and values above U+10FFFF.
        if (b0 == 0xF0u && b1 < 0x90u) return Utf8Step{kReplacementCodepoint, pos + 1u, false};
        if (b0 == 0xF4u && b1 >= 0x90u) return Utf8Step{kReplacementCodepoint, pos + 1u, false};
        const std::uint32_t cp = (static_cast<std::uint32_t>(b0 & 0x07u) << 18u) |
                                 (static_cast<std::uint32_t>(b1 & 0x3Fu) << 12u) |
                                 (static_cast<std::uint32_t>(b2 & 0x3Fu) << 6u) |
                                 static_cast<std::uint32_t>(b3 & 0x3Fu);
        return Utf8Step{cp, pos + 4u, true};
    }
    return Utf8Step{kReplacementCodepoint, pos + 1u, false};
}

std::string encode_utf8(std::uint32_t cp) {
    if (cp > 0x10FFFFu || (cp >= 0xD800u && cp <= 0xDFFFu)) {
        cp = kReplacementCodepoint;
    }
    std::string out;
    if (cp < 0x80u) {
        out.push_back(static_cast<char>(cp));
    } else if (cp < 0x800u) {
        out.push_back(static_cast<char>(0xC0u | (cp >> 6u)));
        out.push_back(static_cast<char>(0x80u | (cp & 0x3Fu)));
    } else if (cp < 0x10000u) {
        out.push_back(static_cast<char>(0xE0u | (cp >> 12u)));
        out.push_back(static_cast<char>(0x80u | ((cp >> 6u) & 0x3Fu)));
        out.push_back(static_cast<char>(0x80u | (cp & 0x3Fu)));
    } else {
        out.push_back(static_cast<char>(0xF0u | (cp >> 18u)));
        out.push_back(static_cast<char>(0x80u | ((cp >> 12u) & 0x3Fu)));
        out.push_back(static_cast<char>(0x80u | ((cp >> 6u) & 0x3Fu)));
        out.push_back(static_cast<char>(0x80u | (cp & 0x3Fu)));
    }
    return out;
}

std::string sanitize_utf8(std::string_view text) {
    std::string out;
    out.reserve(text.size());
    std::size_t pos = 0u;
    while (pos < text.size()) {
        const Utf8Step step = decode_utf8_next(text, pos);
        if (step.valid) {
            out.append(text.data() + pos, step.next - pos);
        } else {
            out.append(encode_utf8(kReplacementCodepoint));
        }
        pos = step.next;
    }
    return out;
}

std::vector<std::uint32_t> decode_utf8_codepoints(std::string_view text) {
    std::vector<std::uint32_t> cps;
    std::size_t pos = 0u;
    while (pos < text.size()) {
        const Utf8Step step = decode_utf8_next(text, pos);
        cps.push_back(step.codepoint);
        pos = step.next;
    }
    return cps;
}

std::size_t utf8_next_boundary(std::string_view text, std::size_t cursor) noexcept {
    if (cursor >= text.size()) return text.size();
    return decode_utf8_next(text, cursor).next;
}

std::size_t utf8_prev_boundary(std::string_view text, std::size_t cursor) noexcept {
    if (cursor == 0u) return 0u;
    const std::size_t limit = std::min(cursor, text.size());
    std::size_t prev = 0u;
    std::size_t pos = 0u;
    while (pos < limit) {
        prev = pos;
        const std::size_t next = decode_utf8_next(text, pos).next;
        if (next >= limit) break;
        pos = next;
    }
    return prev;
}

std::string utf8_pop_codepoint(std::string text) {
    if (text.empty()) return text;
    const std::size_t cut = utf8_prev_boundary(text, text.size());
    text.resize(cut);
    return text;
}

std::string utf8_truncate_codepoints(std::string_view text, std::size_t max_codepoints) {
    if (max_codepoints == 0u || text.empty()) return {};
    std::size_t count = 0u;
    std::size_t pos = 0u;
    while (pos < text.size() && count < max_codepoints) {
        pos = decode_utf8_next(text, pos).next;
        ++count;
    }
    return std::string(text.substr(0u, pos));
}

struct FontAtlas::Impl {
    FontAtlasConfig cfg;
    std::vector<std::uint8_t> pixels;
    int shelf_x = 0;
    int shelf_y = 0;
    int shelf_h = 0;
    std::uint64_t generation = 1u;
    std::uint64_t tick = 0u;
    std::size_t evictions = 0u;

    std::vector<fs::path> trusted_game_dirs;
    std::vector<fs::path> trusted_system_dirs;
    std::vector<std::string> theme_prefs_lower;
    std::vector<FontFace> faces;
    std::unordered_map<GlyphKey, CacheEntry, GlyphKeyHash> cache;

    explicit Impl(const FontAtlasConfig& config) : cfg(config) {
        cfg.atlas_width = std::clamp(cfg.atlas_width, kMinAtlasDim, kMaxAtlasDim);
        cfg.atlas_height = std::clamp(cfg.atlas_height, kMinAtlasDim, kMaxAtlasDim);
        cfg.glyph_padding = std::clamp(cfg.glyph_padding, 0, 8);
        pixels.assign(static_cast<std::size_t>(cfg.atlas_width) * static_cast<std::size_t>(cfg.atlas_height), 0u);

        if (cfg.load_bundled_font && has_bundled_font()) {
            const FontBytes reg = bundled_font_regular();
            const FontBytes bold = bundled_font_bold();
            const std::string name = bundled_font_name();
            if (!reg.empty()) {
                add_memory_face(name, FontWeight::Regular, reg.data, reg.size, false,
                                FontSource::Bundled, FontTier::BundledFont);
            }
            if (!bold.empty()) {
                add_memory_face(name, FontWeight::Bold, bold.data, bold.size, false,
                                FontSource::Bundled, FontTier::BundledFont);
            }
        }
    }

    FontLoadResult add_memory_face(const std::string& family, FontWeight weight,
                                   const std::uint8_t* data, std::size_t size, bool copy_bytes,
                                   FontSource source, FontTier tier) {
        if (source == FontSource::Untrusted) {
            return FontLoadResult{false, "Refused to load untrusted font source."};
        }
        if (data == nullptr || size == 0u) {
            return FontLoadResult{false, "Font buffer is empty."};
        }
        if (size > cfg.max_font_file_bytes) {
            return FontLoadResult{false, "Font exceeds configured maximum byte size."};
        }
        if (!has_supported_font_magic(data, size)) {
            return FontLoadResult{false, "Unsupported or corrupt font header magic."};
        }

        FontFace face;
        face.family = family;
        face.family_lower = to_lower_ascii(family);
        face.weight = weight;
        face.source = source;
        face.tier = tier;
        if (copy_bytes) {
            face.owned_bytes.assign(data, data + size);
            face.data = face.owned_bytes.data();
            face.size = face.owned_bytes.size();
        } else {
            face.data = data;
            face.size = size;
        }

        const int offset = stbtt_GetFontOffsetForIndex(face.data, 0);
        if (offset < 0 || !stbtt_InitFont(&face.info, face.data, offset)) {
            return FontLoadResult{false, "stb_truetype failed to initialize font data."};
        }
        const int upem = read_units_per_em(face.data, face.size, offset);
        stbtt_GetFontVMetrics(&face.info, &face.ascent, &face.descent, &face.line_gap);
        face.units_per_em = (upem > 0) ? upem : std::max(1, face.ascent - face.descent);

        faces.push_back(std::move(face));
        cache.clear();
        clear_atlas_pixels();
        return FontLoadResult{true, ""};
    }

    void clear_atlas_pixels() {
        std::fill(pixels.begin(), pixels.end(), 0u);
        shelf_x = cfg.glyph_padding;
        shelf_y = cfg.glyph_padding;
        shelf_h = 0;
        ++generation;
    }

    bool try_place_bitmap(int w, int h, const std::vector<std::uint8_t>& bmp, int& out_x, int& out_y) {
        if (w <= 0 || h <= 0) {
            out_x = 0;
            out_y = 0;
            return true;
        }
        const int pad = cfg.glyph_padding;
        if (w + pad * 2 > cfg.atlas_width || h + pad * 2 > cfg.atlas_height) {
            return false;
        }
        if (shelf_x + w + pad > cfg.atlas_width) {
            shelf_x = pad;
            shelf_y += shelf_h + pad;
            shelf_h = 0;
        }
        if (shelf_y + h + pad > cfg.atlas_height) {
            return false;
        }
        out_x = shelf_x;
        out_y = shelf_y;
        for (int row = 0; row < h; ++row) {
            const std::size_t dst_off =
                static_cast<std::size_t>(out_y + row) * static_cast<std::size_t>(cfg.atlas_width) +
                static_cast<std::size_t>(out_x);
            const std::size_t src_off = static_cast<std::size_t>(row) * static_cast<std::size_t>(w);
            std::memcpy(pixels.data() + dst_off, bmp.data() + src_off, static_cast<std::size_t>(w));
        }
        shelf_x += w + pad;
        shelf_h = std::max(shelf_h, h);
        ++generation;
        return true;
    }

    void set_quad_uvs(GlyphQuad& q) const noexcept {
        if (q.width <= 0 || q.height <= 0) {
            q.u0 = q.v0 = q.u1 = q.v1 = 0.0f;
            return;
        }
        const float inv_w = 1.0f / static_cast<float>(cfg.atlas_width);
        const float inv_h = 1.0f / static_cast<float>(cfg.atlas_height);
        q.u0 = static_cast<float>(q.atlas_x) * inv_w;
        q.v0 = static_cast<float>(q.atlas_y) * inv_h;
        q.u1 = static_cast<float>(q.atlas_x + q.width) * inv_w;
        q.v1 = static_cast<float>(q.atlas_y + q.height) * inv_h;
    }

    void evict_and_repack(int needed_w, int needed_h) {
        if (cache.empty()) return;
        std::vector<std::pair<std::uint64_t, GlyphKey>> order;
        order.reserve(cache.size());
        for (const auto& kv : cache) {
            order.emplace_back(kv.second.last_used_tick, kv.first);
        }
        std::sort(order.begin(), order.end(),
                  [](const auto& a, const auto& b) { return a.first < b.first; });

        std::size_t drop_count = std::max<std::size_t>(1u, order.size() / 2u);
        for (int attempt = 0; attempt < 4; ++attempt) {
            for (std::size_t i = 0u; i < drop_count && i < order.size(); ++i) {
                if (cache.erase(order[i].second) > 0u) {
                    ++evictions;
                }
            }
            clear_atlas_pixels();
            bool all_fit = true;
            for (auto& kv : cache) {
                int ax = 0;
                int ay = 0;
                if (!try_place_bitmap(kv.second.quad.width, kv.second.quad.height, kv.second.bitmap, ax, ay)) {
                    all_fit = false;
                    break;
                }
                kv.second.quad.atlas_x = ax;
                kv.second.quad.atlas_y = ay;
                set_quad_uvs(kv.second.quad);
            }
            if (all_fit && needed_w <= cfg.atlas_width && needed_h <= cfg.atlas_height) {
                const int pad = cfg.glyph_padding;
                const bool fits_next_row = (shelf_x + needed_w + pad <= cfg.atlas_width && shelf_y + needed_h + pad <= cfg.atlas_height) ||
                                           (pad + needed_w + pad <= cfg.atlas_width && shelf_y + shelf_h + pad + needed_h + pad <= cfg.atlas_height);
                if (fits_next_row) return;
            }
            if (cache.empty()) return;
            drop_count = order.size();
        }
    }

    int find_face_in_tier(FontTier tier, std::uint32_t cp, FontWeight weight, int& out_glyph_index) const {
        if (tier == FontTier::ThemeFont && !theme_prefs_lower.empty()) {
            for (const std::string& pref : theme_prefs_lower) {
                for (std::size_t pass = 0u; pass < 2u; ++pass) {
                    const bool match_weight = (pass == 0u);
                    for (std::size_t i = 0u; i < faces.size(); ++i) {
                        const FontFace& f = faces[i];
                        if (f.tier != FontTier::ThemeFont || f.family_lower != pref) continue;
                        if (match_weight && f.weight != weight) continue;
                        const int gi = stbtt_FindGlyphIndex(&f.info, static_cast<int>(cp));
                        if (gi != 0) {
                            out_glyph_index = gi;
                            return static_cast<int>(i);
                        }
                    }
                }
            }
        }
        for (std::size_t pass = 0u; pass < 2u; ++pass) {
            const bool match_weight = (pass == 0u);
            for (std::size_t i = 0u; i < faces.size(); ++i) {
                const FontFace& f = faces[i];
                if (f.tier != tier) continue;
                if (match_weight && f.weight != weight) continue;
                const int gi = stbtt_FindGlyphIndex(&f.info, static_cast<int>(cp));
                if (gi != 0) {
                    out_glyph_index = gi;
                    return static_cast<int>(i);
                }
            }
        }
        out_glyph_index = 0;
        return -1;
    }

    int resolve_face(std::uint32_t cp, FontWeight weight, int& out_glyph_index) const {
        static constexpr FontTier kOrder[] = {
            FontTier::ThemeFont,
            FontTier::BundledFont,
            FontTier::SystemFallback,
        };
        for (FontTier tier : kOrder) {
            const int idx = find_face_in_tier(tier, cp, weight, out_glyph_index);
            if (idx >= 0) return idx;
        }
        out_glyph_index = 0;
        return -1;
    }

    const FontFace* primary_metric_face(FontWeight weight) const {
        int gi = 0;
        const int idx = resolve_face('M', weight, gi);
        if (idx >= 0) return &faces[static_cast<std::size_t>(idx)];
        return faces.empty() ? nullptr : &faces.front();
    }

    CacheEntry rasterize_entry(const GlyphKey& key) {
        CacheEntry entry;
        entry.key = key;
        entry.last_used_tick = ++tick;

        auto& q = entry.quad;
        q.codepoint = key.codepoint;
        q.pixel_size = key.pixel_size;
        q.weight = static_cast<FontWeight>(key.weight);

        const bool is_repl = (key.codepoint == kReplacementCodepoint);
        int glyph_index = 0;
        const int face_idx = resolve_face(key.codepoint, q.weight, glyph_index);

        if (face_idx < 0) {
            const int box_w = std::max(5, (key.pixel_size * 55) / 100);
            const int box_h = std::max(7, (key.pixel_size * 72) / 100);
            const int baseline = std::max(box_h, (key.pixel_size * 82) / 100);
            q.tier = FontTier::MissingBox;
            q.is_replacement = is_repl;
            q.width = box_w;
            q.height = box_h;
            q.bearing_x = 1;
            q.bearing_y = -box_h;
            q.advance_px = static_cast<float>(box_w + 2);
            q.baseline_px = baseline;
            q.line_height_px = std::max(key.pixel_size, baseline + std::max(2, key.pixel_size / 5));
            entry.bitmap = make_missing_box_bitmap(box_w, box_h, is_repl);
            return entry;
        }

        const FontFace& face = faces[static_cast<std::size_t>(face_idx)];
        entry.face_index = static_cast<std::size_t>(face_idx);
        entry.glyph_index = glyph_index;
        q.tier = face.tier;
        q.is_replacement = is_repl;

        int adv_units = 0;
        int lsb_units = 0;
        stbtt_GetGlyphHMetrics(&face.info, glyph_index, &adv_units, &lsb_units);
        const std::int64_t adv_fp64 = scale_units_to_fp64(adv_units, key.pixel_size, face.units_per_em);
        const std::int64_t asc_fp64 = scale_units_to_fp64(face.ascent, key.pixel_size, face.units_per_em);
        const std::int64_t desc_fp64 = scale_units_to_fp64(face.descent, key.pixel_size, face.units_per_em);
        const std::int64_t gap_fp64 = scale_units_to_fp64(face.line_gap, key.pixel_size, face.units_per_em);
        q.advance_px = static_cast<float>(adv_fp64) / 64.0f;
        q.baseline_px = round_fp64_to_int(asc_fp64);
        q.line_height_px = std::max(key.pixel_size, round_fp64_to_int(asc_fp64 - desc_fp64 + gap_fp64));

        const float scale = static_cast<float>(key.pixel_size) / static_cast<float>(face.units_per_em);
        int bw = 0;
        int bh = 0;
        int xoff = 0;
        int yoff = 0;
        unsigned char* raw = stbtt_GetGlyphBitmap(&face.info, scale, scale, glyph_index, &bw, &bh, &xoff, &yoff);
        if (raw != nullptr && bw > 0 && bh > 0) {
            const int max_glyph_w = cfg.atlas_width - cfg.glyph_padding * 2;
            const int max_glyph_h = cfg.atlas_height - cfg.glyph_padding * 2;
            if (bw <= max_glyph_w && bh <= max_glyph_h) {
                q.width = bw;
                q.height = bh;
                q.bearing_x = xoff;
                q.bearing_y = yoff;
                entry.bitmap.assign(raw, raw + static_cast<std::size_t>(bw) * static_cast<std::size_t>(bh));
            }
        }
        if (raw != nullptr) {
            stbtt_FreeBitmap(raw, nullptr);
        }
        return entry;
    }

    const CacheEntry& fetch_entry(std::uint32_t cp, int pixel_size, FontWeight weight) {
        const GlyphKey key{cp, pixel_size, static_cast<std::uint8_t>(weight)};
        auto it = cache.find(key);
        if (it != cache.end()) {
            it->second.last_used_tick = ++tick;
            return it->second;
        }
        CacheEntry entry = rasterize_entry(key);
        int ax = 0;
        int ay = 0;
        if (!try_place_bitmap(entry.quad.width, entry.quad.height, entry.bitmap, ax, ay)) {
            evict_and_repack(entry.quad.width, entry.quad.height);
            if (!try_place_bitmap(entry.quad.width, entry.quad.height, entry.bitmap, ax, ay)) {
                entry.quad.width = 0;
                entry.quad.height = 0;
                entry.bitmap.clear();
            }
        }
        entry.quad.atlas_x = ax;
        entry.quad.atlas_y = ay;
        set_quad_uvs(entry.quad);
        auto [inserted, ok] = cache.emplace(key, std::move(entry));
        (void)ok;
        return inserted->second;
    }

    std::int64_t kern_fp64(const CacheEntry& prev, const CacheEntry& cur) const noexcept {
        if (prev.quad.tier == FontTier::MissingBox || cur.quad.tier == FontTier::MissingBox) return 0;
        if (prev.face_index != cur.face_index || prev.face_index >= faces.size()) return 0;
        const FontFace& face = faces[prev.face_index];
        const int kern_units = stbtt_GetGlyphKernAdvance(&face.info, prev.glyph_index, cur.glyph_index);
        if (kern_units == 0) return 0;
        return scale_units_to_fp64(kern_units, cur.quad.pixel_size, face.units_per_em);
    }

    std::int64_t entry_advance_fp64(const CacheEntry& entry) const noexcept {
        return static_cast<std::int64_t>(std::llround(static_cast<double>(entry.quad.advance_px) * 64.0));
    }
};

FontAtlas::FontAtlas(const FontAtlasConfig& config) : impl_(std::make_unique<Impl>(config)) {}
FontAtlas::~FontAtlas() = default;
FontAtlas::FontAtlas(FontAtlas&&) noexcept = default;
FontAtlas& FontAtlas::operator=(FontAtlas&&) noexcept = default;

void FontAtlas::add_trusted_game_dir(const std::string& dir_path) {
    if (!dir_path.empty() && !is_url_or_unc_path(dir_path)) {
        impl_->trusted_game_dirs.emplace_back(dir_path);
    }
}

void FontAtlas::add_trusted_system_dir(const std::string& dir_path) {
    if (!dir_path.empty() && !is_url_or_unc_path(dir_path)) {
        impl_->trusted_system_dirs.emplace_back(dir_path);
    }
}

void FontAtlas::register_default_system_font_dirs() {
#if defined(_WIN32)
    add_trusted_system_dir("C:\\Windows\\Fonts");
#elif defined(__APPLE__)
    add_trusted_system_dir("/System/Library/Fonts");
    add_trusted_system_dir("/Library/Fonts");
#else
    add_trusted_system_dir("/usr/share/fonts");
    add_trusted_system_dir("/usr/local/share/fonts");
#endif
}

FontLoadResult FontAtlas::add_font_memory(const std::string& family_name, FontWeight weight,
                                          const std::uint8_t* data, std::size_t size,
                                          FontSource source, FontTier tier) {
    return impl_->add_memory_face(family_name, weight, data, size, true, source, tier);
}

FontLoadResult FontAtlas::add_font_file(const std::string& family_name, FontWeight weight,
                                        const std::string& file_path,
                                        FontSource source, FontTier tier) {
    if (source == FontSource::Untrusted) {
        return FontLoadResult{false, "Refused to load untrusted font file."};
    }
    if (is_url_or_unc_path(file_path)) {
        return FontLoadResult{false, "Font path cannot be a URL or network share."};
    }
    const fs::path candidate(file_path);
    if (has_parent_traversal(candidate)) {
        return FontLoadResult{false, "Font path cannot contain parent directory traversal."};
    }

    const auto& allowed = (source == FontSource::SystemFont) ? impl_->trusted_system_dirs : impl_->trusted_game_dirs;
    bool trusted = false;
    for (const fs::path& dir : allowed) {
        if (is_path_inside_dir(candidate, dir)) {
            trusted = true;
            break;
        }
    }
    if (!trusted) {
        return FontLoadResult{false, "Font file is outside registered trusted directories."};
    }

    std::error_code ec;
    if (!fs::is_regular_file(candidate, ec)) {
        return FontLoadResult{false, "Font file does not exist or is not a regular file."};
    }
    const std::uintmax_t file_size = fs::file_size(candidate, ec);
    if (ec || file_size == 0u || file_size > impl_->cfg.max_font_file_bytes) {
        return FontLoadResult{false, "Font file size is invalid or exceeds limit."};
    }

    std::ifstream in(candidate, std::ios::binary);
    if (!in) {
        return FontLoadResult{false, "Failed to open font file."};
    }
    std::vector<std::uint8_t> bytes(static_cast<std::size_t>(file_size));
    in.read(reinterpret_cast<char*>(bytes.data()), static_cast<std::streamsize>(bytes.size()));
    if (!in) {
        return FontLoadResult{false, "Failed to read font file."};
    }
    return impl_->add_memory_face(family_name, weight, bytes.data(), bytes.size(), true, source, tier);
}

void FontAtlas::set_theme_font_preferences(const std::vector<std::string>& families) {
    impl_->theme_prefs_lower.clear();
    impl_->theme_prefs_lower.reserve(families.size());
    for (const std::string& name : families) {
        impl_->theme_prefs_lower.push_back(to_lower_ascii(name));
    }
    impl_->cache.clear();
    impl_->clear_atlas_pixels();
}

std::size_t FontAtlas::register_system_cjk_fallbacks() {
    std::size_t added = 0u;
    std::size_t scanned = 0u;
    for (const fs::path& dir : impl_->trusted_system_dirs) {
        std::error_code ec;
        if (!fs::is_directory(dir, ec)) continue;
        fs::recursive_directory_iterator it(dir, fs::directory_options::skip_permission_denied, ec);
        const fs::recursive_directory_iterator end;
        for (; !ec && it != end && scanned < 1024u && added < 2u; it.increment(ec)) {
            if (it.depth() > 4) {
                it.disable_recursion_pending();
                continue;
            }
            ++scanned;
            if (!it->is_regular_file(ec)) continue;
            const std::string fname = to_lower_ascii(it->path().filename().string());
            if (!is_cjk_fallback_filename(fname)) continue;
            const FontLoadResult res = add_font_file(
                it->path().stem().string(), FontWeight::Regular, it->path().string(),
                FontSource::SystemFont, FontTier::SystemFallback);
            if (res.ok) ++added;
        }
        if (added >= 2u) break;
    }
    return added;
}

bool FontAtlas::has_glyph(std::uint32_t codepoint, FontWeight weight) const {
    int gi = 0;
    return impl_->resolve_face(codepoint, weight, gi) >= 0;
}

GlyphQuad FontAtlas::get_glyph(std::uint32_t codepoint, int pixel_size, FontWeight weight) {
    const int px = std::clamp(pixel_size, kMinPixelSize, kMaxPixelSize);
    return impl_->fetch_entry(codepoint, px, weight).quad;
}

ShapedRun FontAtlas::shape_text(std::string_view text, float font_size, bool bold) {
    ShapedRun run;
    const int px = clamp_pixel_size(font_size);
    const FontWeight weight = bold ? FontWeight::Bold : FontWeight::Regular;

    const FontFace* metric_face = impl_->primary_metric_face(weight);
    if (metric_face != nullptr) {
        const std::int64_t asc_fp64 = scale_units_to_fp64(metric_face->ascent, px, metric_face->units_per_em);
        const std::int64_t desc_fp64 = scale_units_to_fp64(metric_face->descent, px, metric_face->units_per_em);
        const std::int64_t gap_fp64 = scale_units_to_fp64(metric_face->line_gap, px, metric_face->units_per_em);
        run.baseline_px = round_fp64_to_int(asc_fp64);
        run.height_px = static_cast<float>(std::max(px, round_fp64_to_int(asc_fp64 - desc_fp64 + gap_fp64)));
    } else {
        run.baseline_px = (px * 82) / 100;
        run.height_px = static_cast<float>(px);
    }

    std::int64_t pen_fp64 = 0;
    const CacheEntry* prev = nullptr;
    std::size_t pos = 0u;
    while (pos < text.size()) {
        const Utf8Step step = decode_utf8_next(text, pos);
        pos = step.next;
        if (step.codepoint == '\r') continue;
        if (step.codepoint == '\n') {
            prev = nullptr;
            continue;
        }
        const CacheEntry& entry = impl_->fetch_entry(step.codepoint, px, weight);
        if (prev != nullptr) {
            pen_fp64 += impl_->kern_fp64(*prev, entry);
        }
        PositionedGlyph pg;
        pg.glyph = entry.quad;
        pg.x = static_cast<float>(pen_fp64) / 64.0f;
        pg.y = 0.0f;
        run.glyphs.push_back(pg);
        pen_fp64 += impl_->entry_advance_fp64(entry);
        prev = &entry;
    }

    run.width_px = static_cast<float>(std::max<std::int64_t>(0, pen_fp64)) / 64.0f;
    return run;
}

TextMetrics FontAtlas::measure_text(std::string_view text, float font_size, bool bold) {
    const int px = clamp_pixel_size(font_size);
    const FontWeight weight = bold ? FontWeight::Bold : FontWeight::Regular;

    float line_h = static_cast<float>(px);
    if (const FontFace* metric_face = impl_->primary_metric_face(weight)) {
        const std::int64_t asc_fp64 = scale_units_to_fp64(metric_face->ascent, px, metric_face->units_per_em);
        const std::int64_t desc_fp64 = scale_units_to_fp64(metric_face->descent, px, metric_face->units_per_em);
        const std::int64_t gap_fp64 = scale_units_to_fp64(metric_face->line_gap, px, metric_face->units_per_em);
        line_h = static_cast<float>(std::max(px, round_fp64_to_int(asc_fp64 - desc_fp64 + gap_fp64)));
    }

    std::int64_t max_w_fp64 = 0;
    std::int64_t cur_w_fp64 = 0;
    std::size_t lines = 1u;
    const CacheEntry* prev = nullptr;
    std::size_t pos = 0u;
    while (pos < text.size()) {
        const Utf8Step step = decode_utf8_next(text, pos);
        pos = step.next;
        if (step.codepoint == '\r') continue;
        if (step.codepoint == '\n') {
            max_w_fp64 = std::max(max_w_fp64, cur_w_fp64);
            cur_w_fp64 = 0;
            prev = nullptr;
            ++lines;
            continue;
        }
        const CacheEntry& entry = impl_->fetch_entry(step.codepoint, px, weight);
        if (prev != nullptr) {
            cur_w_fp64 += impl_->kern_fp64(*prev, entry);
        }
        cur_w_fp64 += impl_->entry_advance_fp64(entry);
        prev = &entry;
    }
    max_w_fp64 = std::max(max_w_fp64, cur_w_fp64);
    return TextMetrics{static_cast<float>(max_w_fp64) / 64.0f, static_cast<float>(lines) * line_h};
}

TextMeasurer FontAtlas::make_text_measurer() {
    auto fn = [](const std::string& text, float font_size, bool bold, void* user_data) -> TextMetrics {
        FontAtlas* self = static_cast<FontAtlas*>(user_data);
        return self->measure_text(text, font_size, bold);
    };
    return TextMeasurer{fn, this};
}

TextMeasurer ScaledFontMeasurer::make_measurer() {
    auto fn = [](const std::string& text, float font_size, bool bold, void* user_data) -> TextMetrics {
        ScaledFontMeasurer* self = static_cast<ScaledFontMeasurer*>(user_data);
        const float scale = (self->pixel_scale > 0.0f) ? self->pixel_scale : 1.0f;
        const TextMetrics m = self->atlas->measure_text(text, font_size * scale, bold);
        return TextMetrics{m.width / scale, m.height / scale};
    };
    return TextMeasurer{fn, this};
}

int FontAtlas::atlas_width() const noexcept { return impl_->cfg.atlas_width; }
int FontAtlas::atlas_height() const noexcept { return impl_->cfg.atlas_height; }
const std::vector<std::uint8_t>& FontAtlas::atlas_pixels() const noexcept { return impl_->pixels; }
std::uint64_t FontAtlas::atlas_generation() const noexcept { return impl_->generation; }
std::size_t FontAtlas::cached_glyph_count() const noexcept { return impl_->cache.size(); }
std::size_t FontAtlas::eviction_count() const noexcept { return impl_->evictions; }
std::size_t FontAtlas::face_count() const noexcept { return impl_->faces.size(); }

std::vector<std::string> wrap_text_utf8(std::string_view text, float max_width, float font_size, bool bold,
                                        const TextMeasurer& measurer) {
    std::vector<std::string> lines;
    const std::string clean = sanitize_utf8(text);
    if (clean.empty()) {
        lines.emplace_back();
        return lines;
    }

    auto emit_long_token = [&](const std::string& token) {
        std::string chunk;
        std::size_t pos = 0u;
        while (pos < token.size()) {
            const std::size_t next = decode_utf8_next(token, pos).next;
            const std::string cp_str = token.substr(pos, next - pos);
            const std::string candidate = chunk + cp_str;
            if (!chunk.empty() && max_width > 0.0f &&
                measurer.measure(candidate, font_size, bold).width > max_width + 0.01f) {
                lines.push_back(std::move(chunk));
                chunk = cp_str;
            } else {
                chunk = candidate;
            }
            pos = next;
        }
        if (!chunk.empty()) {
            lines.push_back(std::move(chunk));
        }
    };

    std::size_t pos = 0u;
    while (pos <= clean.size()) {
        std::size_t nl = pos;
        while (nl < clean.size() && clean[nl] != '\n' && clean[nl] != '\r') {
            ++nl;
        }
        const std::string_view paragraph(clean.data() + pos, nl - pos);

        if (paragraph.empty()) {
            lines.emplace_back();
        } else if (max_width <= 0.0f ||
                   measurer.measure(std::string(paragraph), font_size, bold).width <= max_width + 0.01f) {
            lines.emplace_back(paragraph);
        } else {
            std::string current;
            std::size_t p = 0u;
            while (p < paragraph.size()) {
                // Consume leading spaces between words.
                std::size_t ws_end = p;
                while (ws_end < paragraph.size()) {
                    const Utf8Step st = decode_utf8_next(paragraph, ws_end);
                    if (!is_whitespace_cp(st.codepoint)) break;
                    ws_end = st.next;
                }
                const std::string spaces(paragraph.substr(p, ws_end - p));
                p = ws_end;
                if (p >= paragraph.size()) break;

                std::size_t word_end = p;
                while (word_end < paragraph.size()) {
                    const Utf8Step st = decode_utf8_next(paragraph, word_end);
                    if (is_whitespace_cp(st.codepoint)) break;
                    word_end = st.next;
                }
                const std::string word(paragraph.substr(p, word_end - p));
                p = word_end;

                if (current.empty()) {
                    if (measurer.measure(word, font_size, bold).width <= max_width + 0.01f) {
                        current = word;
                    } else {
                        emit_long_token(word);
                        if (!lines.empty() && measurer.measure(lines.back(), font_size, bold).width < max_width) {
                            current = std::move(lines.back());
                            lines.pop_back();
                        }
                    }
                } else {
                    const std::string candidate = current + spaces + word;
                    if (measurer.measure(candidate, font_size, bold).width <= max_width + 0.01f) {
                        current = candidate;
                    } else {
                        lines.push_back(std::move(current));
                        current.clear();
                        if (measurer.measure(word, font_size, bold).width <= max_width + 0.01f) {
                            current = word;
                        } else {
                            emit_long_token(word);
                            if (!lines.empty() && measurer.measure(lines.back(), font_size, bold).width < max_width) {
                                current = std::move(lines.back());
                                lines.pop_back();
                            }
                        }
                    }
                }
            }
            if (!current.empty()) {
                lines.push_back(std::move(current));
            }
        }

        if (nl >= clean.size()) break;
        if (clean[nl] == '\r' && nl + 1u < clean.size() && clean[nl + 1u] == '\n') {
            pos = nl + 2u;
        } else {
            pos = nl + 1u;
        }
        if (pos == clean.size()) {
            lines.emplace_back();
            break;
        }
    }

    if (lines.empty()) {
        lines.emplace_back();
    }
    return lines;
}

} // namespace psynet_ui
