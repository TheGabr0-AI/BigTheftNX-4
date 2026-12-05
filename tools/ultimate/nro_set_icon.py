"""Replace the icon inside a built NRO (its ASET section) without rebuilding it: the code and the romfs stay byte for
byte, so a PGO build keeps its profile. hbmenu and forwarder makers read this icon (and the NACP's name and version).
    python tools/ultimate/nro_set_icon.py IN.nro ICON.jpg OUT.nro [NAME VERSION]      (OUT must not exist)
NAME / VERSION, when given, replace the NACP's title in every language that has one, and its version string.
The icon must be a 256x256 baseline JPEG (tools/ultimate/make_switch_icon.py makes ours)."""
import os, struct, sys


def jpeg_size(j):
    """(width, height, progressive) of a JPEG, from its SOF marker."""
    assert j[:2] == b'\xff\xd8', 'not a JPEG'
    i = 2
    while i + 9 < len(j):
        assert j[i] == 0xFF, 'bad JPEG marker'
        m = j[i + 1]
        if m in (0xC0, 0xC1, 0xC2):
            h, w = struct.unpack_from('>HH', j, i + 5)
            return w, h, m == 0xC2
        i += 2 + struct.unpack_from('>H', j, i + 2)[0]
    raise AssertionError('no SOF marker')


def retitle(nacp, name, version):
    """The NACP with NAME in each language's title that is set (0x300 bytes each: title 0x200, author 0x100)."""
    n, v = name.encode(), version.encode()
    assert len(n) < 0x200 and len(v) < 0x10 and len(nacp) >= 0x3070
    out = bytearray(nacp)
    for i in range(16):
        if out[i * 0x300]:
            out[i * 0x300:i * 0x300 + 0x200] = n.ljust(0x200, b'\0')
    out[0x3060:0x3070] = v.ljust(0x10, b'\0')
    return bytes(out)


def set_icon(nro, icon, name=None, version=None):
    size = struct.unpack_from('<I', nro, 0x18)[0]  # the NRO image's size: ASET starts right after it
    assert nro[0x10:0x14] == b'NRO0' and nro[size:size + 4] == b'ASET', 'not an NRO with an ASET section'
    (io, isz), (no, nsz), (ro, rsz) = (struct.unpack_from('<QQ', nro, size + 8 + 16 * k) for k in range(3))
    nacp = nro[size + no:size + no + nsz]
    if name:
        nacp = retitle(nacp, name, version or '')
    romfs = nro[size + ro:size + ro + rsz]
    head = 0x38  # magic, version, then icon / nacp / romfs (offset, size) pairs
    i_off, n_off = head, head + len(icon)
    r_off = n_off + len(nacp) if rsz else 0
    aset = struct.pack('<4sI', b'ASET', struct.unpack_from('<I', nro, size + 4)[0])
    aset += struct.pack('<QQQQQQ', i_off, len(icon), n_off, len(nacp), r_off, rsz)
    return nro[:size] + aset + icon + nacp + romfs


if __name__ == '__main__':
    src, ico, dst = sys.argv[1:4]
    name, version = (sys.argv[4:6] + [None, None])[:2]
    if os.path.exists(dst):
        sys.exit(f'{dst} exists: nothing overwritten')
    icon = open(ico, 'rb').read()
    w, h, prog = jpeg_size(icon)
    assert (w, h) == (256, 256) and not prog, f'icon must be a 256x256 baseline JPEG ({w}x{h}, progressive {prog})'
    nro = open(src, 'rb').read()
    out = set_icon(nro, icon, name, version)
    size = struct.unpack_from('<I', out, 0x18)[0]
    assert out[:size] == nro[:size]
    io, isz = struct.unpack_from('<QQ', out, size + 8)
    assert out[size + io:size + io + isz] == icon  # self-check: the icon reads back
    no, nsz = struct.unpack_from('<QQ', out, size + 24)
    assert not name or out[size + no:size + no + len(name)] == name.encode()  # and the title
    open(dst, 'wb').write(out)
    print(f'{dst}: {len(out):,} bytes, icon {len(icon):,} bytes')
