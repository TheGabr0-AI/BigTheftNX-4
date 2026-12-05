"""U48 session (docs/switch-port/26 section 26.7): the console run folder out/console-runs/u48 from package_switch.py's
outputs out/console-runs/u47pgo-base (the U47 PGO) and out/console-runs/u48pgogen-base (T48: the U48 training NRO), the
tomls of make_tomls_u48.py (out/u48/variants) and the SD's shader cache as it was at the end of the U47 session
(out/console-runs/u47/AVVIO-2-LAMPEGGI; U47 and U48 have U46's shaders). The U45 and U46 PGO NROs are on the SD
already (U45 / U47 packages): only their SHA-256 is checked in the README. Writes LEGGIMI-U48.txt, SHA256SUMS.txt,
package.json. Refuses to overwrite."""
import hashlib, json, os, shutil, sys

R = r'C:\dev\Theft4-NX-clean\out'
base_p = os.path.join(R, 'console-runs', 'u47pgo-base')
base_t = os.path.join(R, 'console-runs', 'u48pgogen-base')
cache_src = os.path.join(R, 'console-runs', 'u47', 'AVVIO-2-LAMPEGGI')
var = os.path.join(R, 'u48', 'variants')
out = os.path.join(R, 'console-runs', 'u48')
SD = os.path.join('COPY_TO_SD', 'switch', 'theft4-ultimate')
CACHE_FILES = ('deko3d_shaders.bin', 'deko3d_shaders.bin.idx', 'pipeline_list.bin', 'deko3d_variants.txt')
LAUNCHES = (('AVVIO-1-U45F', 'u45f'), ('AVVIO-2-U46PGO', 'u46pgo'), ('AVVIO-3-U47AB', 'u47ab'),
            ('AVVIO-4-U48-ADDESTRAMENTO', 'u48trn'), ('AVVIO-5-U48-CONTROLLO', 'u48chk'))
OLD_NROS = {'theft4-ultimate-u45-pgo.nro': '18d527807a9f4abc06254c5f34cd24fc562ec027d5998d15d478b67600034f82',
            'theft4-ultimate-u46-pgo.nro': 'fc05958be3ecf5d3214eec032a319ed0e04bb22713c7cab61c156f4906b67493'}
if os.path.exists(out):
    sys.exit(f'{out} exists: nothing is overwritten')


def sha256(p):
    h = hashlib.sha256()
    with open(p, 'rb') as f:
        for b in iter(lambda: f.read(1 << 20), b''):
            h.update(b)
    return h.hexdigest()


rp = json.load(open(os.path.join(base_p, 'package.json'), encoding='utf-8'))
rt = json.load(open(os.path.join(base_t, 'package.json'), encoding='utf-8'))
assert rp['nro']['name'] == 'Theft4-NX U47 - PGO', rp['nro']['name']
assert rt['nro']['name'] == 'Theft4-NX U48 - PGO training', rt['nro']['name']
assert rp['build_commit_stamp'].endswith('+u47'), rp['build_commit_stamp']
assert rt['build_commit_stamp'].endswith('+u48trn') and '-dirty' not in rt['build_commit_stamp'], rt['build_commit_stamp']
assert rt['cmake_options'].get('BANJO_PGO', '').lower() == 'generate', rt['cmake_options'].get('BANJO_PGO')

for sub in (SD, 'CACHE_SD_PRIMA', 'elf-U47', 'elf-T48') + tuple(d for d, _ in LAUNCHES):
    os.makedirs(os.path.join(out, sub))
nro_p = os.path.join(out, SD, 'theft4-ultimate-u47-pgo.nro')
nro_t = os.path.join(out, SD, 'theft4-ultimate-u48-pgo-training.nro')
shutil.copy2(os.path.join(base_p, SD, 'theft4-ultimate.nro'), nro_p)  # package_switch.py puts the NRO there
shutil.copy2(os.path.join(base_t, SD, 'theft4-ultimate.nro'), nro_t)
for n in CACHE_FILES:
    shutil.copy2(os.path.join(cache_src, n), os.path.join(out, SD, n))
