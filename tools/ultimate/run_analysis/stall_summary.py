"""stall_summary.py banjo_profiler.log [names...]: one line per stall-watchdog dump with the CPU ms each named thread
got since the previous look ('*' = in guest/host code, not in a system call) and the main thread's wait.
Shows starvation: a thread running ('*') with ~0 ms while higher-priority threads on its core burn time."""
import re, sys

log = sys.argv[1]
names = sys.argv[2:] or ['T4 Path', 'T4 Mixer', 'XMA Decoder', 'T4 RageAudio', 'uam compile', 'T4 Streamer',
                         'rnbg ring cleaner', 'rnbg pipeline prebuild worker', 'Main XThread']
HEAD = re.compile(r'^\[stall\] #(\d+) dump (\d+): no frame for ([\d.]+) s')
THR = re.compile(r'^\[stall\]   (.+?): (?:not )?paused, ([\d.]+) ms of CPU since the last look;?( in svc 0x\w+)?')
WAIT = re.compile(r'^\[stall\]     Main XThread \(F waits on (\S+) \((\w+)\)')
cur = None
rows = []
for line in open(log, encoding='utf-8', errors='replace'):
    m = HEAD.match(line)
    if m:
        cur = {'id': f'#{m[1]}.{m[2]}', 's': m[3], 'wait': ''}
        rows.append(cur)
        continue
    if cur is None:
        continue
    m = THR.match(line)
    if m:
        for n in names:
            if m[1].startswith(n[:15]):
                v = f'{float(m[2]):.0f}' + ('' if m[3] else '*')
                cur[n] = cur[n] + '/' + v if n in cur else v
        continue
    m = WAIT.match(line)
    if m:
        cur['wait'] = f'{m[2]} {m[1]}'
print('dump     no-frame-s ' + ' | '.join(n[:12] for n in names) + ' | main waits')
for r in rows:
    print(f"{r['id']:<8} {r['s']:>6}  " + ' | '.join(f"{r.get(n, '-'):>12}" for n in names) + f" | {r['wait']}")
