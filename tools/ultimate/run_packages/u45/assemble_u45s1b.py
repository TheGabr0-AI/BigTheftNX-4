"""U45 session 1b: the console run folder out/console-runs/u45s1b from package_switch.py's output
out/console-runs/u45pgogen2-base (the second U45 PGO training NRO): PGO_TRAINING (the NRO and its toml) and CACHE_SD
(empty: the SD's shader cache after the run, for the beta). No DKSH cache in the package (the SD's stays).
Refuses to overwrite."""
import hashlib, json, os, shutil, sys

R = r'C:\dev\Theft4-NX-clean\out'
base = os.path.join(R, 'console-runs', 'u45pgogen2-base')
out = os.path.join(R, 'console-runs', 'u45s1b')
var = os.path.join(R, 'u45', 'variants-s1b')
SD = os.path.join('COPY_TO_SD', 'switch', 'theft4-ultimate')
if os.path.exists(out):
    sys.exit(f'{out} exists: nothing is overwritten')


def sha256(p):
    h = hashlib.sha256()
    with open(p, 'rb') as f:
        for b in iter(lambda: f.read(1 << 20), b''):
            h.update(b)
    return h.hexdigest()


rec = json.load(open(os.path.join(base, 'package.json'), encoding='utf-8'))
assert rec['nro']['name'] == 'Theft4-NX U45 - PGO training 2', rec['nro']['name']
assert rec['cmake_options'].get('BANJO_PGO', '').lower() == 'generate', rec['cmake_options'].get('BANJO_PGO')
assert rec['build_commit_stamp'].endswith('+u45trn2') and not rec['uncommitted_changes'], rec['build_commit_stamp']
for sub in ('PGO_TRAINING', 'CACHE_SD'):
    os.makedirs(os.path.join(out, sub))
nro = os.path.join(out, 'PGO_TRAINING', 'theft4-ultimate-u45-pgo-training2.nro')
shutil.copy2(os.path.join(base, SD, 'theft4-ultimate.nro'), nro)
shutil.copy2(os.path.join(var, 'gta4-U45-training2.toml'), os.path.join(out, 'PGO_TRAINING', 'gta4.toml'))
readme = open(os.path.join(os.path.dirname(os.path.abspath(__file__)), 'LEGGIMI-U45-sessione1b.template.txt'),
              encoding='utf-8').read()
readme = (readme.replace('{STAMP_T}', rec['build_commit_stamp']).replace('{BYTES_T}', f'{os.path.getsize(nro):,}')
          .replace('{SHA_T}', sha256(nro)))
assert '{' not in readme, 'a placeholder is left in the README'
open(os.path.join(out, 'LEGGIMI-U45-sessione1b.txt'), 'w', encoding='utf-8', newline='\r\n').write(readme)
files = {}
for d, _, fs in os.walk(out):
    for n in fs:
        p = os.path.join(d, n)
        files[os.path.relpath(p, out).replace(os.sep, '/')] = {'bytes': os.path.getsize(p), 'sha256': sha256(p)}
with open(os.path.join(out, 'SHA256SUMS.txt'), 'w', encoding='utf-8', newline='\n') as f:
    for rel, x in sorted(files.items()):
        f.write(f'{x["sha256"]} *{rel}  ({x["bytes"]} bytes)\n')
with open(os.path.join(out, 'package.json'), 'w', encoding='utf-8', newline='\n') as f:
    json.dump(dict(rec, what='Theft4-NX U45 session 1b (the PGO training again, U45trn layout)', files=files), f, indent=2)
    f.write('\n')
for rel, x in sorted(files.items()):
    print(f'{x["sha256"][:16]} {x["bytes"]:>10} {rel}')
