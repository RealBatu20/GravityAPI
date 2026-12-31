#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""Looks into libminecraftpe.so (arm64). Needs capstone and numpy: pip install capstone numpy

  export GAME=/path/libminecraftpe.so
  bedrock_re.py info                      build id, segments, number of functions
  bedrock_re.py string TEXT [--part]      where a text is, and which functions use it
  bedrock_re.py table ADDR [N]            N entries of such a table
  bedrock_re.py component NAME            number of a component (FNV-1a) and the functions that use it
  bedrock_re.py dis ADDR [BYTES]          the whole function around ADDR, or BYTES from ADDR
  bedrock_re.py calls ADDR                what a function calls, with offsets of virtual calls
  bedrock_re.py callers ADDR              who calls it, and where its address is stored
  bedrock_re.py refs ADDR                 code that uses an address (adrp + add / ldr)
  bedrock_re.py sig ADDR                  a loose pattern that matches this function only
  bedrock_re.py port OTHER.so             finds every function of tools/targets.txt in another build

Addresses are hexadecimal and count from the start of the library (ELF virtual addresses). The first run builds an index
(about 20 seconds) in ~/.cache/gravityapi-re. The library is stripped and has no type information for the
game's classes: names come from tools/targets.txt and are ours."""
import os, re, signal, struct, sys
from pathlib import Path
import numpy as np

HERE = Path(__file__).resolve().parent
signal.signal(signal.SIGPIPE, signal.SIG_DFL)
if len(sys.argv) < 2 or sys.argv[1] in ('-h', '--help'): sys.exit(__doc__)
GAME = os.environ.get('GAME')
if not GAME or not os.path.exists(GAME): sys.exit('Set GAME to libminecraftpe.so')


