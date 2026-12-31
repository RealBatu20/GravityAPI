#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""package.py <source folder> <NDK> [libpreloader.so]
Finds every manifest.json below the source folder, checks the library built for it and writes dist/<Name>_<version>.levipack
and dist/lib<Name>_<version>_arm64.so."""
import json, struct, subprocess, sys, tempfile, zipfile
from pathlib import Path

SRC, NDK = Path(sys.argv[1]).resolve(), Path(sys.argv[2])
HOST = Path(sys.argv[3]).read_bytes() if len(sys.argv) > 3 else None
STAMP = (2026, 12, 30, 0, 0, 0)
bad = []

def check(so, manifest):
    """What makes LeviLauncher refuse or crash a library, found before it is on a phone."""
    def need(ok, text):
        if not ok: bad.append(f'{manifest["name"]}: {text}')
    need(manifest['type'] == 'preload-native' and manifest['entry'] == f'lib{manifest["name"]}.so', 'manifest type or entry')
    need(so[:6] == b'\x7fELF\x02\x01' and struct.unpack_from('<H', so, 18)[0] == 183, 'not an arm64 library')
    phoff, phn = struct.unpack_from('<Q', so, 32)[0], struct.unpack_from('<H', so, 56)[0]
    segs = [struct.unpack_from('<IIQQQQQQ', so, phoff + i * 56) for i in range(phn)]
    loads = [s for s in segs if s[0] == 1]
    need(all(s[7] >= 16384 for s in loads), 'not aligned for 16 KiB pages')
    off = lambda v: next(v - s[3] + s[2] for s in loads if s[3] <= v < s[3] + s[5])
    dyn = next(s for s in segs if s[0] == 2)
    tags = [struct.unpack_from('<QQ', so, dyn[2] + i * 16) for i in range(dyn[5] // 16)]
    strings = off(next(v for k, v in tags if k == 5))
    text = lambda n: so[strings + n:so.index(b'\0', strings + n)].decode()
    libs = {text(v) for k, v in tags if k == 1}
    need(libs <= {'libpreloader.so', 'liblog.so', 'libm.so', 'libdl.so', 'libc.so'}, f'needs other libraries: {libs}')
    shoff, shn = struct.unpack_from('<Q', so, 40)[0], struct.unpack_from('<H', so, 60)[0]
    at, size = next((s[4], s[5]) for s in (struct.unpack_from('<IIQQQQIIQQ', so, shoff + i * 64) for i in range(shn)) if s[1] == 11)
    exports, imports = [], []
    for i in range(at, at + size, 24):
        n, _, _, shndx, _, _ = struct.unpack_from('<IBBHQQ', so, i)
        if n: (exports if shndx else imports).append(text(n))
    need(exports.count('PLGetModRegistration') == 1, 'PLGetModRegistration is not exported: PL_REGISTER_MOD is missing')
    need(not [e for e in exports if e.startswith('_Z')], 'C++ names leak out: visibility or version script')
    if HOST: need(all(i.encode() + b'\0' in HOST for i in imports if i.startswith(('_ZN2pl', '_ZNK2pl'))), "a pl:: function is missing in the launcher's libpreloader.so")
    return exports

def add(z, arc, data):
    i = zipfile.ZipInfo(arc, STAMP)
    i.compress_type = zipfile.ZIP_DEFLATED
    i.external_attr = 0o644 << 16
    z.writestr(i, data)

dist = SRC / 'dist'
dist.mkdir(exist_ok=True)
found = 0
for path in sorted(SRC.rglob('manifest.json')):
    if {'build', 'dist', 'templates'} & set(path.relative_to(SRC).parts): continue
    manifest = json.loads(path.read_text())
    if manifest.get('type') != 'preload-native': continue
    built = [p for p in (SRC / 'build/android').rglob(manifest['entry'])]
    if len(built) != 1:
        bad.append(f'{manifest["name"]}: {manifest["entry"]} was not built')
        continue
    found += 1
    with tempfile.TemporaryDirectory() as t:
        out = Path(t) / 'x.so'
        subprocess.run([NDK / 'toolchains/llvm/prebuilt/linux-x86_64/bin/llvm-strip', '--strip-unneeded', '-o', out, built[0]], check=True)
        so = out.read_bytes()
    exports = check(so, manifest)
    name, version = manifest['name'], manifest['version']
    with zipfile.ZipFile(dist / f'{name}_{version}.levipack', 'w') as z:
        add(z, f'{name}/manifest.json', path.read_bytes())
        add(z, f'{name}/{manifest["entry"]}', so)
        if manifest.get('icon'): add(z, f'{name}/{manifest["icon"]}', (path.parent / manifest['icon']).read_bytes())
    (dist / f'lib{name}_{version}_arm64.so').write_bytes(so)
    print(f'{name} {version}: {len(so) // 1024} KiB, exports {", ".join(exports)}')
if not found: bad.append('no manifest.json with type preload-native')
for b in bad: print('WRONG ' + b)
sys.exit(1 if bad else 0)
