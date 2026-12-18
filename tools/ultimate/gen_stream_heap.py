#!/usr/bin/env python3
"""Theft4-NX (A3 HP1, docs/A3_PERF_PLAN.md section 3): GTA IV's streaming heap size through theft4::stream_heap.

sub_821B3770 builds the streaming buddy heap once, at start, from three literals: the tree's allocation (lis r3,3 / ori
r3,r3,12288 = 0x33000), the heap's physical allocation (lis r3,4352 = 0x11000000, 272 MiB) and its unit count (ori
r27,r11,34816). This pass makes each go through app/src/cpu/gta4_stream_heap.h (HeapBytes / HeapUnits / TreeBytes) right
after the generated line sets it; with t4_stream_heap_extra_mb = 0 they return the game's values.

Run by tools/ultimate/regenerate.ps1 after post_codegen (the generated files are written again by every generation).
A4 HEAP32: after the heap's allocation (bl 0x828472f0, which takes r3 alone), a 0 return with an extra asked for asks
again for the game's 272 MiB (AfterFailedAlloc) and puts the game's unit count back in r27 (HeapUnits), so the heap is
never built at address 0. Added to a file that has the A3 block already.

Idempotent: a file that has the block already is left as it is. Exit 1 when the function is not the one it was written
for (another executable or another generator): nothing is written then.
"""
import glob
import os
import sys

ROOT = os.path.abspath(os.path.join(os.path.dirname(__file__), '..', '..'))
GEN = os.path.join(ROOT, 'ultimate', 'app', 'generated')
MARK = '// theft4-nx A3 HP1 (tools/ultimate/gen_stream_heap.py)'
DECL = (MARK + '\nnamespace theft4::stream_heap { uint32_t HeapBytes(uint32_t); uint32_t HeapUnits(uint32_t); '
        'uint32_t TreeBytes(uint32_t); }\n')

RETRY_MARK = '// theft4-nx A4 HEAP32 (tools/ultimate/gen_stream_heap.py)'
RETRY_DECL = (RETRY_MARK + '\nnamespace theft4::stream_heap { uint32_t ExtraBytes(); uint32_t AfterFailedAlloc(); }\n')
RETRY_AT = '\t__imp__sub_828472F0(ctx, base); REX_R1_ASSUMED();\n'
RETRY = ('\tif (ctx.r3.u32 == 0 && ::theft4::stream_heap::ExtraBytes() != 0) {  ' + RETRY_MARK + '\n'
         '\t\tctx.r3.u64 = ::theft4::stream_heap::AfterFailedAlloc();\n'
         '\t\t__imp__sub_828472F0(ctx, base); REX_R1_ASSUMED();\n'
         '\t\tr27.u64 = ::theft4::stream_heap::HeapUnits(34816);\n'
         '\t}\n')

# (the generated lines, exactly once in the function; the line added after them)
EDITS = [
    ('\t// ori r3,r3,12288\n\tctx.r3.u64 = ctx.r3.u64 | 12288;\n',
     '\tctx.r3.u64 = ::theft4::stream_heap::TreeBytes(ctx.r3.u32);  ' + MARK + '\n'),
    ('\t// lis r3,4352\n\tctx.r3.s64 = 285212672;\n',
     '\tctx.r3.u64 = ::theft4::stream_heap::HeapBytes(ctx.r3.u32);  ' + MARK + '\n'),
    # C6-TU8: r11 is not localized in the TU8 function (ctx.r11); same instruction as the EU r11.u64 form.
    ('\t// ori r27,r11,34816\n\tr27.u64 = ctx.r11.u64 | 34816;\n',
     '\tr27.u64 = ::theft4::stream_heap::HeapUnits(r27.u32);  ' + MARK + '\n'),
]


def main():
    hits = [p for p in sorted(glob.glob(os.path.join(GEN, 'renut_recomp.*.cpp')))
            if 'DEFINE_REX_FUNC(sub_821B3770)' in open(p, encoding='utf-8', errors='replace').read()]
    if len(hits) != 1:
        print(f'gen_stream_heap: sub_821B3770 defined in {len(hits)} files, expected 1')
        return 1
    path = hits[0]
    text = open(path, encoding='utf-8', newline='').read()
    start = text.index('DEFINE_REX_FUNC(sub_821B3770)')
    end = text.find('DEFINE_REX_FUNC(', start + 10)
    end = len(text) if end < 0 else end
    body = text[start:end]
    if MARK in body:
        if RETRY_MARK in body:
            print(f'gen_stream_heap: {os.path.basename(path)} already has the block')
            return 0
        return add_retry(path, text, start, end, body)
    for old, _ in EDITS:
        if body.count(old) != 1:
            print(f'gen_stream_heap: {old.strip()!r} found {body.count(old)} times in sub_821B3770, expected 1')
            return 1
    for old, add in EDITS:
        body = body.replace(old, old + add)
    text = text[:start] + DECL + body + text[end:]
    open(path, 'w', encoding='utf-8', newline='').write(text)
    print(f'gen_stream_heap: {os.path.basename(path)}: 3 literals of sub_821B3770 through theft4::stream_heap')
    start = text.index('DEFINE_REX_FUNC(sub_821B3770)')
    end = text.find('DEFINE_REX_FUNC(', start + 10)
    end = len(text) if end < 0 else end
    return add_retry(path, text, start, end, text[start:end])


def add_retry(path, text, start, end, body):
    if body.count(RETRY_AT) != 1:
        print(f'gen_stream_heap: {RETRY_AT.strip()!r} found {body.count(RETRY_AT)} times in sub_821B3770, expected 1')
        return 1
    body = body.replace(RETRY_AT, RETRY_AT + RETRY)
    text = text[:start] + RETRY_DECL + body + text[end:]
    open(path, 'w', encoding='utf-8', newline='').write(text)
    print(f'gen_stream_heap: {os.path.basename(path)}: HEAP32 retry after the heap allocation')
    return 0


if __name__ == '__main__':
    sys.exit(main())
