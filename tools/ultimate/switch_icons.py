#!/usr/bin/env python3
"""BigTheftNX-4 (A4, docs/A4_PLAN.md section 7): Nintendo Switch button icons in place of the Xbox 360 ones, and nothing else.

The icons are Aibex-dre's, from NoFlicker Plus 1.1 (GPL-3.0; its PATCHER.html, which the user has). That patcher also
changes the timecycle (colours, the 600 m far clip), effects, litter and the NM parameters: this tool takes only the
button dictionary of xbox360.rpf (the RSC5 texture dictionary at 0x2E19800: a_butt ... y_butt, sticks, D-pad, the
system buttons; 34 of its 38 textures change, the four arrows do not). The controls do not change: with
input_xbox_layout = true (the default) the bottom button, B, presses the game's A, and the icons show B there.
Not covered: controller.dds (the pause menu's pad picture, another dictionary), which the patch does not change.

The patch region is an XOR delta with a CRC-32 of the original and of the result: the input must be the European
Xbox 360 file it was made for, unmodified in that region. The output is a new file; the input is never written.
Nothing of the game is in this tool or in what it reads from the patcher (the delta is useless without the file).

  python tools/ultimate/switch_icons.py --patcher PATCHER.html --rpf xbox360.rpf --out xbox360-switch-icons.rpf
  python tools/ultimate/switch_icons.py --patcher PATCHER.html --delta-out switch_icons.t4d
  python tools/ultimate/switch_icons.py --self-test

C4 (IC1): --delta-out writes the region alone for the NRO's read filter (app/src/cpu/gta4_switch_icons.cpp), which
checks the original bytes on the console and changes the reads only: "T4ICON01", offset, length, crc of the original,
crc of the result, the rpf's size (u32 little endian), the XOR bytes. Needs the patcher only (no game file). It is
Aibex-dre's data (GPL-3.0): the private package carries it, credited; the public repository does not.
Exit 0 written (or already patched: then nothing is written), 1 the file is not the one expected, 2 usage.
"""
import argparse
import base64
import json
import os
import re
import struct
import sys
import zlib

RPF_SIZE = 60323840  # the European xbox360.rpf (PATCHER.html's "x360" size)
ICONS_AT = 0x2E19810  # the button dictionary's compressed stream (its RSC5 header at 0x2E19800, unchanged)


def icon_region(patcher_text):
    """(offset, crc of the original, crc of the result, xor bytes) of the icon region, from PATCHER.html's data."""
    m = re.search(r'const D=(\{.*?\});\s*const T=', patcher_text, re.S)
    if not m:
        raise ValueError('not NoFlicker Plus 1.1\'s PATCHER.html (no data block)')
    data = json.loads(m.group(1))
    x360 = data['x360']
    if x360['size'] != RPF_SIZE:
        raise ValueError(f'the patcher is for an xbox360.rpf of {x360["size"]} bytes, not {RPF_SIZE}')
    rows = [r for r in x360['r'] if r[0] == ICONS_AT]
    if len(rows) != 1:
        raise ValueError(f'the patcher has no region at {ICONS_AT:#x}')
    off, crc_orig, crc_new, delta = rows[0][:4]
    return off, crc_orig, crc_new, base64.b64decode(delta)


def apply(rpf, region):
    """The patched bytes, or None when rpf already holds the icons. Raises ValueError for another file."""
    off, crc_orig, crc_new, delta = region
    if len(rpf) != RPF_SIZE:
        raise ValueError(f'xbox360.rpf is {len(rpf)} bytes, not {RPF_SIZE}: another release or a modified file')
    if rpf[off - 16:off - 12] != b'RSC\x05':
        raise ValueError('no resource where the button dictionary should be')
    now = zlib.crc32(rpf[off:off + len(delta)])
    if now == crc_new:
        return None
    if now != crc_orig:
        raise ValueError('the button dictionary is not the original one (another mod changed it?)')
    out = bytearray(rpf)
    for i, x in enumerate(delta):
        out[off + i] ^= x
    if zlib.crc32(out[off:off + len(delta)]) != crc_new:
        raise ValueError('the result does not match the patch')
    return bytes(out)


