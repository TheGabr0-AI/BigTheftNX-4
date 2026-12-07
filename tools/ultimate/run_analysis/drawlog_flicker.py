#!/usr/bin/env python3
"""Theft4-NX (U47, docs/switch-port/25, DG1): the flicker captures of the debug menu (t4_glitch_capture), read.

    python drawlog_flicker.py renut_001.log [--all]

Each capture is four frames in a row of a still scene, every draw logged with its shaders, target, state, pipeline
key (pk), and three hashes: tx (the texture slots the two shaders read: fetch words, header, host descriptors), vc and
pc (the vertex and pixel float constants). Draws are matched across the four frames by their pass (target, depth) and,
since U49, by their content (shaders, counts, and the geometry's own objects from DG3) aligned in the pass, not by their
position in it. U49 DG3 adds each texture slot (header, base, format, size, host index): a changed tx is reported with
the slot and whether the game bound another texture or the host made the same one again. In a still scene a draw whose
inputs change between frames, or a draw that is there in some frames and not in others, is what flickers:
  - pk changes: another pipeline (variant) for the same draw;
  - tx changes with the same shaders: another texture or another host descriptor (a texture made again, released);
  - vc/pc A-B-A: constants that alternate (two lights, two states) rather than drift (animation);
  - a pass or a draw present only in some frames: work the game (or the renderer) does every other frame.
The report groups the changing draws by (vertex shader, pixel shader) and says which field changes and how.
"""
import argparse
import collections
import difflib
import re

DRAW = re.compile(r'\[drawlog\] frame (\d+) draw (\d+): vs (\w+) ps (\w+) prim (\d+) count (\d+) -> (\w+) (\d+) inst (\d+)'
                  r'(?: tess)? target (\d+)x(\d+) fmt (-?\d+) x(\d+) depth (-?\d+) ?(?:at )?(\w+) dc (\w+) sref (\w+)/(\w+) '
                  r'blend (\w+) mask (\w+) a2c (\d+) vfetch (\d+) bytes, exports (\d+)(?: pk (\w+))?')
EXTRA = re.compile(r' tx (\w+) vc (\w+) pc (\w+)(?: vb (\S+) pb (\S+))?(?: geo (\S+) slots (\S+))?')
GLOBAL_SHARE = 0.8  # U48 DG2: a constant block that changes in this share of the matched draws is the frame's own
CAPTURE = re.compile(r'\[drawlog\] U47 flicker capture (\d+) of at most \d+: frames (\d+) to (\d+)')
FIELDS = ('vs', 'ps', 'prim', 'count', 'kind', 'n', 'inst', 'w', 'h', 'fmt', 'ntargets', 'dfmt', 'daddr', 'dc', 'sref',
          'srefbf', 'blend', 'mask', 'a2c', 'vfetch', 'exports', 'pk')
COMPARED = ('pk', 'tx', 'vc', 'pc', 'dc', 'blend', 'mask', 'count', 'n', 'inst', 'sref')


def read(path):
    frames = collections.OrderedDict()
    captures = []
    for line in open(path, encoding='utf-8', errors='replace'):
        c = CAPTURE.search(line)
        if c:
            captures.append((int(c.group(1)), int(c.group(2)), int(c.group(3))))
            continue
        m = DRAW.search(line)
        if not m:
            continue
        g = m.groups()
        d = dict(zip(FIELDS, g[2:]))
        e = EXTRA.search(line, m.end())
        d['tx'], d['vc'], d['pc'], vb, pb, d['geo'], slots = e.groups() if e else ('-', '-', '-', None, None, None,
                                                                                    None)
        # U49 DG3: slot -> (header, base, format, size, host index)
        d['slots'] = ({s.split(':')[0]: tuple(s.split(':')[1:]) for s in slots.split(',')}
                      if slots and slots != '-' else None)
        d['blocks'] = ([('v', i, h) for i, h in enumerate(vb.split('.'))] +
                       [('p', i, h) for i, h in enumerate(pb.split('.'))]) if vb and pb else None
        frames.setdefault(int(g[0]), []).append(d)
    return frames, captures


def passes(draws):
    out = []
    for d in draws:
        key = (d['w'], d['h'], d['fmt'], d['ntargets'], d['dfmt'], d['daddr'])
        if not out or out[-1][0] != key:
            out.append((key, []))
        out[-1][1].append(d)
    return out