class Elf:
    def __init__(self, path):
        self.raw = np.memmap(path, dtype=np.uint8, mode='r')
        self.mem = memoryview(self.raw)
        self.segs, self.dyn, self.eh, self.build = [], None, None, ''
        phoff, phn = self.u('Q', 32)[0], self.u('H', 56)[0]
        for i in range(phn):
            t, f, o, v, p, fs, ms, a = self.u('IIQQQQQQ', phoff + i * 56)
            if t == 1: self.segs.append((v, o, fs, ms, f))
            if t == 2: self.dyn = (o, fs)
            if t == 0x6474e550: self.eh = (v, o)
            if t == 4:
                at = o
                while at < o + fs:
                    n, d, k = self.u('III', at)
                    if k == 3 and bytes(self.mem[at + 12:at + 16]) == b'GNU\0': self.build = bytes(self.mem[at + 12 + (n + 3 & ~3):][:d]).hex()
                    at += 12 + (n + 3 & ~3) + (d + 3 & ~3)
    def u(self, f, o): return struct.unpack_from('<' + f, self.mem, o)
    def off(self, v):
        for s in self.segs:
            if s[0] <= v < s[0] + s[2]: return v - s[0] + s[1]
        raise ValueError(f'{v:#x} is not in the file')
    def read(self, v, n): o = self.off(v); return bytes(self.mem[o:o + n])
    def text(self, v, n=80): b = self.read(v, n); i = b.find(b'\0'); return b[:i if i >= 0 else n]
    def code(self): return [s for s in self.segs if s[4] & 1]
    def words(self, s): return np.frombuffer(self.mem, dtype='<u4', count=s[2] // 4, offset=s[1])


class Index:
    """Function starts (.eh_frame_hdr), branches, address uses and relocations, sorted for quick questions."""
    KEYS = ('fn', 'bs', 'bt', 'us', 'ut', 'ro', 'ra')
    def __init__(self, e):
        cache = Path.home() / '.cache/gravityapi-re' / f'{e.build or "unknown"}.npz'
        if not cache.exists():
            print('building the index ...', file=sys.stderr)
            cache.parent.mkdir(parents=True, exist_ok=True)
            np.savez(cache, **dict(zip(self.KEYS, self.make(e))))
        z = np.load(cache)
        for k in self.KEYS: setattr(self, k, z[k])
        o = np.argsort(self.ro); self.ros, self.ras = self.ro[o], self.ra[o]
        o = np.argsort(self.ra, kind='stable'); self.rat, self.rao = self.ra[o], self.ro[o]
        self.e = e
    @staticmethod
    def make(e):
        n = e.u('I', e.eh[1] + 8)[0]
        fn = np.sort(np.frombuffer(e.mem, dtype='<i4', count=n * 2, offset=e.eh[1] + 12).reshape(-1, 2)[:, 0].astype(np.int64) + e.eh[0])
        bs, bt, us, ut = [], [], [], []
        for s in e.code():
            w = e.words(s)
            pc = np.arange(len(w), dtype=np.int64) * 4 + s[0]
            m = np.nonzero(((w & 0xfc000000) == 0x94000000) | ((w & 0xfc000000) == 0x14000000))[0]
            im = (w[m] & 0x3ffffff).astype(np.int64)
            bs.append(pc[m]); bt.append(pc[m] + np.where(im & 0x2000000, im - 0x4000000, im) * 4)
            m = np.nonzero((w & 0x9f000000) == 0x90000000)[0]  # adrp, then add or a load within 8 instructions
            im = (((w[m] >> 5) & 0x7ffff).astype(np.int64) << 2) | ((w[m] >> 29) & 3)
            page, rd = (pc[m] & ~0xfff) + (np.where(im & 0x100000, im - 0x200000, im) << 12), w[m] & 31
            for k in range(1, 9):
                j = m + k; ok = j < len(w); j = j[ok]; x = w[j]
                for op, sh in ((0x91000000, 0), (0xf9400000, 3), (0xb9400000, 2), (0x39400000, 0), (0xfd400000, 3), (0xbd400000, 2), (0x3dc00000, 4), (0xf9000000, 3), (0xb9000000, 2), (0x39000000, 0)):
                    q = ((x & 0xffc00000) == op) & (((x >> 5) & 31) == rd[ok])
                    us.append(pc[j][q]); ut.append(page[ok][q] + (((x[q] >> 10) & 0xfff).astype(np.int64) << sh))
            m = np.nonzero((w & 0x9f000000) == 0x10000000)[0]
            im = (((w[m] >> 5) & 0x7ffff).astype(np.int64) << 2) | ((w[m] >> 29) & 3)
            us.append(pc[m]); ut.append(pc[m] + np.where(im & 0x100000, im - 0x200000, im))
        bs, bt, us, ut = (np.concatenate(a) for a in (bs, bt, us, ut))
        o = np.argsort(bt, kind='stable'); bs, bt = bs[o], bt[o]
        o = np.argsort(ut, kind='stable'); us, ut = us[o], ut[o]
        tags = dict(e.u('QQ', e.dyn[0] + i * 16) for i in range(e.dyn[1] // 16))
        r = np.frombuffer(e.mem, dtype='<u8', count=tags[8] // 8, offset=e.off(tags[7])).reshape(-1, 3)
        r = r[r[:, 1] == 1027].astype(np.int64)  # R_AARCH64_RELATIVE
        return fn, bs, bt, us, ut, r[:, 0], r[:, 2]
    def start(self, v): return int(self.fn[max(0, np.searchsorted(self.fn, v, 'right') - 1)])
    def end(self, v): i = np.searchsorted(self.fn, v, 'right'); return int(self.fn[i]) if i < len(self.fn) else v + 4096
    def callers(self, v): return [int(x) for x in self.bs[np.searchsorted(self.bt, v):np.searchsorted(self.bt, v, 'right')]]
    def uses(self, v): return sorted({int(x) for x in self.us[np.searchsorted(self.ut, v):np.searchsorted(self.ut, v, 'right')]})
    def stored(self, v): return [int(x) for x in self.rao[np.searchsorted(self.rat, v):np.searchsorted(self.rat, v, 'right')]]
    def pointer(self, v):
        i = np.searchsorted(self.ros, v)
        return int(self.ras[i]) if i < len(self.ros) and self.ros[i] == v else struct.unpack('<Q', self.e.read(v, 8))[0]


def targets():
    for l in open(HERE / 'targets.txt'):
        if l.strip() and not l.startswith('#'):
            name, va, use = l.split()
            yield name, int(va, 16), use


def loose(w):
    """Which bytes of an instruction another build of the same function would keep."""
    if w & 0x1f000000 == 0x10000000 or w & 0x7c000000 == 0x14000000 or w & 0xff000010 == 0x54000000 or w & 0x7e000000 in (0x34000000, 0x36000000): return 0
    if w & 0x7f800000 in (0x11000000, 0x51000000): return 8
    if w & 0x3b000000 == 0x39000000 or w & 0x3a000000 == 0x28000000: return 9
    return 15


def regex(pattern): return re.compile(b''.join(b'.' if x == '?' else re.escape(bytes([int(x, 16)])) for x in pattern.split()), re.S)


def matches(e, rx, most=5):
    hits = []
    for v, o, fs, _, _ in e.code():
        at = o
        while len(hits) < most and (m := rx.search(e.mem, at, o + fs)):
            if (m.start() - o) % 4 == 0: hits.append(v + m.start() - o)
            at = m.start() + 1
    return hits


def signature(e, va):
    for n in range(6, 121, 2):
        pat = []
        for k in range(n):
            w = e.read(va + k * 4, 4)
            m = loose(int.from_bytes(w, 'little'))
            pat += ['%02X' % w[b] if m >> b & 1 else '?' for b in range(4)]
        while pat[-1] == '?': pat.pop()
        if sum(x != '?' for x in pat) >= 14 and matches(e, regex(' '.join(pat)), 2) == [va]: return ' '.join(pat)
    return None


def main():
    cmd, args = sys.argv[1], sys.argv[2:]
    e = Elf(GAME)
    names = {va: n for n, va, _ in targets()} if e.build.startswith('fe42af05') else {}
    label = lambda v: f'{v:#x}' + (f' {names[v]}' if v in names else '')
    addr = lambda k=0: int(args[k], 16)
    if cmd == 'info':
        i = Index(e)
        print('build id', e.build)
        for v, o, fs, ms, f in e.segs: print(f'  {v:#11x} {ms:#11x} bytes', 'code' if f & 1 else 'data' if f & 2 else 'read only')
        print(len(i.fn), 'functions,', len(names), 'with a name of ours')
        return
    if cmd == 'port':
        other = Elf(args[0])
        inc = (HERE.parent / 'engine/include/gravityapi/engine/Signatures.inc').read_text()
        print('from', e.build, 'to', other.build)
        lost = 0
        for name, va, sig in re.findall(r'GA_FN\((\w+), (0x[0-9a-f]+), "([^"]+)"\)', inc):
            hits = matches(other, regex(sig))
            lost += len(hits) != 1
            print(f'{name:15} {va:>12} ->', ', '.join(map(hex, hits)) or 'NOT FOUND', '' if len(hits) == 1 else '  <- look for it by hand')
        print(lost, 'to find by hand. Then check every structure offset, too: a matching function can still read a moved field.')
        return
    i = Index(e)
    if cmd == 'string':
        want = args[0].encode() + (b'' if '--part' in args else b'\0')
        blob, at, n = bytes(e.mem), -1, 0
        while (at := blob.find(want, at + 1)) >= 0 and n < 40:
            seg = next((s for s in e.segs if s[1] <= at < s[1] + s[2]), None)
            if not seg: continue
            v = at - seg[1] + seg[0]; n += 1
            print(f'{v:#x} "{e.text(v).decode("latin1")}" used by', ', '.join(sorted({label(i.start(x)) for x in i.uses(v)})[:12]) or '-', '| stored at', [hex(x) for x in i.stored(v)][:4])
    elif cmd == 'table':
        for k in range(int(args[1]) if len(args) > 1 else 32): print(f'slot {k * 8:#5x}  {label(i.pointer(addr() + k * 8))}')
    elif cmd == 'component':
        h = 0x811c9dc5
        for c in args[0].encode(): h = (h ^ c) * 0x01000193 & 0xffffffff
        users = set()
        for s in e.code():
            w = e.words(s)
            for j in np.nonzero((w & 0xffffffe0) == (0x52800000 | (h & 0xffff) << 5))[0]:
                high = 0x72a00000 | (h >> 16) << 5 | int(w[j]) & 31
                if high in w[j + 1:j + 14]: users.add(i.start(int(j) * 4 + s[0]))
        print(f'{args[0]} = {h:#010x}, used by {len(users)} functions:', ', '.join(label(u) for u in sorted(users)[:60]) or '- (is the name right? try: string --part Component)')
    elif cmd in ('dis', 'calls'):
        from capstone import Cs, CS_ARCH_ARM64, CS_MODE_ARM
        cs = Cs(CS_ARCH_ARM64, CS_MODE_ARM); cs.skipdata = True
        v = addr()
        s, end = (v, v + int(args[1], 0)) if len(args) > 1 else (i.start(v), i.end(v))
        print(f'{label(s)}, {end - s} bytes')
        pages, last = {}, {}
        for x in cs.disasm(e.read(s, end - s), s):
            ops, note = x.op_str, ''
            if x.mnemonic in ('bl', 'b') and ops.startswith('#'):
                t = int(ops[1:], 16)
                note = names.get(t, '')
                if cmd == 'calls' and not s <= t < end: print(f'  {x.address:x} {x.mnemonic:2} {label(t)}')
            if x.mnemonic == 'ldr' and '[' in ops and '#' in ops: last[ops.split(',')[0]] = ops.split('#')[1].rstrip(']!')
            if x.mnemonic in ('blr', 'br') and cmd == 'calls': print(f'  {x.address:x} virtual, slot {last.get(ops, "?")}')
            if cmd == 'calls': continue
            if x.mnemonic == 'adrp': pages[ops.split(', ')[0]] = int(ops.split('#')[1], 16)
            else:
                m = re.search(r'(?:\[|, )(x\d+)(?:, #(0x[0-9a-f]+|\d+))?\]?', ops)
                if m and m[1] in pages and (x.mnemonic.startswith(('ld', 'st')) or x.mnemonic == 'add'):
                    t = pages[m[1]] + int(m[2] or '0', 0)
                    note = f'= {label(t)}'
                    try:
                        text = e.text(t, 60)
                        if len(text) > 3 and all(32 <= c < 127 for c in text): note += f' "{text.decode()}"'
                        elif x.mnemonic == 'ldr' and ops[0] == 's': note += ' %g' % struct.unpack('<f', e.read(t, 4))
                    except ValueError: pass
            print(f'  {x.address:x} {x.mnemonic:6} {ops}' + (f'   ; {note}' if note else ''))
    elif cmd == 'callers':
        for c in i.callers(addr())[:100]: print(f'  {c:#x} in {label(i.start(c))}')
        for c in i.stored(addr())[:20]: print(f'  stored at {c:#x} (a table of virtual functions or a callback)')
    elif cmd == 'refs':
        for c in i.uses(addr())[:100]: print(f'  {c:#x} in {label(i.start(c))}')
    elif cmd == 'sig': print(signature(e, addr()) or 'no pattern of 120 instructions is unique')
    else: sys.exit(__doc__)


main()
