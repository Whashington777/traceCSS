import pathlib
import shutil
import subprocess
import tarfile

root = pathlib.Path(__file__).resolve().parents[1]
out = root / 'dist'
out.mkdir(exist_ok=True)
source = out / 'traceCSS-source'
release = out / 'traceCSS-linux-x64'
for folder in (source, release):
    if folder.exists():
        shutil.rmtree(folder)
    folder.mkdir()
for name in ('src', 'tests', 'tools', 'vendor'):
    shutil.copytree(root / name, source / name, ignore=shutil.ignore_patterns('graft', '__pycache__', '*.pyc', '.git', 'build'))
for name in ('examples', 'docs', '.github'):
    unused = source / 'vendor/portfolio/thirdparty/imgui-current' / name
    if unused.exists():
        shutil.rmtree(unused)
for name in ('CMakeLists.txt', 'README.md', '.gitignore'):
    shutil.copy2(root / name, source / name)
subprocess.run(['cmake', '--install', str(root / 'build'), '--prefix', str(release)], check=True)
for binary in (release / 'lib').iterdir():
    subprocess.run(['strip', '--strip-unneeded', str(binary)], check=True)
launcher = release / 'TraceCSS'
launcher.write_text('#!/bin/sh\ncd -- "$(dirname -- "$0")/lib" || exit 1\nexec ./tracecss-loader "$@"\n')
launcher.chmod(0o755)
(release / 'README.txt').write_text('Linux x64. Start Steam, then double-click TraceCSS and choose Run.\nUse Launch CS:S + connect. Insert toggles the menu.\nRequires X11/XWayland, OpenGL, FreeType and the installed CS:S/Steam Sniper runtime.\n')
for folder in (source, release):
    with tarfile.open(out / (folder.name + '.tar.gz'), 'w:gz') as archive:
        archive.add(folder, arcname=folder.name)
print(out)
