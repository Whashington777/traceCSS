# traceCSS

Linux x64 loader and internal CS:S interface. Tested build profile: 25338318.

Download and extract the Linux release, start Steam, then double-click **TraceCSS**
and choose **Run**. Press **Launch CS:S + connect**. **Insert** toggles the menu.
The game must be closed before launching it from the loader.

Requires installed CS:S, Steam Sniper runtime, X11/XWayland, OpenGL and FreeType.
No sudo is required. Local no-spread supports bot games over loopback only.
Game updates can invalidate the supported binary profile.

## Build

```sh
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release -DBUILD_TESTING=ON
cmake --build build -j 4
ctest --test-dir build --output-on-failure
python3 tools/package.py
```

The source archive and runnable Linux package are generated in `dist/`.
The release launcher locates its bundled files relative to itself.
Third-party components retain their license notices.

Trigger: Aim → Targeting → Trigger (crosshair), disabled by default. A direct shot-mask trace must hit a live enemy in the current snapshot; teammates, empty traces, solids and the open menu do not activate attack. Uses the outgoing view plus punch.

Current compatibility: Steam build27426680 is not supported by the legacy25338318 profile. Updated binaries must be revalidated before runtime hooks can be installed. The loader stops waiting after a profile error; exact installed fingerprints are written to launch-last.log.
