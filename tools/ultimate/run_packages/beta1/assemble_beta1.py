"""Beta 1 (docs/switch-port/27-beta1.md): the package out/beta/BigTheftNX-4-beta1 from the U47 PGO NRO (c52e243d209c+u47,
the build measured on the console at stock clocks in the U48 session, launch 3) with our own icon and the beta's name
put into its ASET section (tools/ultimate/nro_set_icon.py: the code is the same bytes, so the PGO profile still holds).
Settings: launch 3's gta4.toml without the benchmark keys, preset U47off (GJ1 and the distant animation off), log level
warn. The shader cache of the SD as it was after the U46 launch (before U45 rewrote pipeline_list.bin) goes in a folder
of its own, for private testers only: it holds shaders translated from the game. Refuses to overwrite."""
import hashlib, json, os, shutil, struct, subprocess, sys

R = r'C:\dev\Theft4-NX-clean'
OUT = os.path.join(R, 'out', 'beta', 'BigTheftNX-4-beta1')
SRC_NRO = os.path.join(R, 'out', 'console-runs', 'u47pgo-base', 'COPY_TO_SD', 'switch', 'theft4-ultimate', 'theft4-ultimate.nro')
SRC_NRO_SHA = '89cb969ddc65a9e282df1b70e72cb52881229bac9387b2fe346354adf889129a'
SRC_PKG = os.path.join(R, 'out', 'console-runs', 'u47pgo-base', 'package.json')
TOML = os.path.join(R, 'out', 'console-runs', 'u48', 'AVVIO-3-U47AB', 'gta4.toml')
CACHE = os.path.join(R, 'out', 'console-runs', 'u48', 'AVVIO-2-U46PGO')
CACHE_FILES = ('deko3d_shaders.bin', 'deko3d_shaders.bin.idx', 'pipeline_list.bin', 'deko3d_variants.txt')
ICON = os.path.join(R, 'ultimate', 'app', 'icon', 'switch_icon.jpg')
XEX_SHA = '74d480d29b513793938b602e0db0b0885a19b102194da71a70db443648b18c9a'  # the EU default.xex the code is made from
NAME, VERSION = 'BigTheftNX-4 Beta 1', '0.8.0-beta1'
SD = os.path.join('COPY_TO_SD', 'switch', 'theft4-ultimate')
BENCH_KEYS = ('t4_bench_', '# u47ab')


def sha256(p):
    h = hashlib.sha256()
    with open(p, 'rb') as f:
        for b in iter(lambda: f.read(1 << 20), b''):
            h.update(b)
    return h.hexdigest()


if os.path.exists(OUT):
    sys.exit(f'{OUT} exists: nothing is overwritten')
assert sha256(SRC_NRO) == SRC_NRO_SHA, 'the U47 PGO NRO is not the one measured on the console'
pkg = json.load(open(SRC_PKG, encoding='utf-8'))
assert pkg['build_commit_stamp'] == 'c52e243d209c+u47' and not pkg['uncommitted_changes'], pkg['build_commit_stamp']
cache_pl = os.path.getsize(os.path.join(CACHE, 'pipeline_list.bin'))
assert cache_pl > 2_000_000, f'pipeline_list.bin {cache_pl} bytes: not the U46/U47 one'

os.makedirs(os.path.join(OUT, SD))
os.makedirs(os.path.join(OUT, 'CACHE_SHADER_SOLO_TEST_PRIVATI'))
nro = os.path.join(OUT, SD, 'theft4-ultimate.nro')
subprocess.run([sys.executable, '-I', os.path.join(R, 'tools', 'ultimate', 'nro_set_icon.py'), SRC_NRO, ICON, nro,
                NAME, VERSION], check=True)
shutil.copy2(ICON, os.path.join(OUT, 'icon-256.jpg'))  # for forwarder makers that ask for the picture apart
lines = [l for l in open(TOML, encoding='utf-8').read().splitlines() if not l.startswith(BENCH_KEYS)]
lines[0] = f'# {NAME} ({VERSION}): stock clocks (CPU 1020, GPU 460.8, memory 1331.2 MHz), no sys-clk profile needed'
at = lines.index('[input_p1]')
lines[at:at] = ['log_level = "warn"', '']
toml = '\n'.join(lines) + '\n'
assert 't4_preset_u35 = "U47off"' in toml and 'bench' not in toml
open(os.path.join(OUT, SD, 'gta4.toml'), 'w', encoding='utf-8', newline='\n').write(toml)
for n in CACHE_FILES:
    shutil.copy2(os.path.join(CACHE, n), os.path.join(OUT, 'CACHE_SHADER_SOLO_TEST_PRIVATI', n))

