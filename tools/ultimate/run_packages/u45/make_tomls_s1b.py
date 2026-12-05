"""U45 session 1b: the gta4.toml files (out/u45/variants-s1b). Refuses to overwrite.
training (PGO_TRAINING): the second U45 training NRO (1730dc0, instrumented, no LTO) at U45trn: U45's layout (the path
server, streamer, disk cache and shader compiler free to leave core 3) with the mixer on cores 0-2 (session 1's toml key
t4_core_mixer = 0 was overwritten by the preset: its instrumented mixer filled core 3 and starved the path thread).
No benchmark; the shader variants logged. Its pgo/ folder next to the NRO is the profile, usable only if
tools/ultimate/run_analysis/pgo_training_check.py says OK on its logs."""
import os, sys

out = os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..', '..', '..', 'out', 'u45', 'variants-s1b')
if os.path.exists(out):
    sys.exit(f'{out} exists')
os.makedirs(out)

BASE = '''# Theft4-NX U45 session 1b: no menu needed.
msaa_level = 1
frame_cap = "Off"
input_xbox_layout = true
banjo_deko3d_compile_wait_boost = false
banjo_deko3d_variant_log = true
gta4_xaudio_thread_priority = 45  # 0x2D
nfsmw_captura_cada_s = 0
renut_resolution = "720p"
masseffect_io_ranges_mb = 192
banjo_renut_dynamic_resolution = true
banjo_renut_dynamic_handheld_low = 540
banjo_renut_dynamic_handheld_high = 720
t4_preset = "U25audio"
'''
CONTROLS = '\n[input_p1]\n' + ''.join(f'{k} = ""\n' for k in
    ('a', 'b', 'x', 'y', 'lb', 'rb', 'lt', 'rt', 'start', 'back', 'ls', 'rs', 'up', 'down', 'left', 'right'))
EXTRA = {'t4_preset_u35': '"U45trn"', 'switch_profile_stacks': 'false', 'log_level': '"warn"'}

with open(os.path.join(out, 'gta4-U45-training2.toml'), 'w', encoding='utf-8', newline='\n') as f:
    f.write(BASE + '# training2: PGO_TRAINING: the second U45 training NRO at U45trn, no benchmark\n' +
            ''.join(f'{k} = {v}\n' for k, v in EXTRA.items()) + CONTROLS)
print(sorted(os.listdir(out)))
