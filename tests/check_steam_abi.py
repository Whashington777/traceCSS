"""Load only our plugin using locally installed Steam runtime dependencies.
Does not launch a game, change Steam files, or modify host library paths.
"""
import pathlib
import subprocess
import sys

build = pathlib.Path(sys.argv[1]).resolve()
steam = pathlib.Path.home() / '.local/share/Steam/steamapps/common/SteamLinuxRuntime_sniper'
roots = sorted(steam.glob('sniper_platform_*/files/lib/x86_64-linux-gnu'))
if not roots:
    print('SKIP: Steam Sniper runtime not installed')
    sys.exit(77)
root = roots[-1]
stage = build / 'steam-abi'
stage.mkdir(exist_ok=True)
patterns = {
    'libc.so.6': 'libc-*.so', 'libdl.so.2': 'libdl-*.so',
    'libpthread.so.0': 'libpthread-*.so', 'librt.so.1': 'librt-*.so',
    'libm.so.6': 'libm-*.so', 'libstdc++.so.6': 'libstdc++.so.6.*',
    'libgcc_s.so.1': 'libgcc_s.so.1',
}
for name, pattern in patterns.items():
    matches = sorted(root.glob(pattern))
    if not matches:
        print(f'SKIP: missing {name} in Steam runtime')
        sys.exit(77)
    dest = stage / name
    if dest.is_symlink():
        dest.unlink()
    elif dest.exists():
        raise RuntimeError(f'Refusing to replace non-symlink: {dest}')
    dest.symlink_to(matches[-1])
loaders = sorted(root.glob('ld-*.so'))
if not loaders:
    sys.exit(77)
result = subprocess.run([str(loaders[-1]), '--library-path', str(stage), str(build / 'abi-probe')])
sys.exit(result.returncode)
