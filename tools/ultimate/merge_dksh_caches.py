#!/usr/bin/env python3
"""BigTheftNX-4 (A4): merge deko3d DKSH caches (banjo_renut_deko3d.cpp format, "BDKC" version 1) into one.

    python tools/ultimate/merge_dksh_caches.py --out deko3d_shaders.bin FIRST.bin [MORE.bin ...]

Every input must carry the same compiler tag (16 bytes after "BDKC" and the version): a record is a key (FNV-1a 64 of
the variant's GLSL text), so only binaries of one compiler may share a file. For a key in several inputs the FIRST
input's record is kept (give the PC-compiled cache first: the console's own records may be one-pass "fast first
compile" code). --drop KEY leaves a key out. Records of a version 2 cache (zstd frames with its dictionary) are refused. Writes OUT, then checks
that it reads back whole. Build the .idx with ultimate/tools/deko3d_cache_index.py afterwards.
"""
import argparse
import struct
import sys

DKSH_MAGIC = b'DKSH'


def read_cache(path):
    d = open(path, 'rb').read()
    if d[:4] != b'BDKC':
        sys.exit(f'{path}: not a DKSH cache')
    version = struct.unpack_from('<I', d, 4)[0]
    if version != 1:
        sys.exit(f'{path}: version {version} (only 1 is merged)')
    tag = d[8:24]
    recs, order, at = {}, [], 24
    while at + 16 <= len(d):
        key, size = struct.unpack_from('<QI', d, at)
        body = d[at + 12:at + 12 + size]
        if len(body) != size or body[:4] != DKSH_MAGIC:
            break  # an append the console did not finish: the game drops it too
        if key not in recs:
            order.append(key)
        recs[key] = body
        at += 12 + size
    return tag, recs, order, len(d) - at


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument('--out', required=True)
    ap.add_argument('--drop', action='append', default=[], metavar='KEY',
                    help='a key (16 hex digits) left out of OUT: the console compiles it itself (a provenance check)')
    ap.add_argument('inputs', nargs='+')
    a = ap.parse_args()
    drop = {int(k, 16) for k in a.drop}
    tag = None
    merged, order = {}, []
    for p in a.inputs:
        t, recs, ord_, tail = read_cache(p)
        if tag is None:
            tag = t
        elif t != tag:
            sys.exit(f'{p}: tag {t!r} is not {tag!r}: another compiler, not merged')
        new = [k for k in ord_ if k not in merged and k not in drop]
        for k in new:
            merged[k] = recs[k]
        order += new
        print(f'{p}: {len(recs)} records, {len(new)} new{f", {tail} trailing bytes dropped" if tail else ""}')
    with open(a.out, 'wb') as f:
        f.write(b'BDKC' + struct.pack('<I', 1) + tag)
        for k in order:
            f.write(struct.pack('<QI', k, len(merged[k])) + merged[k])
    t, back, _, tail = read_cache(a.out)
    assert t == tag and tail == 0 and back == merged, 'read-back mismatch'
    if drop:
        print(f'{len(drop)} keys left out: ' + ' '.join(f'{k:016X}' for k in sorted(drop)))
    print(f'{a.out}: {len(merged)} records, tag {tag.rstrip(bytes(1)).decode()}, read back whole')


if __name__ == '__main__':
    main()
