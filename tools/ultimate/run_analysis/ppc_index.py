#!/usr/bin/env python3
"""Theft4-NX (U47): an index of the recompiled guest functions' PowerPC listing (the `// insn` comments of
ultimate/app/generated/renut_recomp.*.cpp), for reading GTA IV's code without the 40 MB of C++.

    python ppc_index.py build                      (re)build out/u47/ppc_index.pkl from the generated files
    python ppc_index.py asm 8294E390 [...]         a function's PowerPC, with labels, calls and the callees' names
    python ppc_index.py callers 827A52D8           who calls it (direct `bl`)
    python ppc_index.py callees 827A52D8           what it calls (direct `bl`)
    python ppc_index.py refs 82A30E74              functions that build the address with lis/addi (or lis/lwz...)
    python ppc_index.py grep "lfs .*,-4(r11)"      functions whose listing matches a regex (first hits)
"""
import glob
import os
import pickle
import re
import sys

ROOT = os.path.abspath(os.path.join(os.path.dirname(__file__), '..', '..', '..'))
GEN = os.path.join(ROOT, 'ultimate', 'app', 'generated')
PKL = os.path.join(ROOT, 'out', 'u47', 'ppc_index.pkl')
DEFINE = re.compile(r'^(?:DEFINE_REX_FUNC\(sub_([0-9A-F]{8})\)|PPC_FUNC_IMPL\(__imp__sub_([0-9A-F]{8})\))')
LABEL = re.compile(r'^(loc_[0-9A-F]{8}):')
BL = re.compile(r'^bl\s+0x([0-9a-f]{8})', re.I)


def build():
    funcs = {}
    for path in sorted(glob.glob(os.path.join(GEN, 'renut_recomp.*.cpp'))):
        cur = None
        with open(path, encoding='utf-8', errors='replace') as f:
            for line in f:
                m = DEFINE.match(line)
                if m:
                    cur = (m.group(1) or m.group(2))
                    funcs[cur] = []
                    continue
                if cur is None:
                    continue
                s = line.strip()
                if s == '}' and line.startswith('}'):
                    cur = None
                    continue
                lm = LABEL.match(s)
                if lm:
                    funcs[cur].append(lm.group(1) + ':')
                elif s.startswith('// ') and len(s) > 3 and not s.startswith('// ---'):
                    funcs[cur].append(s[3:])
    callers = {}
    for f, lines in funcs.items():
        for ins in lines:
            m = BL.match(ins)
            if m:
                callers.setdefault(m.group(1).upper(), set()).add(f)
    os.makedirs(os.path.dirname(PKL), exist_ok=True)
    with open(PKL, 'wb') as out:
        pickle.dump({'funcs': funcs, 'callers': callers}, out)
    print(f'{len(funcs)} functions indexed -> {PKL}')


def load():
    with open(PKL, 'rb') as f:
        return pickle.load(f)


def main():
    if len(sys.argv) < 2:
        print(__doc__)
        return
    cmd, args = sys.argv[1], [a.upper().replace('0X', '').replace('SUB_', '') for a in sys.argv[2:]]
    if cmd == 'build':
        build()
        return
    idx = load()
    funcs, callers = idx['funcs'], idx['callers']
    if cmd == 'asm':
        for a in args:
            print(f'==== sub_{a}: {len(funcs.get(a, []))} lines; callers: {sorted(callers.get(a, []))[:12]}')
            for ins in funcs.get(a, []):
                print(ins if ins.endswith(':') else '    ' + ins)
    elif cmd == 'callers':
        for a in args:
            print(a, sorted(callers.get(a, [])))
    elif cmd == 'callees':
        for a in args:
            out = []
            for ins in funcs.get(a, []):
                m = BL.match(ins)
                if m:
                    out.append(m.group(1).upper())
            print(a, out)
    elif cmd == 'refs':
        for a in args:
            v = int(a, 16)
            hi, lo = (v + 0x8000) >> 16, v & 0xFFFF
            lo_s = lo - 0x10000 if lo >= 0x8000 else lo
            hi_s = hi - 0x10000 if hi >= 0x8000 else hi
            pat_hi = re.compile(r'\blis r\d+,(%d|0x%x)\b' % (hi_s, hi & 0xFFFF), re.I)
            pat_lo = re.compile(r',(%d)\(r\d+\)|addi r\d+,r\d+,%d\b' % (lo_s, lo_s))
            hits = [f for f, ls in funcs.items() if any(pat_hi.search(x) for x in ls) and any(pat_lo.search(x) for x in ls)]
            print(a, len(hits), sorted(hits)[:60])
    elif cmd == 'grep':
        pat = re.compile(sys.argv[2])
        n = 0
        for f, ls in funcs.items():
            for ins in ls:
                if pat.search(ins):
                    print(f, ins)
                    n += 1
                    break
            if n > 80:
                break


if __name__ == '__main__':
    main()
