"""U46 session 1: the console run folder out/console-runs/u46 from package_switch.py's outputs
out/console-runs/u46nopgo-base (N: LTO, no PGO) and out/console-runs/u46pgogen-base (T: the PGO training NRO), both
packaged with the U46 DKSH cache (out/u46/dksh: the SD lists' variants + the predicted ones, port 509).
  COPY_TO_SD/switch/theft4-ultimate/  the two NROs and deko3d_shaders.bin (the U46 cache)
  PGO_TRAINING/gta4.toml, AVVIO-N-GLITCH/gta4.toml, GIOCARE/gta4.toml (out/u46/variants-s1, make_tomls_u46.py)
  CACHE_SD_PRIMA/ (empty: the SD's cache copied there before the session), elf-N/, elf-T/ (profiles, crash addresses)
Refuses to overwrite."""
import hashlib, json, os, shutil, sys

R = r'C:\dev\Theft4-NX-clean\out'
HERE = os.path.dirname(os.path.abspath(__file__))
base_n = os.path.join(R, 'console-runs', 'u46nopgo-base')
base_t = os.path.join(R, 'console-runs', 'u46pgogen-base')
out = os.path.join(R, 'console-runs', 'u46')
var = os.path.join(R, 'u46', 'variants-s1')
SD = os.path.join('COPY_TO_SD', 'switch', 'theft4-ultimate')
if os.path.exists(out):
    sys.exit(f'{out} exists: nothing is overwritten')


def sha256(p):
    h = hashlib.sha256()
    with open(p, 'rb') as f:
        for b in iter(lambda: f.read(1 << 20), b''):
            h.update(b)
    return h.hexdigest()


rn = json.load(open(os.path.join(base_n, 'package.json'), encoding='utf-8'))
rt = json.load(open(os.path.join(base_t, 'package.json'), encoding='utf-8'))
assert rn['nro']['name'] == 'Theft4-NX U46 - senza PGO', rn['nro']['name']
assert rt['nro']['name'] == 'Theft4-NX U46 - PGO training', rt['nro']['name']
assert rt['cmake_options'].get('BANJO_PGO', '').lower() == 'generate', rt['cmake_options'].get('BANJO_PGO')
assert rn['build_commit_stamp'].endswith('+u46nopgo'), rn['build_commit_stamp']
assert rt['build_commit_stamp'].endswith('+u46trn'), rt['build_commit_stamp']
# N was built from the working tree before the U46 commit (stamp "<b4542bc>-dirty"), T from that commit: the same code
# (the commit holds the tree N was built from; recorded in package.json's note).
NOTE = ('N was built from the uncommitted U46 tree on b4542bc (stamp -dirty); that tree was then committed and T built '
        'from the commit: the same sources (the one later edit, uam nv50_ir_peephole.cpp near -> near_insns, is a '
        'rename for the PC compiler).')
cn = os.path.join(base_n, SD, 'deko3d_shaders.bin')
ct = os.path.join(base_t, SD, 'deko3d_shaders.bin')
assert sha256(cn) == sha256(ct), 'the two packages carry different DKSH caches'

for sub in (SD, 'PGO_TRAINING', 'AVVIO-N-GLITCH', 'GIOCARE', 'CACHE_SD_PRIMA', 'elf-N', 'elf-T'):
    os.makedirs(os.path.join(out, sub))
nro_n = os.path.join(out, SD, 'theft4-ultimate-u46-nopgo.nro')
nro_t = os.path.join(out, SD, 'theft4-ultimate-u46-pgo-training.nro')
shutil.copy2(os.path.join(base_n, SD, 'theft4-ultimate.nro'), nro_n)
shutil.copy2(os.path.join(base_t, SD, 'theft4-ultimate.nro'), nro_t)
cache = os.path.join(out, SD, 'deko3d_shaders.bin')
shutil.copy2(cn, cache)
for name, sub in (('training', 'PGO_TRAINING'), ('glitch', 'AVVIO-N-GLITCH'), ('play', 'GIOCARE')):
    shutil.copy2(os.path.join(var, f'gta4-U46-{name}.toml'), os.path.join(out, sub, 'gta4.toml'))
for b, sub in ((base_n, 'elf-N'), (base_t, 'elf-T')):
    for n in ('theft4-ultimate.elf', 'renut.map'):
        shutil.copy2(os.path.join(b, n), os.path.join(out, sub, n))

cache_note = (' Cache shader U46 (deko3d_shaders.bin, {:,} byte, SHA-256 {}): 8.640 varianti compilate sul PC = quelle\n'
              ' viste dalla tua SD (sessioni 1b e 2) con gli shader U46 + 6.226 pipeline previste dal predittore.\n'
              ' Sostituisce quella della SD: 1.200 dei 1.370 shader U46 hanno testo nuovo, la cache vecchia servirebbe\n'
              ' poco (per questo al punto 2 ne fai una copia).\n').format(os.path.getsize(cache), sha256(cache))
readme = open(os.path.join(HERE, 'LEGGIMI-U46-sessione1.template.txt'), encoding='utf-8').read()
for k, v in {'{STAMP_T}': rt['build_commit_stamp'], '{BYTES_T}': f'{os.path.getsize(nro_t):,}', '{SHA_T}': sha256(nro_t),
             '{STAMP_N}': rn['build_commit_stamp'], '{BYTES_N}': f'{os.path.getsize(nro_n):,}', '{SHA_N}': sha256(nro_n),
             '{CACHE_NOTE}': cache_note,
             '{CACHE_COPY}': ' e deko3d_shaders.bin, la cache U46: sostituisce quella della SD'}.items():
    readme = readme.replace(k, v)
assert '{' not in readme, 'a placeholder is left in the README'
open(os.path.join(out, 'LEGGIMI-U46.txt'), 'w', encoding='utf-8', newline='\r\n').write(readme)

files = {}
for d, _, fs in os.walk(out):
    for n in fs:
        p = os.path.join(d, n)
        files[os.path.relpath(p, out).replace(os.sep, '/')] = {'bytes': os.path.getsize(p), 'sha256': sha256(p)}
with open(os.path.join(out, 'SHA256SUMS.txt'), 'w', encoding='utf-8', newline='\n') as f:
    for rel, x in sorted(files.items()):
        f.write(f'{x["sha256"]} *{rel}  ({x["bytes"]} bytes)\n')
with open(os.path.join(out, 'package.json'), 'w', encoding='utf-8', newline='\n') as f:
    json.dump({'what': 'Theft4-NX U46 session 1 (PGO training T, glitch checklist on N without PGO)',
               'note': NOTE, 'nopgo': rn, 'training': rt, 'files': files}, f, indent=2)
    f.write('\n')
for rel, x in sorted(files.items()):
    print(f'{x["sha256"][:16]} {x["bytes"]:>11,} {rel}')
