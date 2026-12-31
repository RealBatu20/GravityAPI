#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""The documentation against the code: links, function tables, names of the interface, and every C++ block marked `cpp test`."""
import re, subprocess, sys, tempfile
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
bad = []
pages = [p for p in ROOT.rglob('*.md') if not {'build', 'dist', 'third_party', 'templates'} & set(p.relative_to(ROOT).parts)]
text = {p: p.read_text() for p in pages}

links = 0
for p, s in text.items():
    for to in re.findall(r'\]\(([^)#\s]+)(?:#[^)]*)?\)', re.sub(r'```.*?```', '', s, flags=re.S)):
        if '://' in to: continue
        links += 1
        if not (p.parent / to).exists(): bad.append(f'{p.relative_to(ROOT)}: link to {to}')
reached, todo = set(), [ROOT / 'README.md', ROOT / 'docs/README.md', ROOT / 'AGENTS.md', ROOT / 'CLAUDE.md', ROOT / 'CONTRIBUTING.md', ROOT / 'CHANGELOG.md']
while todo:
    p = todo.pop().resolve()
    if p in reached or p not in text: continue
    reached.add(p)
    todo += [p.parent / to for to in re.findall(r'\]\(([^)#\s]+)', text[p]) if '://' not in to]
for p in set(text) - reached: bad.append(f'{p.relative_to(ROOT)}: no page links to it')

table = {m[1]: m[2] for m in re.finditer(r'^\| (\w+) \| `(0x[0-9a-f]+)` \|', text[ROOT / 'docs/hooks/functions.md'], re.M)}
listed = {l.split()[0]: l.split()[1] for l in open(ROOT / 'tools/targets.txt') if l.strip() and l[0] != '#'}
if table != listed: bad.append(f'functions.md and targets.txt differ: {set(table.items()) ^ set(listed.items())}')
hooked = set(re.findall(r'\bput\((\w+), \w+, (?:true|false), report', (ROOT / 'runtime/src/Hooks.cpp').read_text()))
section = text[ROOT / 'docs/hooks/functions.md'].split('## Called')[0]
if hooked != set(re.findall(r'^\| (\w+) \| `0x', section, re.M)): bad.append('the hooks in functions.md are not those of Hooks.cpp')

header = (ROOT / 'sdk/include/gravityapi/gravityapi.h').read_text()
functions = re.findall(r'\(\*(\w+)\)\(', header[header.index('typedef struct GravityApi {'):header.index('} GravityApi;')])
for f in functions:
    if f'`{f}`' not in text[ROOT / 'docs/api/c.md']: bad.append(f'c.md does not mention {f}')
for e in re.findall(r'(GRAVITY_EVENT_\w+) =', header):
    if e not in text[ROOT / 'docs/api/events.md']: bad.append(f'events.md does not mention {e}')
wrapper = (ROOT / 'sdk/include/gravityapi/gravityapi.hpp').read_text()
public = wrapper[wrapper.index('class Connection {'):]
public = public[public.index('public:'):public.index('private:')]
for f in set(re.findall(r'^    (?:\[\[nodiscard\]\] )?[\w:<>*& ]+? \*?(\w+)\([^;]*?(?:const )?\{', public, re.M)) - {'Connection', 'bool', 'make'}:
    if not re.search(rf'\b{f}\(', text[ROOT / 'docs/api/cpp.md']): bad.append(f'cpp.md does not mention {f}()')
for n, what in ((len(listed), 'functions'), (len(hooked), 'hooks')):
    if not re.search(rf'\b{n}\b', text[ROOT / 'docs/hooks/README.md']): bad.append(f'hooks/README.md: there are {n} {what}')

blocks = []
for p, s in text.items():
    for m in re.finditer(r'```cpp test\n(.*?)```', s, re.S): blocks.append((p, s[:m.start()].count('\n') + 2, m[1]))
code = '''#include <gravityapi/gravityapi.hpp>
#include <any>
#include <iostream>
#include <list>
static void log(const std::string &s) { std::cout << s << "\\n"; }
static std::list<gravity::Handle> kept;
static void keep(gravity::Handle h) { kept.push_back(std::move(h)); }
template <class... T> void use(const T &...) {}
'''
for i, (p, line, b) in enumerate(blocks):
    own = 'api.open(' in b
    code += f'void block{i}({"" if own else "gravity::Connection &api"}) {{ {"" if own else "use(api);"}\n#line {line} "{p.relative_to(ROOT)}"\n{b}}}\n'
with tempfile.TemporaryDirectory() as t:
    (Path(t) / 'x.cpp').write_text(code)
    r = subprocess.run(['g++', '-std=c++20', '-Wall', '-Wextra', '-Wno-unused-function', '-Wno-missing-field-initializers', '-Werror', '-fsyntax-only', f'-I{ROOT}/sdk/include', f'{t}/x.cpp'], capture_output=True, text=True)
    if r.returncode: bad.append('a C++ block does not compile:\n' + r.stderr[:3000])
print(f'docs: {len(pages)} pages, {links} links, {len(blocks)} C++ blocks compiled, {len(functions)} functions, {len(bad)} problems')
for b in bad: print('WRONG ' + b)
sys.exit(1 if bad else 0)
