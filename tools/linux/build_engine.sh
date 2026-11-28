#!/usr/bin/env bash
# Build reviewed CyInstaller/CyUI source checkouts without altering either repo.
set -euo pipefail
root=$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")/../.." && pwd)
engine_source=$(realpath "${1:?CyInstaller source checkout}")
cyui_source=$(realpath "${2:?CyUI source checkout}")
build=$(realpath -m "${3:-$root/build/cyinstaller-engine-linux}")
python3 - "$root" "$engine_source" "$cyui_source" "$build" <<'PY'
from pathlib import Path
import json, subprocess, sys
root, engine, cyui, build = map(Path, sys.argv[1:])
assert build.is_relative_to(root/'build') and build != root/'build', 'Engine output must be below project build/.'
lock=json.loads((root/'.cyinstaller/engine.lock.json').read_text())
for source, revision in ((engine,lock['revision']),(cyui,lock['cyui_revision'])):
    assert subprocess.check_output(['git','-C',str(source),'rev-parse','HEAD'],text=True).strip()==revision, 'Wrong engine source revision.'
    subprocess.run(['git','-C',str(source),'diff','--exit-code','HEAD','--','CMakeLists.txt','cmake','src','include','assets','catalog'],check=True)
PY
cmake -S "$engine_source" -B "$build" -G Ninja -DCMAKE_BUILD_TYPE=Release \
  -DCYI_BUILD_TESTS=OFF -DCYI_BUILD_UI=ON -DFETCHCONTENT_SOURCE_DIR_CYUI="$cyui_source"
cmake --build "$build" -j2