size = struct.unpack_from('<I', open(nro, 'rb').read(0x20), 0x18)[0]
build = {'name': NAME, 'version': VERSION, 'nro_sha256': sha256(nro), 'code_from': SRC_NRO_SHA,
         'build_commit_stamp': pkg['build_commit_stamp'], 'repository_commit': pkg['repository_commit'],
         'flavour': pkg['flavour'], 'compiler': pkg['compiler'], 'default_xex_sha256': XEX_SHA,
         'measured': 'U48 session 2026-12-05, launch 3 (stock clocks): 24.2 / 22.4 fps in the street benchmark, '
                     '27.6 fps mean over 10 s blocks of play'}
open(os.path.join(OUT, 'BUILD-ID.txt'), 'w', encoding='utf-8').write(
    ''.join(f'{k}: {v}\n' for k, v in build.items()))
readme = f'''{NAME} ({VERSION}) - port Nintendo Switch di GTA IV (ricompilazione), BETA DI TEST
=====================================================================================================================
NESSUN FILE DEL GIOCO E' INCLUSO. Serve la TUA copia europea Xbox 360 di GTA IV, estratta da te (default.xex di
11.841.536 byte, SHA-256 {XEX_SHA}). Senza quella esatta il gioco non parte.

Build: {pkg['build_commit_stamp']} (commit {pkg['repository_commit']}), PGO, {pkg['compiler']}
NRO: SHA-256 {build['nro_sha256']}
     (stesso codice dell'NRO "Theft4-NX U47 - PGO" provato sulla console: cambiano solo icona, nome e versione)

INSTALLAZIONE
 1. Copia COPY_TO_SD\\switch\\theft4-ultimate\\ in sdmc:/switch/theft4-ultimate/ (theft4-ultimate.nro e gta4.toml).
 2. I file del gioco estratti (default.xex, common.rpf, xbox360.rpf, audio.rpf e le cartelle common\\, xbox360\\) in
    sdmc:/switch/theft4-ultimate/game_root/ . Se li hai gia' in sdmc:/switch/theft4/game/ vengono letti da li'.
 3. Avvia da hbmenu (in modalita' titolo, tenendo R su un gioco: serve tutta la memoria) o crea un forwarder: l'NRO ha
    la sua icona 256x256 e il nome "{NAME}" (icon-256.jpg e' la stessa immagine, per i programmi che la chiedono a parte).
 4. Clock STANDARD (CPU 1020, GPU 460.8, RAM 1331.2 MHz), nessun overclock richiesto.
 Il primo avvio prepara gli shader e scatta per qualche minuto: dal secondo avvio e' fluido.
 CACHE_SHADER_SOLO_TEST_PRIVATI: la cache gia' pronta (contiene shader tradotti dal gioco: NON pubblicarla).
 Copiata in sdmc:/switch/theft4-ultimate/ evita gli scatti del primo avvio.

PRESTAZIONI MISURATE (clock standard, portatile, strada affollata, popolazione originale al 100 %)
 circa 22-24 fps nel benchmark in strada, 27,6 fps di media nei blocchi da 10 s di gioco. Obiettivo: 23-27 stabili.

PROBLEMI NOTI
 - Lampeggi su vetri, lampioni, ombre, insegne e, a volte, cielo/scena che diventano bianchi per un attimo: in analisi.
 - Texture che compaiono in ritardo (pop-in) nelle zone nuove.
 - Audio che a tratti gracchia sotto carico.
 - Il primo caricamento dopo una cache nuova si ferma qualche secondo.
 - Non usare la NRO con una cache di un'altra versione (U45 o precedenti): ricompila tutto e scatta.

SEGNALAZIONI: sdmc:/switch/theft4-ultimate/logs/ (rex_crash.log, renut_*.log) e cosa stavi facendo.
Supporta lo sviluppo: https://buymeacoffee.com/gabryboy12h
Licenza: GPL-3.0 (sorgente: il commit indicato sopra). Progetto amatoriale, non affiliato a Rockstar Games o Take-Two.
'''
open(os.path.join(OUT, 'LEGGIMI-BETA1.txt'), 'w', encoding='utf-8', newline='\r\n').write(readme)
files = []
for root, _, names in os.walk(OUT):
    for n in sorted(names):
        p = os.path.join(root, n)
        files.append((os.path.relpath(p, OUT).replace(os.sep, '/'), sha256(p)))
open(os.path.join(OUT, 'SHA256SUMS.txt'), 'w', encoding='utf-8', newline='\n').write(
    ''.join(f'{h} *{r}\n' for r, h in files))
print(OUT)
print(open(os.path.join(OUT, 'BUILD-ID.txt'), encoding='utf-8').read())
