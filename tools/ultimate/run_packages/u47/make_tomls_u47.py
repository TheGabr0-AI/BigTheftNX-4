"""U47 session 1 (docs/switch-port/25 section 25.5): the gta4.toml files (out/u47/variants-s1). Refuses to overwrite.
training (PGO_TRAINING): the U47 training NRO (instrumented) at U47trn = U45trn's layout (the mixer on cores 0-2) with
every U47 change on: the distant animation at 30 m (t4_anim_lod_m, AN1) and the GJK support loop native (GJ1). No
benchmark, no menu. Its pgo/ folder is the profile, usable only if pgo_training_check.py says OK.
capture (AVVIO-2-LAMPEGGI): the same NRO, a second launch (its profile is not used), at U47: the flicker capture from the
menu (t4_glitch_capture, DG1: four frames of draws in the log each time the item changes) and a look at the distant
pedestrians with the distant animation on and off. log_level info (the [drawlog] lines are info).
Session 2's toml (the bands U47off / U47gjk / U47anim / U47 / U47prof with the U47 PGO NRO) is written with that build."""
import os, sys

out = os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..', '..', '..', 'out', 'u47', 'variants-s1')
if os.path.exists(out):
    sys.exit(f'{out} exists')
os.makedirs(out)

BASE = '''# Theft4-NX U47 session 1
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
    'training': ('PGO_TRAINING: the U47 training NRO at U47trn (every U47 change on), no benchmark, no menu',
                 {'t4_preset_u35': '"U47trn"', 'log_level': '"warn"'}),
    'capture': ('AVVIO-2-LAMPEGGI: the same NRO at U47, the flicker capture and the distant animation from the menu',
                {'t4_preset_u35': '"U47"'}),
}

for name, (why, extra) in VARIANTS.items():
    keys = ''.join(f'{k} = {v}\n' for k, v in extra.items())
    with open(os.path.join(out, f'gta4-U47-{name}.toml'), 'w', encoding='utf-8', newline='\n') as f:
        f.write(BASE + f'# {name}: {why}\n' + keys + CONTROLS)
print(sorted(os.listdir(out)))
