# Direct3D 9 Backend

`D3d9Backend` ([`include/psynet_ui/d3d9_backend.h`](../include/psynet_ui/d3d9_backend.h)) renders the shared `DrawList` through `TriangleHandoff`, replacing legacy GDI text (`CreateFont`, `TextOut`, `DrawText`) so Windows overlays match OpenGL 2.1, Metal, and Vulkan.

## Design

- **Shared geometry and text:** consumes `TriangleHandoffFrame` directly. No layout, colors, or font logic live in the backend.
- **Half-pixel offset:** shifts vertices by `(-0.5, -0.5)` so Direct3D 9 texel centers align with pixel centers for crisp text and 1px lines.
- **State block save/restore:** calls `capture_state_block()` before touching device state and `apply_and_release_state_block()` after drawing.
- **Device variants:** uses `D3d9TexturePool::Managed` for `IDirect3DDevice9` and `D3d9TexturePool::DefaultDynamic` for `IDirect3DDevice9Ex` (where `D3DPOOL_MANAGED` is forbidden).
- **Device loss and reset:** call `on_device_lost()` before `Reset` and `on_device_reset()` after `Reset` succeeds. While lost, `render()` is a no-op and all textures are released.
- **Per-frame deduplication:** pass a monotonic `frame_id` so games that call `Present` more than once per frame do not double-draw the overlay.
- **No GDI text:** zero `CreateFont`, `TextOut`, or `DrawText` calls exist in the backend.

## Legacy Fallback Window Rationale

Before removing the old layered popup window (`UpdateLayeredWindow`) in game integrations, keep it only as an opt-in fallback when a game cannot expose a Direct3D 9 hook (for example, strict external capture tools). It must follow the host window position, display, and DPI scaling, and must never steal focus (`WS_EX_NOACTIVATE | WS_EX_LAYERED | WS_EX_TRANSPARENT`).

## Testing Status

- **Tried:** cross-platform mock adapter tests (`tests/test_d3d9_backend.cpp`) verifying half-pixel offset, `D3DCOLOR` packing, state block capture/release balance, `D3D9` vs `D3D9Ex` texture pool selection, frame deduplication, and 1,000 device-loss/reset cycles with zero leaks.
- **Not tried yet:** real Windows `IDirect3DDevice9`/`IDirect3DDevice9Ex` device adapter execution inside games, ReShade, dgVoodoo, DXVK, Wine, or CrossOver (tracked in `#25` and `#26`).
