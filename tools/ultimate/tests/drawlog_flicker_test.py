"""U48 DG2: drawlog_flicker.py on a synthetic capture. Three draws over four frames: block p0 changes in every draw (the
frame's camera), block p5 alternates A-B-A-B in draw 1 only (a light). The report must call p0 the frame's own and
name draw 1's p5 as the only candidate, with the dump line for its pixel shader."""
import contextlib, io, os, sys, tempfile

sys.path.insert(0, os.path.join(os.path.dirname(__file__), '..', 'run_analysis'))
import drawlog_flicker as df


def line(frame, draw, ps, pblocks):
    vb = '.'.join(['00000000'] * 16)
    pb = '.'.join(pblocks)
    return (f'[drawlog] frame {frame} draw {draw}: vs 00000000000000AA ps {ps} prim 4 count 6 -> indices 6 inst 1 '
            f'target 1280x720 fmt 1 x2 depth 3 at 00001000 dc 00000006 sref 000000/000000 blend 00000000 mask F a2c 0 '
            f'vfetch 0 bytes, exports 1 pk 0000000000000001; colour at 00002000, guest colour format 6 key 0; viewport '
            f'0 0 1280 720 scissor 0 0 1280 720 screen space 0 tx 0000000000000001 vc {frame:016X} pc {frame:016X} '
            f'vb {vb} pb {pb}\n')


def main():
    text = '[drawlog] U47 flicker capture 1 of at most 8: frames 10 to 13\n'
    for f in range(10, 14):
        for d, ps in enumerate(('00000000000000B0', '00000000000000B1', '00000000000000B2')):
            blocks = ['00000000'] * 16
            blocks[0] = f'{f:08X}'  # the camera: every draw, every frame
            if d == 1:
                blocks[5] = 'AAAAAAAA' if f % 2 == 0 else 'BBBBBBBB'  # the light
            text += line(f, d, ps, blocks)
    with tempfile.NamedTemporaryFile('w', suffix='.log', delete=False) as t:
        t.write(text)
    frames, captures = df.read(t.name)
    out = io.StringIO()
    with contextlib.redirect_stdout(out):
        df.report(frames, list(range(10, 14)))
    os.remove(t.name)
    s = out.getvalue()
    assert "(the frame's own): pc0-15" in s, s
    assert 'ps 00000000000000B1: pc80-95 in 1 draw(s)' in s and 'A B A B' in s, s
    assert 'renut_diag_ps_constants = "00000000000000B1:80-95"' in s, s
    assert 'B0: pc80' not in s and 'B2: pc80' not in s, s
    assert 'vc changes' not in s and 'pc changes' not in s, s  # the whole-array hashes are left out with blocks
    print('drawlog_flicker_test PASS')


if __name__ == '__main__':
    main()
