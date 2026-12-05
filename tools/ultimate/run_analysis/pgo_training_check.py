"""pgo_training_check.py <logs folder of a PGO training run> [--max-frozen-pct 3]

Is a training run's profile usable? Reads logs/rex/rex_profile.log (10 s intervals: fps, clocks) and
logs/rex/banjo_profiler.log (the stall watchdog). The counts of an instrumented NRO are execution counts: a frozen game
keeps its audio threads looping (U45 session 1: 7 of 14 minutes frozen, the mixer and the spin waits counted, the
game's frame code not), so the run must have played, at stock clocks, nearly all of its time.
Verdict OK when: the time without frames is under --max-frozen-pct of the played time, no stall over 10 s, and every
interval at CPU 1020 / GPU 460.8 / memory 1331.2 MHz (the HOME menu's last intervals excepted)."""
import os, re, sys

STOCK = ('1020.0', '460.8', '1331.2')


def main():
    args = sys.argv[1:]
    limit = 3.0
    if '--max-frozen-pct' in args:
        i = args.index('--max-frozen-pct')
        limit = float(args[i + 1])
        del args[i:i + 2]
    logs = args[0]
    prof = os.path.join(logs, 'rex', 'rex_profile.log')
    watch = os.path.join(logs, 'rex', 'banjo_profiler.log')
    rows = []  # (seconds, fps, clocks)
    head = re.compile(r'^==== ([\d.]+) s \| mode: \w+ \| game ([\d.]+) fps')
    clk = re.compile(r'clocks: CPU ([\d.]+) MHz, GPU ([\d.]+) MHz, memory ([\d.]+) MHz')
    for line in open(prof, encoding='utf-8', errors='replace'):
        m = head.match(line)
        if m:
            rows.append([float(m[1]), float(m[2]), None])
        elif rows and rows[-1][2] is None:
            c = clk.search(line)
            if c:
                rows[-1][2] = c.groups()
    rows = rows[1:]  # the startup line
    total = sum(r[0] for r in rows)
    first = next((i for i, r in enumerate(rows) if 0 < r[1] < 45), None)  # the first interval of play (not the menus)
    played = sum(r[0] for r in rows[first:]) if first is not None else 0.0
    # The closing (HOME menu: the system raises the CPU clock, no frames): the trailing intervals at 0 fps.
    end = len(rows)
    while end > 0 and rows[end - 1][1] == 0:
        end -= 1
    off = [(i, r[2]) for i, r in enumerate(rows[:end]) if r[2] is not None and r[2] != STOCK]
    stalls, open_stall = [], 0.0
    for line in open(watch, encoding='utf-8', errors='replace'):
        m = re.match(r'^\[stall\] #(\d+) ended: frames resumed after ([\d.]+) s', line)
        if m:
            stalls.append(float(m[2]))
            open_stall = 0.0
            continue
        m = re.match(r'^\[stall\] #(\d+) dump \d+: no frame for ([\d.]+) s', line)
        if m:
            open_stall = float(m[2])
    if open_stall:
        stalls.append(open_stall)  # still frozen when the log ends (the run closed during it): at least this long
    frozen = sum(stalls)
    pct = 100.0 * frozen / played if played else 100.0
    print(f'run {total / 60:.1f} min, played from interval {first} ({played / 60:.1f} min); '
          f'{len(stalls)} stalls over 1 s, {frozen:.0f} s without frames ({pct:.1f} % of the play), '
          f'longest {max(stalls, default=0):.1f} s' + (f'; still frozen at the end ({open_stall:.1f} s+)' if open_stall else ''))
    print(f'clocks off stock in {len(off)} of {end} intervals' + (f': {off[:3]}' if off else ' (all 1020/460.8/1331.2)'))
    ok = pct < limit and max(stalls, default=0) <= 10 and not off and played > 0
    print('VERDICT:', 'OK - the profile can be merged' if ok else 'NOT USABLE - do not merge or build with it')
    return 0 if ok else 1


if __name__ == '__main__':
    sys.exit(main())
