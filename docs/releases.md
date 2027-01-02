# Versioned Releases and Pinning

`psynet-ui` publishes versioned GitHub Releases so games can pin an exact version and SHA-256 hash, upgrade when ready, and roll back cleanly.

## Compatibility Matrix

| `psynet-ui` Version | C ABI Version | Theme Schema | Hosting Options Pin (`Psylaunch`) | Minimum OS / Runtime |
| :--- | :--- | :--- | :--- | :--- |
| `0.1.0` (`b79fc37`) | `0.1.0` (`c-abi-lock.json`) | `1` | `v0.1.0` (`49f0c87`) | Windows 10 (MSVC 2022, x86/x64), Linux glibc 2.35+ (32/64-bit), macOS 13+ |

Keep old C ABI calls working for at least one minor version once major version `1` is reached. During `0.x`, `tools/check_c_abi.py` enforces declaration hashing and requires a version bump whenever `include/psynet_ui/c_api.h` changes.

## Release Workflow

You can cut a release either by pushing a tag matching `v*` (for example `v0.1.0`) or by running [`.github/workflows/release.yml`](../.github/workflows/release.yml) via `workflow_dispatch`:

```sh
gh workflow run release.yml --ref main -f create_release=true
# Or pass an explicit version matching include/psynet_ui/version.h:
gh workflow run release.yml --ref main -f version=0.1.0 -f create_release=true
```

When `create_release=true` (or on a `v*` tag push), the workflow:

1. Verifies repository rules, string catalog, Psylaunch schema pin, and C ABI lock.
2. Builds and runs the full test suite (including `test_backend_parity` and `test_perf_and_budget`) on:
   - Windows x86 and x64
   - Linux 32-bit and 64-bit
   - macOS
3. Packages each platform archive with:
   - `include/` headers
   - Built static and shared libraries (`psynet_ui_core`, `psynet_ui_c`, `psynet_directory`, `psynet_ui_gl21`, `psynet_ui_d3d9`)
   - Default and example themes (`themes/`)
   - String catalogs (`strings/`)
   - Bundled font and license files (`LICENSE`, `THIRD_PARTY.md`, `third_party/fonts/`)
4. Publishes `SHA256SUMS.txt` alongside all archives in the GitHub Release.
5. macOS libraries are **not** signed here; each game signs them in its own release build.

## Pinning with CMake `FetchContent`

```cmake
include(FetchContent)
FetchContent_Declare(
    psynet_ui
    URL "https://github.com/coreydwillis/psynet-ui/archive/refs/tags/v0.1.0.tar.gz"
    URL_HASH "SHA256=<replace-with-release-sha256>"
)
set(PSYNET_UI_BUILD_TESTS OFF CACHE BOOL "" FORCE)
set(PSYNET_UI_BUILD_TOOLS OFF CACHE BOOL "" FORCE)
FetchContent_MakeAvailable(psynet_ui)
target_link_libraries(my_game PRIVATE psynet_ui::core psynet_ui::d3d9)
```

## Non-CMake Integration (DCotE)

DCotE's Windows build invokes `cl.exe` from PowerShell without CMake. Consume the prebuilt Windows x86 release archive (`psynet-ui-vX.Y.Z-windows-x86.zip`) and link `psynet_ui_c.lib` / `psynet_ui_c.dll` against `include/psynet_ui/c_api.h` (or `include/psynet_ui/c_api_cpp.h`). Verify the archive hash against `SHA256SUMS.txt` before unpacking.

## Downstream Rollout

- After a release is published, open a **draft** pull request in each game repository updating the version and SHA-256 hash. Never auto-merge.
- [`.github/workflows/downstream-weekly.yml`](../.github/workflows/downstream-weekly.yml) runs weekly (and on `workflow_dispatch`) to build a minimal CMake consumer against `main` and check repository/C ABI rules (`#24`, `#25`, `#26`).
