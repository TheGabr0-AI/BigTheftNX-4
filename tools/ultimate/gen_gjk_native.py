#!/usr/bin/env python3
"""Theft4-NX (U47, docs/switch-port/25, GJ1): the GJK support loop four vertices a step, in the generated copies.

RAGE's GJK support function sub_8290CEA8 (its own copy app/generated/hot/n_8290CEA8.h, and inlined in the GJK's copy
n_8294E390.h) scans the n vertices of a polyhedron one a step (loc_8290CF78). This pass inserts, in front of that loop
in each running form (the template f_sub_8290CEA8<S>; the guard's o_ forms stay the copy's), a call of
theft4::gjk::SupportScan (app/src/cpu/hot/gta4_gjk_native.h) for the first vertices four at a time (exact: the same
floats, the same choice), then the loop goes on from the vertex it reached, so it always runs the last one and ends with
every register as before. Key t4_gjk_native (live).

Run by tools/ultimate/regenerate.ps1 after post_codegen (the copies are written again by every generation). Idempotent:
a copy that has the block already is left as it is. It stops (exit 1) when the loop is not the one it was written for.
"""
import os
import re
import sys

ROOT = os.path.abspath(os.path.join(os.path.dirname(__file__), '..', '..'))
HOT = os.path.join(ROOT, 'ultimate', 'app', 'generated', 'hot')
FILES = ['n_8290CEA8.h', 'n_8294E390.h']
MARK = '// theft4-nx U47 GJ1 (tools/ultimate/gen_gjk_native.py)'

# The lines in front of the loop, as the generator writes them (register spellings captured).
PRE = re.compile(
    r'\tif \(!cr6\.gt\) goto loc_8290CFE8;\n'
    r'\ts\.Hit\(\d+\);\n'
    r'\t(?P<r11>\w+)\.u64 = REX_LOAD_D_U32\((?P<r4>\w+)\.u32, 176\);\n'
    r'\tea = \((?P=r4)\.u32 \+ \w+\.u32\) & ~0xF;\n'
    r'\tsimde_mm_store_si128\(\(simde__m128i\*\)(?P<v12>\w+)\.u8, REX_BSWAP128\([^\n]*\n'
    r'\tea = \((?P=r4)\.u32 \+ \w+\.u32\) & ~0xF;\n'
    r'\tsimde_mm_store_si128\(\(simde__m128i\*\)(?P<v11>\w+)\.u8, REX_BSWAP128\([^\n]*\n'
    r'loc_8290CF78:\n')


def body_checks(body):
    """The spellings the block needs, read from the loop itself; None if the loop is not the expected one."""
    need = {
        'v3': r'simde_mm_and_si128\(simde_mm_load_si128\(\(simde__m128i\*\)(\w+)\.u8\), simde_mm_load_si128\(\(simde__m128i\*\)(\w+)\.u8\)\)\);\n\tsimde_mm_store_si128\(\(simde__m128i\*\)\w+\.s32, simde_mm_cvtepi16_epi32',
        'dp': r'simde_mm_dp_ps\(simde_mm_load_ps\((\w+)\.f32\), simde_mm_load_ps\(\w+\.f32\), 0xEF\)\);\n\tsimde_mm_store_si128\(\(simde__m128i\*\)\w+\.u8, simde_mm_and_si128',
        'v6': r'simde_mm_or_si128\(simde_mm_load_si128\(\(simde__m128i\*\)\w+\.u8\), simde_mm_load_si128\(\(simde__m128i\*\)(\w+)\.u8\)\)\);\n\tsimde_mm_store_ps\(\w+\.f32, simde_mm_cmpgt_ps',
        'r25': r'\t(\w+)\.u64 = (\w+)\.u64;\n',
        'r3': r'ea = \((\w+)\.u32\) & ~0xF;\n\tif \(s\.Note\(\(u32\)\(ea\), 16\)\)',
        'r8r7': r'\t(\w+)\.s64 = \1\.s64 \+ 1;\n\t(\w+)\.s64 = \2\.s64 \+ 6;\n\tcr6\.compare<int32_t>\(\1\.s32, (\w+)\.s32, xer\);\n\tif \(cr6\.lt\) goto loc_8290CF78;',
    }
    got = {}
    for k, pat in need.items():
        m = re.search(pat, body)
        if not m:
            return None, k
        got[k] = m.groups()
    names = {
        'v3': got['v3'][0], 'v0': got['v3'][1], 'v22': got['dp'][0], 'v6': got['v6'][0],
        'r25': got['r25'][0], 'r3': got['r3'][0], 'r8': got['r8r7'][0], 'r7': got['r8r7'][2],
    }
    return names, None