def delta_file(region):
    off, crc_orig, crc_new, delta = region
    return b'T4ICON01' + struct.pack('<5I', off, len(delta), crc_orig, crc_new, RPF_SIZE) + delta


def self_test():
    # A synthetic file (no game data): the region's crcs made from it, applied, re-applied, refused when changed.
    rpf = bytearray(RPF_SIZE)
    rpf[ICONS_AT - 16:ICONS_AT - 12] = b'RSC\x05'
    orig = bytes(range(256)) * 4
    rpf[ICONS_AT:ICONS_AT + len(orig)] = orig
    new = bytes((b * 7 + 3) & 0xFF for b in orig)
    region = (ICONS_AT, zlib.crc32(orig), zlib.crc32(new), bytes(a ^ b for a, b in zip(orig, new)))
    out = apply(bytes(rpf), region)
    assert out[ICONS_AT:ICONS_AT + len(new)] == new and out[:ICONS_AT] == bytes(rpf[:ICONS_AT])
    assert apply(out, region) is None
    bad = bytearray(rpf)
    bad[ICONS_AT] ^= 1
    for wrong in (bytes(bad), bytes(rpf[:-1])):
        try:
            apply(wrong, region)
            raise AssertionError('a wrong file was accepted')
        except ValueError:
            pass
    blob = delta_file(region)
    assert blob[:8] == b'T4ICON01' and struct.unpack('<5I', blob[8:28]) == (ICONS_AT, len(orig), region[1], region[2],
                                                                            RPF_SIZE) and blob[28:] == region[3]
    print('switch_icons: self-test PASS')
    return 0


def main():
    ap = argparse.ArgumentParser(description=__doc__.split('\n\n')[0])
    ap.add_argument('--patcher', help="NoFlicker Plus 1.1's 2-PAKET-LENGKAP/PATCHER.html")
    ap.add_argument('--rpf', help='your own xbox360.rpf (European Xbox 360 release); read only')
    ap.add_argument('--out', help='the new file (must not exist)')
    ap.add_argument('--delta-out', help='C4: the region for the NRO\'s read filter (switch_icons.t4d; must not exist)')
    ap.add_argument('--self-test', action='store_true')
    a = ap.parse_args()
    if a.self_test:
        return self_test()
    if a.patcher and a.delta_out:
        if os.path.exists(a.delta_out):
            print(f'switch_icons: {a.delta_out} exists: choose a new name (nothing is overwritten)')
            return 2
        try:
            region = icon_region(open(a.patcher, encoding='utf-8', errors='replace').read())
        except (ValueError, KeyError, OSError) as e:
            print(f'switch_icons: {e}')
            return 1
        with open(a.delta_out, 'xb') as f:
            f.write(delta_file(region))
        print(f'switch_icons: {a.delta_out} written ({len(region[3])} bytes at {region[0]:#x})')
        return 0
    if not (a.patcher and a.rpf and a.out):
        ap.print_usage()
        return 2
    if os.path.exists(a.out):
        print(f'switch_icons: {a.out} exists: choose a new name (nothing is overwritten)')
        return 2
    try:
        region = icon_region(open(a.patcher, encoding='utf-8', errors='replace').read())
        out = apply(open(a.rpf, 'rb').read(), region)
    except (ValueError, KeyError, OSError) as e:
        print(f'switch_icons: {e}')
        return 1
    if out is None:
        print(f'switch_icons: {a.rpf} already has the Switch icons: nothing written')
        return 0
    with open(a.out, 'xb') as f:
        f.write(out)
    print(f'switch_icons: {a.out} written ({len(region[3])} bytes of the button dictionary changed, crc checked)')
    return 0


if __name__ == '__main__':
    sys.exit(main())