for base, elf in ((base_p, 'elf-U47'), (base_t, 'elf-T48')):
    for n in ('theft4-ultimate.elf', 'renut.map'):
        shutil.copy2(os.path.join(base, n), os.path.join(out, elf, n))
for d, v in LAUNCHES:
    shutil.copy2(os.path.join(var, f'gta4-U48-{v}.toml'), os.path.join(out, d, 'gta4.toml'))

sp, st = sha256(nro_p), sha256(nro_t)
readme = f'''Theft4-NX U48 - SESSIONE (circa 60 minuti), tutta a clock STANDARD: CPU 1020, GPU 460.8, memoria 1331.2 MHz,
PORTATILE, nessun profilo sys-clk per questo titolo. Documentazione: docs/switch-port/26-u48.md.

COSA SI MISURA
 - U45 PGO, U46 PGO e U47 PGO sullo STESSO GIRO, stock: la U46 e' davvero piu' lenta della U45? quanto da' la U47?
 - GJ1 (collisioni NEON): U47off e U47gjk alternati nello stesso avvio della U47 PGO.
 - U48: addestramento PGO, poi un avvio di controllo (pedoni lontani corretti AN2, catture lampeggi DG2, log per avvio).
 Popolazione ORIGINALE (100 %), nessuna luce/ombra/effetto spento.

Cartella sul PC:  C:\\dev\\Theft4-NX-clean\\out\\console-runs\\u48
NRO nuove (in COPY_TO_SD\\switch\\theft4-ultimate\\):
  theft4-ultimate-u47-pgo.nro            "Theft4-NX U47 - PGO"           {os.path.getsize(nro_p):,} byte  SHA-256 {sp}  build {rp['build_commit_stamp']}
  theft4-ultimate-u48-pgo-training.nro   "Theft4-NX U48 - PGO training"  {os.path.getsize(nro_t):,} byte  SHA-256 {st}  build {rt['build_commit_stamp']}
  (la U48 training e' STRUMENTATA: va piu' lenta, non e' una misura)
NRO gia' sulla SD (controlla che ci siano, non sovrascriverle):
  theft4-ultimate-u45-pgo.nro  "Theft4-NX U45 - PGO"   SHA-256 {OLD_NROS['theft4-ultimate-u45-pgo.nro']}
  theft4-ultimate-u46-pgo.nro  "Theft4-NX U46 - PGO"   SHA-256 {OLD_NROS['theft4-ultimate-u46-pgo.nro']}
Cache shader: quella della TUA SD a fine sessione U47 (vale per U45-U48, stessi shader).

=====================================================================================================================
PRIMA (microSD nel PC)
=====================================================================================================================
 1. Raccogli quello che c'e' ora (copia, la SD non viene toccata):
      powershell -ExecutionPolicy Bypass -File C:\\dev\\Theft4-NX-clean\\tools\\ultimate\\raccogli_sessioni.ps1 -Sd E:\\ -WithCache
    (E:\\ = la lettera della microSD). Il risultato e' in C:\\dev\\Theft4-NX-clean\\out\\raccolte\\<data-ora>\\.
 2. In sdmc:/switch/theft4-ultimate/ rinomina  logs  in  logs-prima-U48  e  pgo  in  pgo-prima-U48  (se ci sono).
 3. Copia (non spostare) i quattro file della cache da sdmc:/switch/theft4-ultimate/ in ...\\u48\\CACHE_SD_PRIMA\\ .
 4. Copia tutto ...\\u48\\COPY_TO_SD\\switch\\theft4-ultimate\\ in sdmc:/switch/theft4-ultimate/ . NON cancellare le
    NRO vecchie. Crea i forwarder "Theft4-NX U47 - PGO" e "Theft4-NX U48 - PGO training".

=====================================================================================================================
AVVII 1-3: LO STESSO GIRO TRE VOLTE (circa 9 minuti ciascuno)
=====================================================================================================================
 Prima di ogni avvio: copia  ...\\u48\\AVVIO-N-...\\gta4.toml  sopra  sdmc:/switch/theft4-ultimate/gta4.toml .
 Il giro: dal salvataggio, a piedi la solita strada delle prove tra la gente, sempre lo stesso percorso, a passo
 normale, avanti e indietro. Il bench parte da solo 2 minuti dopo l'ingresso in gioco e fa 6 segmenti da 45 s (circa
 6 minuti): continua il giro finche' non sono passati 9 minuti da quando controlli il personaggio. NON aprire il menu.
   AVVIO 1: NRO "Theft4-NX U45 - PGO",  toml AVVIO-1-U45F
   AVVIO 2: NRO "Theft4-NX U46 - PGO",  toml AVVIO-2-U46PGO
   AVVIO 3: NRO "Theft4-NX U47 - PGO",  toml AVVIO-3-U47AB (alterna da sola U47off e U47gjk)
 Dopo ogni avvio (HOME, X, aspetta il menu): SD nel PC, rinomina  logs  in  logs-U48-avvio1 / -avvio2 / -avvio3
 (queste NRO non lo fanno da sole). In alternativa lancia la raccolta del punto 1 dopo ogni avvio.

=====================================================================================================================
AVVIO 4: ADDESTRAMENTO U48 (NRO "Theft4-NX U48 - PGO training", toml AVVIO-4-U48-ADDESTRAMENTO), circa 25 minuti
=====================================================================================================================
 Come l'addestramento U47: 5 min a piedi, 6 in auto, 3 di combattimento, 2 di interni, 4 in strada affollata e 2
 fermo. NON aprire il menu. Chiudi (HOME, X) e ASPETTA il menu della console: il profilo si scrive alla chiusura.
 Da questa NRO in poi la cartella logs di ogni avvio viene messa da sola in  sessioni/NNNN  all'avvio successivo:
 non serve rinominare. Non toccare la cartella  pgo .

=====================================================================================================================
AVVIO 5: CONTROLLO U48 (la stessa NRO, toml AVVIO-5-U48-CONTROLLO), circa 10 minuti
=====================================================================================================================
 a) Pedoni lontani: strada affollata. Menu (L+R+Su), scheda Debug, sezione U47, "Distant animation": "Off (game)"
    poi "behind the camera" (quella di questo avvio). Gira la telecamera: i pedoni in vista devono essere identici
    nei due casi (cambiano solo quelli dietro, che non vedi). Annota se vedi qualunque scatto.
 b) Lampeggi: fermo davanti a un punto che lampeggia; "Flicker capture": cambia la voce, chiudi il menu, fermo 5 s.
    Ripeti su 2-3 punti. Se succede lo SBIANCAMENTO di tutta la scena, cambia subito la voce e annota l'ora.
 c) Chiudi (HOME, X).

=====================================================================================================================
ALLA FINE
=====================================================================================================================
 Lancia la raccolta (punto 1, senza -WithCache basta) e scrivimi il percorso della cartella che stampa, piu':
 scatti, audio (gracchia?), pedoni (uguali?), cosa lampeggiava a ogni cattura, l'ora di uno sbiancamento.
 Con l'addestramento U48 (se pgo_training_check.py dice OK) preparo la U48 PGO.
'''
with open(os.path.join(out, 'LEGGIMI-U48.txt'), 'w', encoding='utf-8', newline='\r\n') as f:
    f.write(readme)
files = []
for root, _, names in os.walk(out):
    for n in sorted(names):
        p = os.path.join(root, n)
        files.append((os.path.relpath(p, out).replace(os.sep, '/'), os.path.getsize(p), sha256(p)))
with open(os.path.join(out, 'SHA256SUMS.txt'), 'w', encoding='utf-8', newline='\n') as f:
    for rel, size, h in files:
        f.write(f'{h} *{rel}  ({size} bytes)\n')
json.dump({'session': 'u48', 'u47pgo': rp['build_commit_stamp'], 't48': rt['build_commit_stamp'],
           'files': [{'path': r, 'bytes': s, 'sha256': h} for r, s, h in files]},
          open(os.path.join(out, 'package.json'), 'w', encoding='utf-8'), indent=1)
print(out)
