# Changelog

All notable changes to `psynet-ui` are listed here. Each release notes any action required from game developers.

## Unreleased

### Added
- `psynet_ui::core` headless layout, theming, bundled Liberation Mono font (`stb_truetype`), UTF-8 sanitizer, invite/secret protection, string catalog (`en`, `qps-ploc`), Quick Menu, Rules Viewer, Rules Popup, Chat/Slash Commands, HUD Controller, Lobby Panels (Join/Code/Details/Password/Servers/Host/Profile/Characters), Single-Player preset, Radial Wheel, Theme Settings UI, and Accessibility presets.
- Stable C ABI (`include/psynet_ui/c_api.h`) and header-only C++17 wrapper (`include/psynet_ui/c_api_cpp.h`), locked by `tools/check_c_abi.py`.
- Optional `psynet_directory` library (`LIST3`, `LOOKUP3`, `PING`, `MENU`/`MENU_LEAVE`, C ABI, contract tests against `psynet-server` `v2.9.0`).
- Optional `psynet_ui_gl21` OpenGL 2.1 backend with full GL state save/restore, extension gating, HiDPI, sRGB, context loss handling, and Mesa EGL smoke test.
- `TriangleHandoff` textured triangle handoff API for Metal and Vulkan hosts, with reference examples in `examples/`.
- Optional `psynet_ui_d3d9` Direct3D 9 backend reusing `TriangleHandoff` with `-0.5px` offset, state block save/restore, `IDirect3DDevice9`/`IDirect3DDevice9Ex` pool selection, device reset, and frame deduplication.
- Cross-backend parity CI gate (`test_backend_parity`) and performance/memory/zero-allocation gate (`test_perf_and_budget`).
- Headless `psynet_ui_showcase` tool for inspecting panels, themes, scales, languages, input devices, and simulated network stress.
- Release workflow (`.github/workflows/release.yml`) packaging headers, libraries, default theme, bundled font, licenses, and SHA-256 checksums.

### Action for Game Developers
- Pin a release tag and SHA-256 hash using CMake `FetchContent` or the prebuilt release archives documented in [docs/releases.md](docs/releases.md).
- Keep the C ABI major version at `0` until both Brain Tumbler and DCotE complete migration.

## 0.1.0 - Initial Bootstrap

- Repository scaffolding, MIT license, architecture/theming docs, and CI matrix (Windows x86/x64, Linux 32/64, macOS).
