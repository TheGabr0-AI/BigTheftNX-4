"""U48 session (docs/switch-port/26): the gta4.toml files (out/u48/variants). Refuses to overwrite. All at STOCK clocks.
Measurement launches, U45 session 2's bench (six 45 s segments from 120 s after the entry into play, the same street
walk each time; logs/bench/seg_<scene>_NNN.txt with fps, 1 % low, p95/p99, cores, audio):
  u45f    the U45 PGO NRO at U45            - reference (U45 session 2: 20.5 fps street)
  u46pgo  the U46 PGO NRO at U45            - "U46 slower than U45?" on the same walk and clocks
  u47ab   the U47 PGO NRO, U47off / U47gjk alternated (A/B/A/B/A/B): GJ1's gain; U47off = U46's code paths. The old
          AN1 (U47's presets U47 / U47anim, characters thinned in view) is never used.
U48 training NRO (instrumented: slow; never a measurement):
  u48trn  U47trn (mixer on cores 0-2: the U47 lampeggi launch put the instrumented mixer on core 3 and the audio
          starved, 21,129 requests without data), every U48 change on (AN2 behind the camera, GJ1); no menu.
  u48chk  the same NRO, a second launch at U47trn too, log_level info: DG2 flicker captures and AN2 off / on from the
          menu. Its profile is not used."""
import os, sys

out = os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..', '..', '..', 'out', 'u48', 'variants')
if os.path.exists(out):
    sys.exit(f'{out} exists')
os.makedirs(out)

BASE = '''# Theft4-NX U48 session: stock clocks (CPU 1020, GPU 460.8, memory 1331.2 MHz), no sys-clk profile for this title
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
BENCH = {'t4_bench_auto_seconds': '45', 't4_bench_warmup_s': '10', 't4_bench_origin_draws': '500',
         't4_bench_play_after_s': '120'}
CONTROLS = '\n[input_p1]\n' + ''.join(f'{k} = ""\n' for k in
    ('a', 'b', 'x', 'y', 'lb', 'rb', 'lt', 'rt', 'start', 'back', 'ls', 'rs', 'up', 'down', 'left', 'right'))

VARIANTS = {
    'u45f': ('the U45 PGO NRO at U45, six 45 s segments', dict(BENCH, t4_preset_u35='"U45"',
             t4_bench_plan_u35='"U45,U45,U45,U45,U45,U45"', t4_bench_scene_u35='"U45F48"')),
    'u46pgo': ('the U46 PGO NRO at U45, six 45 s segments', dict(BENCH, t4_preset_u35='"U45"',
               t4_bench_plan_u35='"U45,U45,U45,U45,U45,U45"', t4_bench_scene_u35='"U46P"')),
    'u47ab': ('the U47 PGO NRO, U47off and U47gjk alternated', dict(BENCH, t4_preset_u35='"U47off"',
              t4_bench_plan_u35='"U47off,U47gjk,U47off,U47gjk,U47off,U47gjk"', t4_bench_scene_u35='"U47AB"')),
    'u48trn': ('the U48 training NRO at U47trn (mixer on cores 0-2), no benchmark, no menu',
               {'t4_preset_u35': '"U47trn"', 'log_level': '"warn"'}),
    'u48chk': ('the same NRO at U47trn, log_level info: flicker captures and distant animation from the menu',
               {'t4_preset_u35': '"U47trn"'}),
}

for name, (why, extra) in VARIANTS.items():
    keys = ''.join(f'{k} = {v}\n' for k, v in extra.items())
    with open(os.path.join(out, f'gta4-U48-{name}.toml'), 'w', encoding='utf-8', newline='\n') as f:
        f.write(BASE + f'# {name}: {why}\n' + keys + CONTROLS)
print(sorted(os.listdir(out)))
