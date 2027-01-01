# C ABI and C++17 Wrapper

`psynet-ui` exposes a stable C ABI in [`include/psynet_ui/c_api.h`](../include/psynet_ui/c_api.h) and a header-only C++17 RAII wrapper in [`include/psynet_ui/c_api_cpp.h`](../include/psynet_ui/c_api_cpp.h). Games written in C or compiled with a different C++ compiler or standard library can link against `psynet_ui::c_shared` (or `psynet_ui::c_static`) without sharing C++ types or exception handling.

## Versioning Policy

- The ABI version lives in `PSYNET_UI_C_ABI_MAJOR`, `PSYNET_UI_C_ABI_MINOR`, and `PSYNET_UI_C_ABI_PATCH` (`0.1.0` today).
- Major version stays at `0` until both initial game integrations (Brain Tumbler, [#25](https://github.com/coreydwillis/psynet-ui/issues/25), and DCotE, [#26](https://github.com/coreydwillis/psynet-ui/issues/26)) have used it.
- Callers pass `PSYNET_UI_C_ABI_VERSION` to `psynet_ui_create()`. The library accepts callers with the same major version and `header_minor <= library_minor`.
- A mismatch (version `0`, different major version, or newer minor version) returns `PSYNET_UI_ERR_VERSION_MISMATCH` and leaves `*out_ctx` as `NULL`.

## Extensible Structs

Every public struct except the fixed-layout value primitive `psynet_ui_str_view` starts with:

```c
uint32_t struct_size;
uint32_t struct_version;
```

- Always zero-initialize structs and set `struct_size = (uint32_t)sizeof(T)` and `struct_version = PSYNET_UI_STRUCT_VERSION_1`.
- When an older header passes a smaller struct to a newer library, omitted trailing fields receive defaults and output structs are never written past the caller's `struct_size`.
- Arrays of versioned structs are stepped by the first element's validated `struct_size`, and every element in the array must match that size.
- Callers walking `psynet_ui_draw_list_view::commands` should step by `command_stride` bytes per command rather than indexing directly with `sizeof(psynet_ui_draw_cmd)`.

## Plain Types Only

The C header includes only `<stddef.h>` and `<stdint.h>`. It uses fixed-width integers, `size_t`, `float`, and `psynet_ui_str_view` (`data` + `length`). It avoids `bool`, `_Bool`, `int`, `long`, C `enum` types, C++ types, and `static inline` functions.

## Ownership and Lifetimes

- **Inputs:** All input pointers and UTF-8 slices are borrowed only for the duration of the call. Input UTF-8 slices do not need a NUL terminator. When `length == 0`, `data` may be `NULL`.
- **Outputs:** Strings returned by `psynet_ui_last_error()`, `psynet_ui_draw_cmd::text` / `role`, and `psynet_ui_action_status` (plus the draw command array from `psynet_ui_build_frame()`) are borrowed from the context and guaranteed NUL-terminated at `data[length]`. They remain valid until the next mutating call or `psynet_ui_build_frame()` on the same context, or `psynet_ui_destroy()`.
- **Error names:** `psynet_ui_result_string()` returns a static string literal that never expires.

## Calling Convention and Errors

- Every exported function and every callback typedef uses `PSYNET_UI_CALL` (`__cdecl` on Windows x86 and x64, empty elsewhere).
- Every callback accepts a `void* user_data` pointer.
- No C++ exception ever leaves a C ABI function. Errors return a `psynet_ui_result` code, and `psynet_ui_last_error()` provides readable UTF-8 text when a context exists.

## Allocator and Log Callbacks

- `alloc_fn` and `free_fn` in `psynet_ui_create_desc` must either both be `NULL` or both be non-`NULL`.
- When supplied, they allocate and free the opaque `psynet_ui_context` handle plus the C ABI frame command buffer and string arena. Internal C++ containers inside `psynet_ui::core` still use default C++ allocation until [#22](https://github.com/coreydwillis/psynet-ui/issues/22) tracks every allocation.
- `log_fn` receives UTF-8 messages whenever `level >= min_log_level`.

## Threading Rules

- `psynet_ui_abi_version()` and `psynet_ui_result_string()` are stateless and safe from any thread.
- There is no global mutable state. Independent `psynet_ui_context` handles may run concurrently on different threads.
- A single `psynet_ui_context` has no internal locking: calls on the same handle must be externally synchronized (typically the UI/render thread).
- Action and host service callbacks run synchronously on the calling thread and must not block or re-enter the same context.

## Static vs Shared Linking and Symbol Hiding

| Target | Linkage | Notes |
| :--- | :--- | :--- |
| `psynet_ui::c_static` | Static library | Compiles `src/c_api/c_api.cpp` with hidden visibility and links `psynet_ui::core` privately |
| `psynet_ui::c_shared` | Shared library (`psynet_ui_c`) | Exports only `psynet_ui_*` symbols (MSVC `dllexport`, Linux `src/c_api/exports.map`, macOS `-exported_symbol,_psynet_ui_*`) |
| `psynet_ui::c_cpp` | Header-only `INTERFACE` | Provides `include/psynet_ui/c_api_cpp.h`, depending only on `c_api.h` and C++17 stdlib |

On Linux and macOS, `ctest` runs [`tools/check_shared_exports.py`](../tools/check_shared_exports.py) against the built shared library to confirm every API function is exported and no unexpected symbols leak.

## ABI Change Guard

[`tools/check_c_abi.py`](../tools/check_c_abi.py) hashes the normalized declaration surface of `include/psynet_ui/c_api.h` (ignoring comments and the three version-number macros) and records it in [`schemas/c-abi-lock.json`](../schemas/c-abi-lock.json).

- `python3 tools/check_repository.py` verifies the header matches `schemas/c-abi-lock.json`.
- Pull request CI runs `python3 tools/check_c_abi.py --base-ref origin/<base>` and fails if declarations change without bumping `PSYNET_UI_C_ABI_MAJOR`, `MINOR`, or `PATCH`.
- When intentionally changing the ABI: bump the version in both `include/psynet_ui/c_api.h` and `include/psynet_ui/version.h`, then run `python3 tools/check_c_abi.py --update`.

## Examples

### C99

```c
#include "psynet_ui/c_api.h"
#include <string.h>

int run_frame(void) {
    psynet_ui_context* ctx = NULL;
    psynet_ui_frame_desc fd;
    psynet_ui_draw_list_view view;

    if (psynet_ui_create(PSYNET_UI_C_ABI_VERSION, NULL, &ctx) != PSYNET_UI_OK) {
        return 1;
    }

    memset(&fd, 0, sizeof(fd));
    fd.struct_size = (uint32_t)sizeof(fd);
    fd.struct_version = PSYNET_UI_STRUCT_VERSION_1;
    fd.screen_w = 1280;
    fd.screen_h = 720;
    fd.ui_scale_percent = 100;

    memset(&view, 0, sizeof(view));
    view.struct_size = (uint32_t)sizeof(view);
    view.struct_version = PSYNET_UI_STRUCT_VERSION_1;

    if (psynet_ui_build_frame(ctx, &fd, &view) != PSYNET_UI_OK) {
        psynet_ui_destroy(ctx);
        return 1;
    }

    psynet_ui_destroy(ctx);
    return 0;
}
```

### C++17 Wrapper

```cpp
#include "psynet_ui/c_api_cpp.h"

int run_frame_cpp() {
    psynet_ui::c_api::CreateOptions opts;
    psynet_ui::c_api::Context ctx;
    if (psynet_ui::c_api::Context::create(opts, ctx) != PSYNET_UI_OK) {
        return 1;
    }

    psynet_ui_draw_list_view view{};
    if (ctx.build_frame(1280, 720, view) != PSYNET_UI_OK) {
        return 1;
    }
    return 0;
}
```

## Related Articles

- [Architecture](architecture.md)
- [Input, Hints, and Controller Keyboard](input.md)
- [Manifest and Session](manifest-and-session.md)
- [Theming](theming.md)
