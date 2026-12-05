"""session_summary.py <logs folder> [<out folder>]: one console launch's logs (the SD's logs/ or sessioni/NNNN/, or a
copy) summed up in <out>/riepilogo.txt, and each DG1 flicker capture copied to <out>/dg1_capture_N.log (the draws of
its four frames, out of the general log). Reads only; <out> defaults to the logs folder. Used by
tools/ultimate/raccogli_sessioni.ps1. Every number comes from the logs; a missing source is said, not guessed."""
import glob, os, re, sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import profile_fps  # noqa: E402

PACE = re.compile(r'\[renut\] frame pacing .*?1 % low ([\d.]+) fps.*?percentiles ([\d.]+) / ([\d.]+) / ([\d.]+) / '
                  r'([\d.]+) ms')
CAPTURE = re.compile(r'\[drawlog\] U4\d flicker capture (\d+) of at most \d+: frames (\d+) to (\d+)')
DRAWFRAME = re.compile(r'\[drawlog\] frame (\d+) ')
AUDIO = re.compile(r'audio: \d+ client blocks mixed, (\d+) requests without data')


def renut_logs(logs):
    def order(p):  # renut_001.6.log (oldest) ... renut_001.1.log, renut_001.log (newest)
        m = re.search(r'renut_(\d+)(?:\.(\d+))?\.log$', p)
        return (int(m[1]), -int(m[2] or 0)) if m else (0, 0)
    return sorted(glob.glob(os.path.join(logs, 'renut_*.log')), key=order)


def main():
    logs = sys.argv[1]
    out = sys.argv[2] if len(sys.argv) > 2 else logs
    os.makedirs(out, exist_ok=True)
    lines = []
    prof = os.path.join(logs, 'rex', 'rex_profile.log')
    if os.path.isfile(prof):
        with open(prof, encoding='utf-8', errors='replace') as f:
            lines.append(f'build: {f.readline().strip()}')
        for clk, s in profile_fps.summary(logs):
            tag = 'STOCK' if clk == ('1020.0', '460.8', '1331.2') else 'OC / not stock'
            lines.append(f"clocks {'/'.join(clk or ('?',))} ({tag}): {s['n']} x 10 s of play, fps mean {s['fps']:.1f}, "
                         f"worst 10 s {s['min']:.1f}, worst-10% {s['p10']:.1f}; CPU {s['cpu']:.0f} % of 400")
            lines.append('  threads (median % of a core): ' + ', '.join(f'{k} {v:.0f}' for v, k in s['top']))
        nodata = sum(int(m[1]) for m in AUDIO.finditer(open(prof, encoding='utf-8', errors='replace').read()))
        lines.append(f'audio requests without data (underruns), whole launch: {nodata}')
    else:
        lines.append('no rex/rex_profile.log (logging off, or the folder is not a launch\'s logs)')
    watch = os.path.join(logs, 'rex', 'banjo_profiler.log')
    if os.path.isfile(watch):
        stalls = re.findall(r'^\[stall\] #(\d+) dump \d+: no frame for ([\d.]+) s', open(watch, encoding='utf-8',
                                                                                      errors='replace').read(), re.M)
        lines.append(f'stall watchdog dumps: {len(stalls)}' + (f', longest {max(float(s) for _, s in stalls):.1f} s'
                                                              if stalls else ''))
    paces, captures, preset = [], 0, None
    cap_file, cap_until = None, -1
    for path in renut_logs(logs):
        for line in open(path, encoding='utf-8', errors='replace'):
            if preset is None and '[bench] t4_preset' in line:
                preset = line.split('[bench] ', 1)[1].strip()[:300]
            if (m := PACE.search(line)):
                paces.append(tuple(float(x) for x in m.groups()))
            if (m := CAPTURE.search(line)):
                captures += 1
                if cap_file:
                    cap_file.close()
                cap_file = open(os.path.join(out, f'dg1_capture_{m[1]}.log'), 'w', encoding='utf-8')
                cap_until = int(m[3])
                cap_file.write(line)
                continue
            if cap_file and (m := DRAWFRAME.search(line)):
                if int(m[1]) > cap_until:
                    cap_file.close()
                    cap_file = None
                else:
                    cap_file.write(line)
    if cap_file:
        cap_file.close()
    lines.append(f'preset: {preset or "(no [bench] t4_preset line)"}')
    if paces:
        lows = sorted(p[0] for p in paces)
        lines.append(f'frame pacing ({len(paces)} x 10 s, info log): worst 1 % low {lows[0]:.1f} fps, median 1 % low '
                     f'{lows[len(lows) // 2]:.1f} fps; worst p99 {max(p[3] for p in paces):.1f} ms')
    else:
        lines.append('frame pacing: no 10 s lines (log_level warn); see the bench segments')
    segs = sorted(glob.glob(os.path.join(logs, 'bench', 'seg_*.txt')))
    lines.append(f'bench segments: {len(segs)}')
    for s in segs:
        with open(s, encoding='utf-8', errors='replace') as f:
            head = [f.readline().strip() for _ in range(2)]
        lines.append(f'  {os.path.basename(s)}: {head[0]} | {head[1]}')
    lines.append(f'DG1 flicker captures: {captures}' + (' (dg1_capture_N.log next to this file)' if captures else ''))
    text = '\n'.join(lines) + '\n'
    with open(os.path.join(out, 'riepilogo.txt'), 'w', encoding='utf-8') as f:
        f.write(text)
    print(text, end='')


if __name__ == '__main__':
    main()