def pattern(values):
    """'A A A A' -> stable; 'A B A B' -> alternates; else changes."""
    names, labels = {}, []
    for v in values:
        names.setdefault(v, 'ABCDEFGH'[len(names)] if len(names) < 8 else '?')
        labels.append(names[v])
    return ' '.join(labels)


def draw_key(d):
    """U49: what makes a draw the same draw in another frame (its geometry's own objects when DG3 logged them)."""
    return (d['vs'], d['ps'], d['prim'], d['count'], d['vfetch'], d['inst'], d.get('geo'))


def align(lists):
    """U49: the draws of a pass matched across the frames by content, not by position: a draw that comes or goes (a
    passer-by, a car) no longer shifts every later draw onto another object (U48's index pairing made A-B-A-A texture
    'swaps' that were two objects). Returns (index in the first frame, [the draw in each frame]) for the draws found in
    every frame."""
    base = lists[0]
    maps = [list(range(len(base)))]
    for other in lists[1:]:
        sm = difflib.SequenceMatcher(None, [draw_key(d) for d in base], [draw_key(d) for d in other], autojunk=False)
        m = [None] * len(base)
        for blk in sm.get_matching_blocks():
            for t in range(blk.size):
                m[blk.a + t] = blk.b + t
        maps.append(m)
    out = []
    for j in range(len(base)):
        idx = [mp[j] for mp in maps]
        if all(i is not None for i in idx):
            out.append((j, [lst[i] for lst, i in zip(lists, idx)]))
    return out


SLOT_FIELDS = ('header', 'base', 'format', 'size', 'host index')


def slot_report(ds):
    """U49 DG3: which slots of a draw changed across the frames, and who changed them: another header or base is
    another texture the game bound; the host index alone is the same guest texture made again by the host."""
    if any(not d.get('slots') for d in ds):
        return ''
    parts = []
    for s in sorted({s for d in ds for s in d['slots']}, key=int):
        vals = [d['slots'].get(s) for d in ds]
        if len(set(vals)) == 1:
            continue
        if any(v is None for v in vals):
            parts.append(f'slot {s} read in some frames only')
            continue
        moved = [SLOT_FIELDS[i] for i in range(len(SLOT_FIELDS)) if len({v[i] for v in vals}) > 1]
        who = ('the game bound another texture' if {'header', 'base'} & set(moved) else
               'the host made the same texture again' if moved == ['host index'] else 'same address, ' + '/'.join(moved))
        parts.append(f'slot {s} {pattern(vals)} ({who}: ' +
                     ' / '.join(':'.join(v) for v in vals) + ')')
    return '; '.join(parts)


def block_report(matched):
    """U48 DG2: which constant blocks (16 registers each, v = vertex, p = pixel) change. Blocks changing in most draws
    are the frame's (camera, clock): listed once. The others, changing in a few draws only, are the candidates: listed
    by shader pair, with the registers to dump (renut_diag_ps_constants = "PSHASH:FIRST-LAST")."""
    if not matched:
        return
    per_block = collections.Counter()
    changes = []
    for k, j, ds in matched:
        moved = {(s, i) for (s, i, _h) in ds[0]['blocks']
                 if len({next(h for (s2, i2, h) in d['blocks'] if (s2, i2) == (s, i)) for d in ds}) > 1}
        per_block.update(moved)
        changes.append((k, j, ds, moved))
    glob = {b for b, n in per_block.items() if n >= GLOBAL_SHARE * len(matched)}
    print(f'  constant blocks changing in >= {GLOBAL_SHARE:.0%} of {len(matched)} draws (the frame\'s own): '
          + (', '.join(f'{s}c{16 * i}-{16 * i + 15}' for s, i in sorted(glob)) or 'none'))
    local = collections.defaultdict(lambda: [0, None])
    for k, j, ds, moved in changes:
        for b in sorted(moved - glob):
            entry = local[(ds[0]['vs'], ds[0]['ps'], b)]
            entry[0] += 1
            if entry[1] is None:
                vals = [next(h for (s2, i2, h) in d['blocks'] if (s2, i2) == b) for d in ds]
                entry[1] = (k, j, pattern(vals))
    if not local:
        print('  no constant block changes in a few draws only')
        return
    print('  constant blocks changing in a few draws only (the candidates):')
    for (vs, ps_, (s, i)), (n, (k, j, pat)) in sorted(local.items(), key=lambda kv: -kv[1][0])[:25]:
        dump = f'  dump: renut_diag_ps_constants = "{ps_}:{16 * i}-{16 * i + 15}"' if s == 'p' else ''
        print(f'    vs {vs} ps {ps_}: {s}c{16 * i}-{16 * i + 15} in {n} draw(s), e.g. pass {k} draw {j}: {pat}{dump}')


