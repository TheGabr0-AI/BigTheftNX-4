"""U47 session 1 (docs/switch-port/25 section 25.5): the console run folder out/console-runs/u47 from package_switch.py's
outputs out/console-runs/u47pgogen-base (T: the U47 PGO training NRO) and out/console-runs/u46pgo-base (the U46 PGO,
to play), with the SD's shader cache as it was at the end of U46's session 1 (out/console-runs/u46/AVVIO-N-GLITCH: the
U46 DKSH cache plus the variants both U46 launches added; U47 has the same shaders).
  COPY_TO_SD/switch/theft4-ultimate/  the two NROs and the four cache files
  PGO_TRAINING/gta4.toml, AVVIO-2-LAMPEGGI/gta4.toml (out/u47/variants-s1, make_tomls_u47.py), GIOCARE-U46/gta4.toml
  CACHE_SD_PRIMA/ (empty: the SD's cache copied there before the session), elf-T/, elf-U46/ (profiles, crash addresses)
Refuses to overwrite."""
import hashlib, json, os, shutil, sys

R = r'C:\dev\Theft4-NX-clean\out'
HERE = os.path.dirname(os.path.abspath(__file__))
base_t = os.path.join(R, 'console-runs', 'u47pgogen-base')
base_p = os.path.join(R, 'console-runs', 'u46pgo-base')
cache_src = os.path.join(R, 'console-runs', 'u46', 'AVVIO-N-GLITCH')
out = os.path.join(R, 'console-runs', 'u47')
var = os.path.join(R, 'u47', 'variants-s1')
SD = os.path.join('COPY_TO_SD', 'switch', 'theft4-ultimate')
CACHE_FILES = ('deko3d_shaders.bin', 'deko3d_shaders.bin.idx', 'pipeline_list.bin', 'deko3d_variants.txt')
if os.path.exists(out):
    sys.exit(f'{out} exists: nothing is overwritten')


def sha256(p):
    h = hashlib.sha256()
    with open(p, 'rb') as f:
        for b in iter(lambda: f.read(1 << 20), b''):
            h.update(b)
    return h.hexdigest()


rt = json.load(open(os.path.join(base_t, 'package.json'), encoding='utf-8'))
rp = json.load(open(os.path.join(base_p, 'package.json'), encoding='utf-8'))
assert rt['nro']['name'] == 'Theft4-NX U47 - PGO training', rt['nro']['name']
assert rp['nro']['name'] == 'Theft4-NX U46 - PGO', rp['nro']['name']
assert rt['cmake_options'].get('BANJO_PGO', '').lower() == 'generate', rt['cmake_options'].get('BANJO_PGO')
assert rt['build_commit_stamp'].endswith('+u47trn'), rt['build_commit_stamp']
assert rp['build_commit_stamp'].endswith('+u46'), rp['build_commit_stamp']

for sub in (SD, 'PGO_TRAINING', 'AVVIO-2-LAMPEGGI', 'GIOCARE-U46', 'CACHE_SD_PRIMA', 'elf-T', 'elf-U46'):
    os.makedirs(os.path.join(out, sub))
nro_t = os.path.join(out, SD, 'theft4-ultimate-u47-pgo-training.nro')
nro_p = os.path.join(out, SD, 'theft4-ultimate-u46-pgo.nro')
shutil.copy2(os.path.join(base_t, SD, 'theft4-ultimate.nro'), nro_t)
shutil.copy2(os.path.join(base_p, SD, 'theft4-ultimate.nro'), nro_p)
for n in CACHE_FILES:
    shutil.copy2(os.path.join(cache_src, n), os.path.join(out, SD, n))
for name, sub in (('training', 'PGO_TRAINING'), ('capture', 'AVVIO-2-LAMPEGGI')):
    shutil.copy2(os.path.join(var, f'gta4-U47-{name}.toml'), os.path.join(out, sub, 'gta4.toml'))
shutil.copy2(os.path.join(R, 'u46', 'variants-s1', 'gta4-U46-play.toml'), os.path.join(out, 'GIOCARE-U46', 'gta4.toml'))
for b, sub in ((base_t, 'elf-T'), (base_p, 'elf-U46')):
    for n in ('theft4-ultimate.elf', 'renut.map'):
        shutil.copy2(os.path.join(b, n), os.path.join(out, sub, n))

readme = open(os.path.join(HERE, 'LEGGIMI-U47-sessione1.template.txt'), encoding='utf-8').read()
for k, v in {'{STAMP_T}': rt['build_commit_stamp'], '{BYTES_T}': f'{os.path.getsize(nro_t):,}', '{SHA_T}': sha256(nro_t),
             '{STAMP_P}': rp['build_commit_stamp'], '{BYTES_P}': f'{os.path.getsize(nro_p):,}',
             '{SHA_P}': sha256(nro_p)}.items():
    readme = readme.replace(k, v)
assert '{' not in readme, 'a placeholder is left in the README'
open(os.path.join(out, 'LEGGIMI-U47.txt'), 'w', encoding='utf-8', newline='\r\n').write(readme)

files = {}
for d, _, fs in os.walk(out):
    for n in fs:
        p = os.path.join(d, n)
        files[os.path.relpath(p, out).replace(os.sep, '/')] = {'bytes': os.path.getsize(p), 'sha256': sha256(p)}
with open(os.path.join(out, 'SHA256SUMS.txt'), 'w', encoding='utf-8', newline='\n') as f:
    for rel, x in sorted(files.items()):
        f.write(f'{x["sha256"]} *{rel}  ({x["bytes"]} bytes)\n')
with open(os.path.join(out, 'package.json'), 'w', encoding='utf-8', newline='\n') as f:
    json.dump({'what': 'Theft4-NX U47 session 1 (PGO training T with AN1/GJ1/DG1; the U46 PGO to play)',
               'cache': 'the SD cache at the end of U46 session 1 (u46/AVVIO-N-GLITCH)',
               'training': rt, 'u46_pgo': rp, 'files': files}, f, indent=2)
    f.write('\n')
for rel, x in sorted(files.items()):
    print(f'{x["sha256"][:16]} {x["bytes"]:>11,} {rel}')
