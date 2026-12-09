# `lib/` — Drop-In Static and Import Libraries

This directory is designed for third-party compiled libraries. Drop pre-compiled static libraries or shared library import files here—the build system automatically discovers, indexes, and links them with zero configuration.

Includes [`lib/.clang-format`](.clang-format) (`DisableFormat: true`) matching `C-Template` so any headers or files dropped alongside libraries here are never modified by `clang-format`.

---

## Supported Library Formats

| Platform | Static Libraries | Import / Shared Libraries |
|---|---|---|
| **Windows** | `.a`, `.lib` | `.dll.a`, `.lib` |
| **Linux** | `.a` | `.so` |
| **macOS** | `.a` | `.dylib` |

---

## How It Works

1. **Recursive Library Search**:
   - The Makefile recursively inspects `lib/` and all subdirectories (excluding `cmake` and `pkgconfig` metadata folders) and adds them to `-L`.
2. **Zero-Configuration Auto-Linking (`AUTO_LINK = 1`)**:
   - Wraps detected libraries in `-Wl,--start-group <libraries> -Wl,--end-group` on Windows/Linux for order-independent symbol resolution.
   - Prefers shared/import libraries (`.dll.a`, `.so`, `.dylib`) over `.a` when both exist.
   - Uses `-Wl,--as-needed` so unused archives are stripped cleanly.
3. **Automatic Runtime Copying**:
   - Any `.dll`, `.so`, or `.dylib` placed in `lib/` (or `bin/`) is copied into `build/<mode>/bin/`.

---

## `FALLBACK_LDLIBS` vs. `LDLIBS` in `config.mk`

- **`PKG_CONFIG_PACKAGES`** (`vulkan glfw3` by default): Resolved first via `pkg-config`.
- **`FALLBACK_LDLIBS`**: Used automatically if `pkg-config` fails (e.g., `-lvulkan-1 -lglfw3 -lgdi32` on Windows).
- **`LDLIBS`**: Always appended to the linker line even when `pkg-config` succeeds (useful for extra OS libraries like `-lws2_32` or `-lm`).

---

## Verifying Discovered Libraries

Run `make info` and inspect the `Library dirs:`, `Auto-linked:`, and `LDLIBS:` lines.
