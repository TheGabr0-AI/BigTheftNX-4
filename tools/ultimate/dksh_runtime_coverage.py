#!/usr/bin/env python3
"""BigTheftNX-4 (A4): how many of the run-time variants console sessions compiled a DKSH cache already holds.

    python tools/ultimate/dksh_runtime_coverage.py CACHE.bin SESSION/deko3d.log [MORE/deko3d.log ...] [--glsl DIR]

Each "run-time variant (stage S, N bytes, base B bytes HASH): ID V;..." line of a deko3d.log names its base GLSL (FNV-1a
64 of the text, B bytes) and its specialization words. The variant's cache key is the FNV-1a 64 of that GLSL with the
words that differ from the shader's defaults inserted as #defines after its first line (ultimate/tools/
deko3d_variant_cache.py variant_text: the NRO's own key). Prints per log: distinct variants, blocking ones, how many the
cache holds; and the missing ones. Exit 1 if any is missing or a base is not in --glsl (another shader package).
"""
import argparse
import os
import re
import struct
import sys

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..', 'ultimate', 'tools'))
import deko3d_variant_cache as dvc  # noqa: E402

RT = re.compile(r'(blocking[^:]*?)?run-time variant \(stage (\d+), \d+ bytes, base (\d+) bytes ([0-9a-f]{16})\): (.*)$')


def cache_keys(path):
    d = open(path, 'rb').read()
    assert d[:4] == b'BDKC' and struct.unpack_from('<I', d, 4)[0] == 1, f'{path}: not a version 1 DKSH cache'
    keys, at = set(), 24
    while at + 12 <= len(d):
        k, n = struct.unpack_from('<QI', d, at)
        keys.add(k)
        at += 12 + n
    return keys


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument('cache')
    ap.add_argument('logs', nargs='+')
    ap.add_argument('--glsl', default=os.path.join(dvc.ROOT, 'out', 'deko3d_shaders', 'glsl_opt'))
    a = ap.parse_args()
    have = cache_keys(a.cache)
    by_size = {}
    for n in os.listdir(a.glsl):
        by_size.setdefault(os.path.getsize(os.path.join(a.glsl, n)), []).append(n)
    texts = {}  # base hash -> GLSL text

    def base(size, want):
        if want in texts:
            return texts[want]
        for n in by_size.get(size, []):
            t = open(os.path.join(a.glsl, n), 'rb').read()
            if dvc.fnv1a64(t) == want:
                texts[want] = t
                return t
        texts[want] = None
        return None

    bad = 0
    for log in a.logs:
        seen, blocking, missing, unmatched = {}, set(), [], 0
        for line in open(log, encoding='utf-8', errors='replace'):
            m = RT.search(line)
            if not m:
                continue
            want = int(m.group(4), 16)
            t = base(int(m.group(3)), want)
            if t is None:
                unmatched += 1
                continue
            spec = {}
            for item in (x.strip() for x in m.group(5).split(';') if x.strip()):
                k, v = item.split()
                spec[int(k)] = int(v.rstrip('u'))
            glsl = t.decode('utf-8', 'replace')
            key = dvc.fnv1a64(dvc.variant_text(glsl, dvc.variant_defines(dvc.spec_defaults(glsl), spec)).encode())
            seen[key] = m.group(0)[-120:]
            if m.group(1):
                blocking.add(key)
        for k, txt in seen.items():
            if k not in have:
                missing.append(txt)
        held_b = len([k for k in blocking if k in have])
        print(f'{log}: {len(seen)} distinct run-time variants ({len(blocking)} blocking): cache holds '
              f'{len(seen) - len(missing)} ({held_b} of the blocking); {unmatched} lines with a base not in --glsl')
        for txt in missing[:10]:
            print('   missing:', txt)
        bad += len(missing) + unmatched
    sys.exit(1 if bad else 0)


if __name__ == '__main__':
    main()
