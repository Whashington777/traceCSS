# traceCSS

![Platform](https://img.shields.io/badge/platform-Linux%20x86__64-blue?style=flat-square)
![Language](https://img.shields.io/badge/C%2B%2B-CMake%20%2B%20Ninja-00599C?style=flat-square&logo=cplusplus&logoColor=white)
![UI](https://img.shields.io/badge/UI-Dear%20ImGui%20%2B%20OpenGL-222222?style=flat-square)
![Tests](https://img.shields.io/badge/tests-CTest-2ea043?style=flat-square)

Native **Linux x64** loader, runtime hook layer, and internal **Dear ImGui** overlay for **Counter-Strike: Source** (Steam Sniper runtime). Built with modern C++ and CMake/Ninja, with no `sudo` required and a full unit/integration test suite running against local fixtures.

## Highlights

- **Dedicated Linux loader & bootstrap (`loader.cpp`, `inject.cpp`)** — validates target binary fingerprints before attaching, stops cleanly on profile mismatch, and writes diagnostics to `launch-last.log`.
- **Internal OpenGL / SDL overlay (`internal.cpp`, `xwindow.cpp`, `sdl_symbols.hpp`)** — X11/XWayland window integration with Dear ImGui (`Insert` toggles the menu).
- **Low-level runtime helpers (`code_hook.hpp`, `libc_compat.cpp`, `source.cpp`)** — ABI-aware symbol resolution, inline hooking, Source engine integration, and `libstdc++`/`glibc` compatibility layer.
- **Training & input modules (`training.cpp`, `recoil_return.hpp`, `clip.hpp`)** — local bot-game no-spread over loopback, recoil return helpers, and optional crosshair trigger (disabled by default; verifies direct shot-mask trace against a live enemy in the current snapshot).
- **Automated test suite (`tests/`)** — CTest coverage for core logic, ABI checks, hook patching, injection host, SDL symbols, profile validation, and internal rendering against mock client/engine fixtures.

## Tech Stack

| Layer | Technology |
| --- | --- |
| Core & Runtime | C++, Linux x64, POSIX / `dlopen` / inline hooks |
| Rendering & UI | OpenGL, Dear ImGui, FreeType, `stb_image` |
| Windowing / Platform | X11 / XWayland, SDL2, Steam Sniper runtime |
| Build & Packaging | CMake, Ninja, Python 3 (`tools/package.py`) |
| Testing | CTest, mock client/engine fixtures, Python ABI probe |

## Project Structure

```text
traceCSS/
├── CMakeLists.txt
├── src/
│   ├── loader.cpp               # Entry launcher & binary profile guard
│   ├── inject.{hpp,cpp}         # Process launch & library loading
│   ├── internal.{hpp,cpp}       # In-process overlay & frame hooks
│   ├── internal_screenshot.cpp  # Offscreen / frame capture helper
│   ├── runtime.cpp              # Runtime lifecycle & feature dispatch
│   ├── source.{hpp,cpp}         # Source engine interfaces & snapshots
│   ├── training.{hpp,cpp}       # Local loopback training utilities
│   ├── code_hook.hpp            # Inline hooking primitives
│   ├── sdl_symbols.hpp          # Dynamic SDL symbol lookup
│   ├── libc_compat.{hpp,cpp}    # Runtime symbol compatibility
│   ├── xwindow.{hpp,cpp}        # X11 / XWayland window utilities
│   ├── protocol.hpp             # Loader ↔ internal IPC protocol
│   ├── clip.hpp                 # Angle/vector clamping helpers
│   └── recoil_return.hpp        # Recoil recovery calculation
├── tests/                       # 16 unit, ABI, hook & fixture tests
├── tools/
│   └── package.py               # Release archive bundler -> dist/
└── vendor/
    └── portfolio/               # Vendored ImGui framework, fonts & stb
```

## Requirements

- Linux x86_64 with X11 or XWayland
- CMake, Ninja, C++ compiler, OpenGL, FreeType
- Python 3 (for packaging and ABI check scripts)
- Counter-Strike: Source via Steam Sniper runtime *(for live runs)*

## Build & Test

```bash
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release -DBUILD_TESTING=ON
cmake --build build -j 4
ctest --test-dir build --output-on-failure
python3 tools/package.py
```

`tools/package.py` generates the source archive and runnable Linux package inside `dist/`.

## Usage

1. Extract the packaged release from `dist/` and start Steam.
2. Close Counter-Strike: Source if it is already running.
3. Launch **TraceCSS**, choose **Run**, and click **Launch CS:S + connect**.
4. Press **`Insert`** in-game to toggle the overlay menu.

## Compatibility Notes

- **Tested profile:** Steam build `25338318`.
- **Known mismatch:** Steam build `27426680` is not supported by the legacy `25338318` profile — updated binaries must be revalidated before runtime hooks are installed.
- **Trigger behavior:** Located at *Aim → Targeting → Trigger (crosshair)* and disabled by default. Only fires when a direct shot-mask trace hits a live enemy in the current snapshot (ignores teammates, empty traces, solids, and when the menu is open).
- **Local loopback scope:** Local no-spread is limited to bot games over loopback only.

> Third-party components in `vendor/` retain their respective licenses.