BLOCK = '''\t{mark}
\tif constexpr (std::is_same_v<S, ::banjo::hot::Fast>) {{
\t\tif (::theft4::gjk::On() && {r8}.s32 == 0 && {r7}.s32 > 4) {{
\t\t\tfloat gjk_sc[4], gjk_of[4], gjk_dir[4];
\t\t\tstd::memcpy(gjk_sc, {v11}.f32, 16);
\t\t\tstd::memcpy(gjk_of, {v12}.f32, 16);
\t\t\tstd::memcpy(gjk_dir, {v22}.f32, 16);
\t\t\tconst ::theft4::gjk::Scan gjk = ::theft4::gjk::SupportScan(REX_RAW_ADDR({r11}.u32), uint32_t({r7}.s32 - 1),
\t\t\t\tgjk_sc, gjk_of, gjk_dir, {v0}.u32, {v6}.u32, {v3}.u32);
\t\t\tif (gjk.best >= 0) {{
\t\t\t\tfor (int gjk_l = 0; gjk_l < 4; ++gjk_l) {v3}.u32[gjk_l] = gjk.dot_bits;
\t\t\t\t{r25}.u64 = uint64_t(uint32_t(gjk.best));
\t\t\t\tPPCVRegister gjk_v{{}};
\t\t\t\tstd::memcpy(gjk_v.f32, gjk.vertex, 16);
\t\t\t\tea = ({r3}.u32) & ~0xF;
\t\t\t\tif (s.Note((u32)(ea), 16)) REX_CARD(ea), simde_mm_store_si128((simde__m128i*)REX_RAW_ADDR(ea), REX_BSWAP128(simde_mm_load_si128((simde__m128i*)gjk_v.u8)));
\t\t\t\tif (s.Stopped()) return;
\t\t\t}}
\t\t\t{r8}.s64 = int64_t(gjk.done);
\t\t\t{r11}.u64 = {r11}.u64 + 6u * uint64_t(gjk.done);
\t\t}}
\t}}
'''


def patch(path):
    text = open(path, encoding='utf-8').read()
    if MARK in text:
        print(f'{os.path.basename(path)}: has the block already')
        return 0
    out, pos, n = [], 0, 0
    for m in PRE.finditer(text):
        # Only in the running form: the nearest function header above must be the template f_sub_8290CEA8.
        head = text.rfind('f_sub_8290CEA8(', 0, m.start())
        ohead = text.rfind('o_sub_8290CEA8(', 0, m.start())
        if head < 0 or ohead > head:
            continue
        loop_end = text.find('loc_8290CFE8:', m.end())
        names, missing = body_checks(text[m.end():loop_end])
        if names is None:
            print(f'{os.path.basename(path)}: the loop at {m.start()} is not the expected one ({missing})')
            return 1
        names.update(r11=m.group('r11'), v11=m.group('v11'), v12=m.group('v12'), mark=MARK)
        insert_at = m.end() - len('loc_8290CF78:\n')
        out.append(text[pos:insert_at])
        out.append(BLOCK.format(**names))
        pos = insert_at
        n += 1
    if n == 0:
        print(f'{os.path.basename(path)}: no running form of the loop found')
        return 1
    out.append(text[pos:])
    text = ''.join(out)
    inc = '#include "cpu/hot/gta4_gjk_native.h"  // theft4-nx U47 GJ1\n'
    first = text.find('#pragma once\n')
    text = text[:first + len('#pragma once\n')] + inc + text[first + len('#pragma once\n'):]
    open(path, 'w', encoding='utf-8', newline='\n').write(text)
    print(f'{os.path.basename(path)}: {n} running form(s) patched')
    return 0


def main():
    rc = 0
    for f in FILES:
        rc |= patch(os.path.join(HOT, f))
    sys.exit(rc)


if __name__ == '__main__':
    main()
