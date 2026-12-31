#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""Makes a new mod from templates/mod.

  tools/new_mod.py "Rocket Boots" --author YourName [--out ../RocketBoots] [--license MIT]
  tools/build.sh ../RocketBoots"""
import argparse, re, sys
from pathlib import Path

SDK = Path(__file__).resolve().parent.parent
a = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
a.add_argument('title')
a.add_argument('--author', required=True)
a.add_argument('--out')
a.add_argument('--license', default='MIT')
o = a.parse_args()
name = ''.join(w[:1].upper() + w[1:] for w in re.findall(r'[A-Za-z0-9]+', o.title))
who = re.sub(r'[^a-z0-9]', '', o.author.lower())
if not re.fullmatch(r'[A-Za-z][A-Za-z0-9]{1,40}', name) or not who: sys.exit('Title and author need Latin letters or digits, and the title has to start with a letter.')
out = Path(o.out) if o.out else SDK.parent / name
if out.exists() and any(out.iterdir()): sys.exit(f'{out} is not empty')
words = {'NAME': name, 'TITLE': o.title.replace('"', ''), 'LOWER': name.lower(), 'AUTHOR': o.author.replace('"', ''), 'ID': f'{who[:20]}.{name.lower()[:27]}', 'LICENSE': o.license}
out.mkdir(parents=True, exist_ok=True)
for f in sorted((SDK / 'templates/mod').iterdir()):
    text = f.read_text()
    for k, v in words.items(): text = text.replace(f'@{k}@', v)
    (out / f.name).write_text(text)
print(f'{out}: id {words["ID"]}. Build it with: tools/build.sh {out}')
