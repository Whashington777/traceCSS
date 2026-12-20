# traceCSS

![Platform](https://img.shields.io/badge/platform-Linux%20x86__64-blue?style=flat-square)
![Language](https://img.shields.io/badge/C%2B%2B-CMake%20%2B%20Ninja-00599C?style=flat-square&logo=cplusplus&logoColor=white)
![UI](https://img.shields.io/badge/UI-Dear%20ImGui%20%2B%20OpenGL-222222?style=flat-square)
![Tests](https://img.shields.io/badge/tests-16%20CTest%20targets-2ea043?style=flat-square)

Native **Linux x64** process loader, inline x86_64 hooking library, shared-memory IPC layer, and **Dear ImGui** OpenGL overlay built for Counter-Strike: Source running inside Steam's **Sniper** container runtime.

This repo focuses on practical Linux systems engineering: loading a modern C++ shared object into an older glibc runtime without `sudo`, guarding against ABI/build drift, patching live x86_64 code safely with trampolines, communicating across processes via robust POSIX shared memory, and testing the whole stack against local mock fixtures.

## How It Works (Architecture & Linux Gotchas)

### 1. Inline x86_64 Detour Hooks (`src/code_hook.hpp`)
- Uses a **15-byte absolute indirect jump** (`FF 25 00 00 00 00 <64-bit addr>` + `NOP`) so replacement functions work regardless of 2 GB RIP-relative distance.
- Compares all 15 bytes at the target address against expected prologue bytes before modifying anything — refuses to patch on mismatch.
- Allocates an anonymous trampoline page (`mmap` RW → copy displaced 15 bytes + jump-back → `mprotect` RX).
- Computes page-aligned bounds covering the full 15-byte write (handling patches that straddle a page boundary), temporarily marks target pages `PROT_READ | PROT_WRITE | PROT_EXEC`, writes the detour, and restores `PROT_READ | PROT_EXEC`.

### 2. Steam Sniper glibc Compatibility (`src/libc_compat.hpp`)
A `.so` compiled on a rolling-release distro (e.g. Arch Linux) normally picks up newer symbol versions like `GLIBC_2.38` (`__isoc23_sscanf`), `GLIBC_2.34` (`dlopen`, `pthread_create`, `shm_open`), or newer `libm` versions — and fails to load inside Steam's older Sniper runtime.
- Pins required libc/libm/pthread/rt symbols via inline `.symver` directives to **`GLIBC_2.2.5`** (and `pthread_mutex_consistent` to **`GLIBC_2.12`**).
- Verified automatically by `tests/check_steam_abi.py` and `tests/abi_probe.cpp`.

### 3. Safe SDL2 Symbol Resolution (`src/sdl_symbols.hpp`)
- Resolves SDL2 entry points via `dlsym(RTLD_DEFAULT, name)` first.
- Falls back to `dlopen("libSDL2-2.0.so.0", RTLD_NOW | RTLD_NOLOAD)` so it attaches to the already-loaded SDL2 instance instead of accidentally loading a second copy into the process.

### 4. Versioned POSIX Shared-Memory IPC (`src/protocol.hpp`)
- Loader and internal library share a single structured segment over `shm_open`:
  - Header checks: 64-bit `magic`, `protocol_version`, `bytes`, `game_pid`, `owner_uid`, and `heartbeat_ns`.
  - Synchronization: `pthread_mutex_t` with `pthread_mutex_consistent` recovery if one side exits unexpectedly.
  - Payload: `Config` flags, lifecycle `State`, and a `Snapshot` buffer (view/projection matrix, angles, frame/command counters, up to 128 entities).

### 5. Build Fingerprint Validation & Diagnostics
- Verifies target binary fingerprints before installing any hooks.
- Stops cleanly and logs installed fingerprints to `launch-last.log` if an update invalidates the expected profile (e.g. Steam build `27426680` is intentionally rejected by the legacy `25338318` profile).

## Project Structure

```text
traceCSS/
├── CMakeLists.txt
├── src/
│   ├── loader.cpp               # Launcher & profile guard
│   ├── inject.{hpp,cpp}         # Target discovery, launch & library loading
│   ├── internal.{hpp,cpp}       # In-process Dear ImGui overlay & frame hooks
│   ├── internal_screenshot.cpp  # Offscreen frame capture helper
│   ├── runtime.cpp              # Runtime lifecycle & feature dispatch
│   ├── source.{hpp,cpp}         # Engine interface binding & snapshot capture
│   ├── training.{hpp,cpp}       # Loopback bot-game training helpers
│   ├── code_hook.hpp            # 15-byte x86_64 detour + trampoline
│   ├── sdl_symbols.hpp          # RTLD_DEFAULT / RTLD_NOLOAD SDL2 resolver
│   ├── libc_compat.{hpp,cpp}    # .symver pinning for Steam Sniper runtime
│   ├── xwindow.{hpp,cpp}        # X11 / XWayland window utilities
│   ├── protocol.hpp             # Shared-memory IPC structs & versioning
│   ├── clip.hpp                 # Angle / vector clamping helpers
│   └── recoil_return.hpp        # Recoil recovery calculation
├── tests/                       # 16 unit, ABI, hook & mock-host tests
├── tools/
│   └── package.py               # Release bundler -> dist/
└── vendor/
    └── portfolio/               # Vendored Dear ImGui framework, fonts & stb
```

## Tech Stack

| Layer | Technology |
| --- | --- |
| Core & Runtime | C++, Linux x86_64, POSIX `shm_open`, `pthread`, `mmap`/`mprotect`, `dlopen` |
| Hooking & ABI | 15-byte x86_64 trampoline detours, `.symver` glibc pinning |
| Rendering & UI | OpenGL, Dear ImGui, FreeType, `stb_image` |
| Windowing | X11 / XWayland, SDL2 |
| Build & Packaging | CMake, Ninja, Python 3 (`tools/package.py`) |
| Testing | CTest (16 targets), mock `fixture_client`/`fixture_engine`, `injection_host` |

## Build & Test

No `sudo` is required to build or run the test suite.

```bash
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release -DBUILD_TESTING=ON
cmake --build build -j 4
ctest --test-dir build --output-on-failure
python3 tools/package.py
```

The test suite exercises hooking, ABI compatibility, shared-memory IPC, SDL resolution, profile checks, and overlay rendering against local mock fixtures (`fixture_client.cpp`, `fixture_engine.cpp`, `injection_host.cpp`) without requiring the game.

## Running Against a Target Build

1. Extract the packaged release from `dist/` and start Steam.
2. Close CS:S if it is already running.
3. Launch **TraceCSS**, choose **Run**, and click **Launch CS:S + connect**.
4. Press **`Insert`** in-game to toggle the overlay menu.

### Compatibility & Scope Notes
- Tested binary profile: Steam build **`25338318`** (build `27426680` is rejected until revalidated).
- Crosshair trigger (*Aim → Targeting → Trigger*) is disabled by default and requires a direct shot-mask trace hit on a live enemy in the current snapshot.
- Local no-spread applies strictly to bot games over loopback.
- Third-party components in `vendor/` retain their original licenses.
