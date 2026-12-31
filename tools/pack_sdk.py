#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""Packs this folder, with the built mods in dist/, into GravityAPI_SDK_<version>.zip beside it. Run tools/build.sh first."""
import json, zipfile
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
version = json.loads((ROOT / 'runtime/manifest.json').read_text())['version']
name = f'GravityAPI_SDK_{version}'
out = ROOT.parent / f'{name}.zip'
n = 0
with zipfile.ZipFile(out, 'w', zipfile.ZIP_DEFLATED, compresslevel=9) as z:
    for f in sorted(ROOT.rglob('*')):
        r = f.relative_to(ROOT)
        if not f.is_file() or {'build', '__pycache__', '.git'} & set(r.parts) or (r.parts[0] == 'dist' and f.suffix not in ('.levipack', '.so')): continue
        i = zipfile.ZipInfo(f'{name}/{r}', (2026, 12, 30, 0, 0, 0))
        i.compress_type = zipfile.ZIP_DEFLATED
        i.external_attr = (0o755 if f.suffix in ('.sh', '.py') else 0o644) << 16
        z.writestr(i, f.read_bytes())
        n += 1
print(f'{out}: {n} files, {out.stat().st_size // 1024} KiB')
