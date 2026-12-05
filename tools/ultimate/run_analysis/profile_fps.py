"""profile_fps.py <logs folder> [<logs folder> ...]: fps of a console run from logs/rex/rex_profile.log alone (works at
log_level "warn", where ReNut's 10 s lines are missing). Per run and per clock set (sys-clk OC and the firmware's own
RAM boost show up as separate rows): 10 s intervals, mean fps, the worst 10 % interval, the minimum, mean CPU total, the
busiest threads. Gameplay = mode normal and 1-55 fps (menus and loading run at 60; "per frame: N draws" is 0 on
deko3d, so it cannot pick the street)."""
import os, re, statistics as st, sys

HEAD = re.compile(r'^==== ([\d.]+) s \| mode: (\w+) \| game ([\d.]+) fps \| CPU total (\d+)%')
CLK = re.compile(r'clocks: CPU ([\d.]+) MHz, GPU ([\d.]+) MHz, memory ([\d.]+) MHz')
THR = re.compile(r'^-- thread \d+ "([^"]*)": CPU ([\d.]+)%')


def blocks(path):
    cur = None
    for line in open(path, encoding='utf-8', errors='replace'):
        m = HEAD.match(line)
        if m:
            if cur:
                yield cur
            cur = {'mode': m[2], 'fps': float(m[3]), 'cpu': int(m[4]), 'clk': None, 'thr': {}}
            continue
        if not cur:
            continue
        if (m := CLK.search(line)):
            cur['clk'] = (m[1], m[2], m[3])
        elif (m := THR.match(line)):
            cur['thr'][m[1]] = cur['thr'].get(m[1], 0.0) + float(m[2])
    if cur:
        yield cur


def one(b):
    fps = sorted(x['fps'] for x in b)
    thr = {}
    for x in b:
        for k, v in x['thr'].items():
            thr.setdefault(k, []).append(v)
    top = sorted(((st.median(v), k) for k, v in thr.items()), reverse=True)[:9]
    return {'n': len(b), 'fps': st.mean(fps), 'p10': fps[len(fps) // 10], 'min': fps[0],
            'cpu': st.mean(x['cpu'] for x in b), 'top': top}


def summary(logs):
    play = [x for x in blocks(os.path.join(logs, 'rex', 'rex_profile.log')) if x['mode'] == 'normal' and 1 < x['fps'] < 55]
    return [(clk, one([x for x in play if x['clk'] == clk])) for clk in sorted({x['clk'] for x in play}, key=str)]


if __name__ == '__main__':
    for logs in sys.argv[1:]:
        print(logs)
        for clk, s in summary(logs):
            print(f"  clocks {'/'.join(clk or ('?',))}: {s['n']} x 10 s, fps mean {s['fps']:.1f}, worst-10% {s['p10']:.1f}, "
                  f"min {s['min']:.1f}; CPU {s['cpu']:.0f} %")
            print('    threads (median % of a core): ' + ', '.join(f'{k} {v:.0f}' for v, k in s['top']))
