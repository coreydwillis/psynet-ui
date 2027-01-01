#include "check.h"

#include "psynet_ui/manifest.h"

#include <string>

using namespace psynet_ui;

namespace {

bool has_diag(const ManifestLoadResult& res, DiagnosticSeverity sev, const std::string& key_needle) {
    for (const ConfigDiagnostic& d : res.diagnostics) {
        if (d.severity == sev && d.key.find(key_needle) != std::string::npos) return true;
    }
    return false;
}

} // namespace

static void test_sample_manifest_file() {
    const std::string path = std::string(PSYNET_UI_SOURCE_DIR) + "/examples/manifests/skyline-sample.manifest.json";
    const ManifestLoadResult res = load_overlay_manifest_file(path);
    CHECK(res.ok);
    CHECK(res.diagnostics.empty());
    CHECK(res.manifest.schema_version == 1);
    CHECK(res.manifest.game_id == "skyline_sample");
    CHECK(res.manifest.display_name == "Skyline Sample");
    CHECK(res.manifest.protocol_version == 1);
    CHECK(res.manifest.max_players == 8);
    CHECK(res.manifest.invite_format.style == InviteStyle::UriWithFingerprint);
    CHECK(res.manifest.invite_format.supports_fingerprint);
    CHECK(res.manifest.safe_zones.zones.size() == 2u);
    CHECK(res.manifest.default_keys.at("quick_menu") == "F2");
    CHECK(res.manifest.features.radar);
}

static void test_type_errors_unknown_keys_and_versions() {
    // Unknown keys warn but succeed.
    const std::string with_unknown = R"({
        "schemaVersion": 1,
        "game_id": "orbit_run",
        "display_name": "Orbit Run",
        "protocol_version": 2,
        "max_players": 4,
        "extra_future_field": true
    })";
    const ManifestLoadResult unk = parse_overlay_manifest_json(with_unknown);
    CHECK(unk.ok);
    CHECK(has_diag(unk, DiagnosticSeverity::Warning, "extra_future_field"));

    // Wrong types name the exact offending key.
    const std::string bad_types = R"({
        "schemaVersion": 1,
        "game_id": "orbit_run",
        "display_name": "Orbit Run",
        "protocol_version": 1,
        "max_players": "eight",
        "safe_zones": [{"kind": "bottom_left_hud", "x": "bad", "y": 0.5, "w": 0.2, "h": 0.2}],
        "default_keys": {"quick_menu": 123}
    })";
    const ManifestLoadResult bad = parse_overlay_manifest_json(bad_types);
    CHECK(!bad.ok);
    CHECK(has_diag(bad, DiagnosticSeverity::Error, "max_players"));
    CHECK(has_diag(bad, DiagnosticSeverity::Error, "safe_zones[0].x"));
    CHECK(has_diag(bad, DiagnosticSeverity::Error, "default_keys.quick_menu"));

    // Newer major version refused with clear message.
    const std::string newer = R"({
        "schemaVersion": 2,
        "game_id": "orbit_run",
        "display_name": "Orbit Run",
        "protocol_version": 1,
        "max_players": 4
    })";
    const ManifestLoadResult ver = parse_overlay_manifest_json(newer);
    CHECK(!ver.ok);
    CHECK(has_diag(ver, DiagnosticSeverity::Error, "schemaVersion"));
    CHECK(!ver.diagnostics.empty() && ver.diagnostics[0].message.find("newer") != std::string::npos);

    // Invalid game_id and out-of-range max_players.
    const std::string bad_vals = R"({
        "schemaVersion": 1,
        "game_id": "Bad ID!",
        "display_name": "Orbit Run",
        "protocol_version": 1,
        "max_players": 99
    })";
    const ManifestLoadResult vals = parse_overlay_manifest_json(bad_vals);
    CHECK(!vals.ok);
    CHECK(has_diag(vals, DiagnosticSeverity::Error, "game_id"));
    CHECK(has_diag(vals, DiagnosticSeverity::Error, "max_players"));
}

static void test_size_depth_and_malformed_limits() {
    std::string oversized = "{\"schemaVersion\":1,\"pad\":\"";
    oversized.append(kMaxManifestFileBytes + 16u, 'a');
    oversized += "\"}";
    const ManifestLoadResult big = parse_overlay_manifest_json(oversized);
    CHECK(!big.ok);

    std::string nested;
    for (int i = 0; i < kMaxManifestJsonDepth + 4; ++i) nested += "{\"a\":";
    nested += "1";
    for (int i = 0; i < kMaxManifestJsonDepth + 4; ++i) nested += "}";
    const ManifestLoadResult deep = parse_overlay_manifest_json(nested);
    CHECK(!deep.ok);

    const ManifestLoadResult mal = parse_overlay_manifest_json("{\"schemaVersion\": 1,");
    CHECK(!mal.ok);
}

int main() {
    test_sample_manifest_file();
    test_type_errors_unknown_keys_and_versions();
    test_size_depth_and_malformed_limits();
    return failures == 0 ? 0 : 1;
}