def report(frames, ids):
    fr = [frames[i] for i in ids if i in frames]
    if len(fr) < 2:
        print('  fewer than two frames in the log')
        return
    ps = [passes(f) for f in fr]
    print('  frames ' + ', '.join(f'{i}: {len(frames[i])} draws in {len(p)} passes' for i, p in zip(ids, ps)))
    npass = max(len(p) for p in ps)
    groups = collections.defaultdict(lambda: collections.Counter())
    examples = {}
    structural = []
    slot_changes = {}  # U49 DG3: (vs, ps) -> the first three texture changes' slots
    matched = []  # U48 DG2: the matched draws (one list of 4 per draw), for the constant blocks
    for k in range(npass):
        keys = [p[k][0] if k < len(p) else None for p in ps]
        if len(set(keys)) > 1:
            structural.append(f'  pass {k}: ' + ' / '.join('-' if x is None else f'{x[0]}x{x[1]} fmt {x[2]} x{x[3]}'
                                                            for x in keys))
            break  # the passes after a different one do not line up
        lists = [p[k][1] for p in ps]
        if len(set(len(x) for x in lists)) > 1:
            structural.append(f'  pass {k} ({keys[0][0]}x{keys[0][1]} fmt {keys[0][2]} x{keys[0][3]}): '
                              f'draws {" / ".join(str(len(x)) for x in lists)}')
        for j, ds in align(lists):
            have_blocks = all(d['blocks'] for d in ds)
            if have_blocks:
                matched.append((k, j, ds))
            for f in COMPARED:
                if have_blocks and f in ('vc', 'pc'):
                    continue  # the blocks say it better (camera and clock change vc/pc in every draw)
                vals = [d[f] for d in ds]
                if len(set(vals)) > 1:
                    pat = pattern(vals)
                    key = (ds[0]['vs'], ds[0]['ps'])
                    groups[key][(f, 'alternates' if len(set(vals)) == 2 and pat.split()[0] == pat.split()[-2] and
                                 len(vals) >= 3 else 'changes')] += 1
                    examples.setdefault((key, f), (k, j, pat, vals))
                    if f == 'tx' and len(slot_changes.setdefault(key, [])) < 3:
                        slot_changes[key].append((k, j, slot_report(ds)))
    for s in structural:
        print(s)
    block_report(matched)
    if not groups:
        print('  no draw changes between these frames in the logged fields')
        return
    ranked = sorted(groups.items(), key=lambda kv: -sum(kv[1].values()))
    for (vs, ps_), c in ranked[:40]:
        what = ', '.join(f'{f} {how} x{n}' for (f, how), n in sorted(c.items(), key=lambda x: -x[1]))
        print(f'  vs {vs} ps {ps_}: {what}')
        for (f, how) in list(c)[:3]:
            k, j, pat, vals = examples[((vs, ps_), f)]
            print(f'      e.g. pass {k} draw {j} {f}: {pat}  ({" / ".join(vals)})')
        for k, j, text in slot_changes.get((vs, ps_), []):
            if text:
                print(f'      texture slots of pass {k} draw {j}: {text}')


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument('log')
    args = ap.parse_args()
    frames, captures = read(args.log)
    if not captures:
        ids = sorted(frames)
        print(f'no U47 capture markers; {len(ids)} logged frames: {ids[:20]}')
        if len(ids) >= 2:
            report(frames, ids[:4])
        return
    for num, a, b in captures:
        print(f'capture {num}: frames {a}-{b}')
        report(frames, list(range(a, b + 1)))


if __name__ == '__main__':
    main()
