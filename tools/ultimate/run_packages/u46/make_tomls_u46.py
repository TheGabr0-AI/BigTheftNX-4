"""U46 session 1: the gta4.toml files (out/u46/variants-s1). Refuses to overwrite.
training (PGO_TRAINING): the U46 training NRO (instrumented, no LTO) at U45trn (U45's layout, the mixer on cores 0-2:
an instrumented mixer on core 3 starved the path thread in U45's session 1). No benchmark; the shader variants logged.
Its pgo/ folder next to the NRO is the profile, usable only if tools/ultimate/run_analysis/pgo_training_check.py says OK.
glitch (AVVIO-N-GLITCH): the U46 NRO without PGO (LTO only) at U45, for the flicker checklist with the in-game menu
(depth bias, dynamic resolution held at 720, resolve skip, the vertex-texture barrier after depth draws) and the LZX
native's check (gta4_hand_lzx: it decodes beside the game's own decoder and compares the first 4,096 frames). Not a
benchmark: without PGO the build runs ~25 % slower (U44: ~15 fps against ~20).
play (GIOCARE): the U46 NRO without PGO at U45, log_level "warn" (until the PGO build exists)."""
import os, sys

out = os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..', '..', '..', 'out', 'u46', 'variants-s1')
if os.path.exists(out):
    sys.exit(f'{out} exists')
os.makedirs(out)

BASE = '''# Theft4-NX U46 session 1
msaa_level = 1
frame_cap = "Off"
input_xbox_layout = true
banjo_deko3d_compile_wait_boost = false
banjo_deko3d_variant_log = true
gta4_xaudio_thread_priority = 45  # 0x2D
nfsmw_captura_cada_s = 0
renut_resolution = "720p"
switch_profile_stacks = false
masseffect_io_ranges_mb = 192
banjo_renut_dynamic_resolution = true
banjo_renut_dynamic_handheld_low = 540
banjo_renut_dynamic_handheld_high = 720
t4_preset = "U25audio"
'''
CONTROLS = '\n[input_p1]\n' + ''.join(f'{k} = ""\n' for k in
    ('a', 'b', 'x', 'y', 'lb', 'rb', 'lt', 'rt', 'start', 'back', 'ls', 'rs', 'up', 'down', 'left', 'right'))

VARIANTS = {
    'training': ('PGO_TRAINING: the U46 training NRO at U45trn, no benchmark',
                 {'t4_preset_u35': '"U45trn"', 'log_level': '"warn"'}),
    'glitch': ('AVVIO-N-GLITCH: the U46 NRO without PGO at U45, the flicker checklist from the menu; not a benchmark',
               {'t4_preset_u35': '"U45"'}),
    'play': ('GIOCARE: the U46 NRO without PGO at U45, log_level "warn"',
             {'t4_preset_u35': '"U45"', 'log_level': '"warn"'}),
}

for name, (why, extra) in VARIANTS.items():
    keys = ''.join(f'{k} = {v}\n' for k, v in extra.items())
    with open(os.path.join(out, f'gta4-U46-{name}.toml'), 'w', encoding='utf-8', newline='\n') as f:
        f.write(BASE + f'# {name}: {why}\n' + keys + CONTROLS)
print(sorted(os.listdir(out)))
