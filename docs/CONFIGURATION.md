# Configuration

## Where the settings are

1. **Built into the NRO:** the code's defaults, then `ultimate/app/gta4_switch_defaults.toml` (compiled in).
2. **The presets** named in `gta4.toml` (`t4_preset`, `t4_preset_u35`): groups of audio and thread settings.
3. **`gta4.toml` next to the NRO.** It is read at start and wins over the presets. The release's file is the test
   profile 0-REF; keep it as shipped unless you are testing one change.

The in-game options menu opens with **L+R+Up** (`input_menu_combo`). Some rows take effect at once, others after a
restart.

## Main options (C8T release values)

| Key | Release value | What it does |
|---|---|---|
| `renut_resolution` | `"720p"` | output resolution |
| `banjo_renut_dynamic_resolution` | `true` | dynamic resolution, between `banjo_renut_dynamic_handheld_low` (540) and `_high` (720) in handheld |
| `banjo_renut_smaa_handheld`, `banjo_renut_smaa_docked` | `false` | SMAA anti-aliasing (about 2 ms of GPU time when on) |
| `frame_cap` | `"Off"` | frame cap; the menu offers Game, 30, 60, Off |
| `banjo_renut_all_surface_headers` | `true` | the flicker fix (below) |
| `blur_renut_target_bias_rgb` | `true` | E0, the light buffer's bias (below) |
| `t4_audio_output_gain_db` | `5.0` | output volume in dB, from -12 to +12 |
| `banjo_xma_frame_cache_mb` | `24` | decoded-sound cache, MB |
| `masseffect_io_ranges_mb` | `192` | SD read cache, MB |
| `t4_preset`, `t4_preset_u35` | `"U25audio"`, `"U52b"` | audio and thread placement presets |
| `input_xbox_layout` | `true` | face buttons by position, as on an Xbox 360 pad: the Switch's bottom button (B) acts as A. `false` = by letter |
| `banjo_show_fps` | not set (off) | the FPS counter (below) |
| `t4_gyro_mode` | not set (0, off) | gyro aiming (below) |
| `t4_switch_icons` | not set (on) | the Switch button icons (below) |

Experimental keys, off in the release and in this repository's defaults. Change them only for a test
([TESTING.md](TESTING.md)):
- `renut_prefetch_rules` (memory predictor);
- `lzx_fast_match_copy` (8-byte LZX copy);
- `t4_stream_heap_extra_mb` (extra streaming memory);
- the 22 `t4_gfx_*` render-thread natives and `t4_gfx_verify` ([BUILD-STATUS.md](BUILD-STATUS.md)).

## Features and their status on the console

| Feature | How it works | Status |
|---|---|---|
| **Flicker fix** | `banjo_renut_all_surface_headers = true` (found by Aibex-dre): glass, bus shelters, lamps and shadows. Off in the NRO's own defaults, on in the release `gta4.toml` | on in the console builds since the European C2-NF cycle, and in the C8T sessions |
| **E0 brightness** | `blur_renut_target_bias_rgb = true`: the light buffer's bias, against HDR brightness peaks. Off in the NRO's own defaults, on in the release `gta4.toml` | on in the console builds since the European A3 cycle; image correct in the developer's C8T session. Its fps cost is not isolated |
| **Audio volume** | `t4_audio_output_gain_db`, adjustable from -12 to +12 dB; +5 dB in the release (Aibex-dre's choice) | in use on the European and TU8 builds; clipping not measured |
| **FPS counter** | `banjo_show_fps = true` in `gta4.toml`, or the menu row "FPS counter" (after a restart). Off by default since the A4 cycle. It shows frames per second and CPU/GPU ms in the top-left corner | the counter was on screen in every earlier test build; the menu row has not been checked on the console |
| **Gyro aiming** | `t4_gyro_mode`: 0 off (default), 1 always, 2 while aiming. Also the menu row "Gyro aiming", which takes effect at once. Full scale `t4_gyro_full_scale_dps = 60` (°/s) | the 60 °/s scale is the testers' choice among 60, 90 and 120 on the European C5 builds. No TU8 session with the gyro on is documented |
| **Switch button icons** | the game shows Xbox 360 button icons; with `switch_icons.t4d` next to the NRO they are replaced by Nintendo Switch icons (Aibex-dre's). Make the file from your own `xbox360.rpf` with `tools/ultimate/switch_icons.py`. Without it the Xbox 360 icons stay | applied in the developer's C8T sessions (`[icons] IC1` log lines) |
| **Draw distance** | no limit added by the port: the game's own timecycle values are used. NoFlicker Plus's 600 m far clip, a change of the game's data, is not used | — |

Population, traffic, draw distance and graphics quality are the game's own: the project does not lower them to gain
speed.
