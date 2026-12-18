// BigTheftNX-4 (A4, 2026-12-13, G1): gyro aiming and camera, off by default (t4_gyro_mode 0).
//
// The SDK calls rex::kernel::xam::g_after_input_state after every successful XamInputGetState (gears-nx's hook, base
// port; xam_input.cpp) with the guest's X_INPUT_STATE. Here the Switch's six-axis sensor of the controller in use
// (handheld, Pro Controller / full key, or the right Joy-Con of a pair) is read, its angular velocity turned into a
// right-stick deflection and added to the stick's own: the buttons, the mapping and the left stick are never touched,
// and the game sees a pad, as on the Xbox 360.
//
// Mode 0 (default): nothing is read (the hook returns at once). 1: always. 2: only while the left trigger is held (the
// game's aim). The sensor is started the first time it is needed, so with the key off it is never started.
// Per frame cost: one shared-memory read of the latest sensor sample (hidGetSixAxisSensorStates), a few float ops.
//
// Units: libnx's angular velocity is in turns per second (1.0 = 360 deg/s). Each axis can be chosen and inverted
// (t4_gyro_yaw_axis / t4_gyro_pitch_axis: 0 x, 1 y, 2 z) because the console's frame differs between handheld and a
// detached controller; the defaults are the common handheld ones and are checked on the console in G2.
// Drift: the first t4_gyro_calibrate_ms of samples after the sensor starts give its bias; afterwards the bias follows
// slowly while the controller is still (rate under 3 deg/s on both axes for half a second).
//
// C4 (G3, A4 6-GYRO read): the A4 bias was -32.58 / -2.59 / 9.33 deg/s (a real one is a few deg/s): the console moved
// while it calibrated, so 32 deg/s stayed on the pitch axis for the whole run, the drift follower (under 3 deg/s) never
// ran, and only one tilt direction looked right. Now the bias is the mean of t4_gyro_calibrate_ms of samples in a row
// that are all under 10 deg/s on every axis (a faster one starts the window again; after 10 s without one, bias 0 and
// the follower alone). And left/right on the z axis was the steering-wheel tilt with the console held upright in the
// hands: t4_gyro_yaw_axis 3 (new default) turns about the world's vertical, the rate projected on the gravity the
// accelerometer gives (filtered), whatever the angle the console is held at; 0-2 keep the fixed axes.
//
// C5 (G4, C4 Y1-GYRO read): the console log says "never still for 1000 ms in 10 s": a still window needed every axis
// under 10 deg/s, so a sensor whose own bias is larger never calibrates and keeps it for the whole run. Now "still" is
// the spread of each axis inside the window (max - min under 6 deg/s, bias under 60), the mean of the window is the bias.
// The user had to turn the console almost a full turn for a quarter turn of the aim: a full stick at 180 deg/s is far
// more than the game's aim turns at a full stick, so the aim moved a fraction of the console. Full scale is now 90 deg/s
// (t4_gyro_full_scale_dps; profiles C5 test 60 / 90 / 120, read with t4_gyro_log). Steadiness as MPayne2-nx's Soft()
// (t4_gyro_steadiness_dps, gta4_gyro.h Steady) replaces the 0.35 smoothing, which lagged every movement; smoothing stays
// as a key, 0 by default. MPayne2-nx writes the camera's angle (position); GTA IV is fed through its right stick (rate),
// so the game's own stick curve still sits between the two: shortcut: stick injection, upgrade to writing the aim
// camera's heading if the profiles cannot find a gain that feels 1:1.
#include <rex/cvar.h>
#include <rex/logging.h>
#include <rex/platform.h>
#include <rex/input/input.h>

#include "gta4_gyro.h"

#include <algorithm>
#include <cmath>
#include <cstdint>

REXCVAR_DEFINE_INT32(t4_gyro_mode, 0, "Theft4/Input",
                     "G1 gyro aiming and camera: 0 off (default; the sensor is not even started), 1 always, 2 only "
                     "while the left trigger (aim) is held. Adds to the right stick; buttons and mapping unchanged")
    .range(0, 2);
REXCVAR_DEFINE_DOUBLE(t4_gyro_sensitivity, 1.0, "Theft4/Input",
                      "G1: gyro sensitivity (1.0: a turn of t4_gyro_full_scale_dps degrees a second is a full stick)")
    .range(0.05, 10.0);
REXCVAR_DEFINE_DOUBLE(t4_gyro_full_scale_dps, 60.0, "Theft4/Input",
                      "G1: degrees a second that give a full right-stick deflection at sensitivity 1.0 (C6: 60, the "
                      "C5 testers' choice of 60/90/120; C5 90, C4 180; lower = the aim follows the console more closely)")
    .range(10.0, 2000.0);
REXCVAR_DEFINE_DOUBLE(t4_gyro_deadzone_dps, 0.75, "Theft4/Input",
                      "G1: rotations slower than this (degrees a second, after the bias and the steadiness) are "
                      "ignored: no creep (C5: 0.75, was 1.5)")
    .range(0.0, 30.0);
REXCVAR_DEFINE_DOUBLE(t4_gyro_steadiness_dps, 2.0, "Theft4/Input",
                      "C5: steadiness (as MPayne2-nx): a rotation slower than this (deg/s) is scaled down by its "
                      "speed over this, so the hand's tremor fades; faster ones are untouched (no lag). 0: off")
    .range(0.0, 10.0);
REXCVAR_DEFINE_BOOL(t4_gyro_log, false, "Theft4/Input",
                    "C5: one log line a second while the gyro acts: degrees the controller turned, the mean stick "
                    "added, the bias (for choosing t4_gyro_full_scale_dps)");
REXCVAR_DEFINE_DOUBLE(t4_gyro_min_output, 0.18, "Theft4/Input",
                      "G1: the smallest stick deflection a rotation past the deadzone gives (0-0.5 of full), so it is "
                      "not lost in the game's own right-stick dead zone")
    .range(0.0, 0.5);
REXCVAR_DEFINE_DOUBLE(t4_gyro_smoothing, 0.0, "Theft4/Input",
                      "G1: smoothing of the rate (0 none, 0.9 heavy): less jitter, more lag (C5: 0, was 0.35; "
                      "t4_gyro_steadiness_dps takes the jitter without the lag)")
    .range(0.0, 0.95);
REXCVAR_DEFINE_INT32(t4_gyro_yaw_axis, 3, "Theft4/Input",
                     "G1: the sensor axis for left/right (0 x, 1 y, 2 z; 3 (C4 default) about the world's vertical, "
                     "from gravity: right whether the console is held flat or upright)")
    .range(0, 3);
REXCVAR_DEFINE_INT32(t4_gyro_pitch_axis, 0, "Theft4/Input", "G1: the sensor axis for up/down (0 x, 1 y, 2 z)")
    .range(0, 2);
REXCVAR_DEFINE_BOOL(t4_gyro_invert_yaw, false, "Theft4/Input", "G1: invert left/right");
REXCVAR_DEFINE_BOOL(t4_gyro_invert_pitch, false, "Theft4/Input", "G1: invert up/down");
REXCVAR_DEFINE_INT32(t4_gyro_calibrate_ms, 1000, "Theft4/Input",
                     "G1: milliseconds of samples after the sensor starts that give its bias (hold the console still)")
    .range(0, 10000);

namespace rex::kernel::xam {
extern void (*g_after_input_state)(uint32_t user, void* state);
}

#if REX_PLATFORM_SWITCH
#include <switch.h>

namespace theft4::gyro {
namespace {

struct Sensor {
  bool started = false, failed = false;
  HidSixAxisSensorHandle handheld{}, full{}, dual[2]{};
  float bias[3] = {0, 0, 0};
  double bias_sum[3] = {0, 0, 0};
  uint32_t bias_n = 0;
  uint64_t start_tick = 0, still_since = 0, cal_since = 0;
  bool calibrated = false;
  float up[3] = {0, 0, 0};  // C4: filtered acceleration (G): the world's vertical in the sensor's frame
  float yaw = 0, pitch = 0;  // smoothed rates, deg/s
  uint64_t last_sample = ~0ull;
  float cal_min[3] = {0, 0, 0}, cal_max[3] = {0, 0, 0};  // C5: the still window's spread
  uint64_t last_tick = 0, log_since = 0;                  // C5: t4_gyro_log
  double turned_yaw = 0, turned_pitch = 0, stick_x = 0, stick_y = 0;
  uint32_t log_n = 0;
};
Sensor g;

bool Start() {
  if (g.started || g.failed)
    return g.started;
  Result r = hidGetSixAxisSensorHandles(&g.handheld, 1, HidNpadIdType_Handheld, HidNpadStyleTag_NpadHandheld);
  if (R_SUCCEEDED(r)) r = hidGetSixAxisSensorHandles(&g.full, 1, HidNpadIdType_No1, HidNpadStyleTag_NpadFullKey);
  if (R_SUCCEEDED(r)) r = hidGetSixAxisSensorHandles(g.dual, 2, HidNpadIdType_No1, HidNpadStyleTag_NpadJoyDual);
  if (R_SUCCEEDED(r)) r = hidStartSixAxisSensor(g.handheld);
  if (R_SUCCEEDED(r)) r = hidStartSixAxisSensor(g.full);
  if (R_SUCCEEDED(r)) r = hidStartSixAxisSensor(g.dual[0]);
  if (R_SUCCEEDED(r)) r = hidStartSixAxisSensor(g.dual[1]);
  if (R_FAILED(r)) {
    g.failed = true;
    REXLOG_WARN("[gyro] G1: the six-axis sensor did not start (0x{:X}): gyro off for this run", r);
    return false;
  }
  g.started = true;
  g.start_tick = armGetSystemTick();
  REXLOG_INFO("[gyro] G1: six-axis sensor started (mode {}, calibrating for {} ms: hold the console still)",
              REXCVAR_GET(t4_gyro_mode), REXCVAR_GET(t4_gyro_calibrate_ms));
  return true;
}

// The latest sample of the controller player 1 uses now.
bool Read(HidSixAxisSensorState& s) {
  HidSixAxisSensorHandle h;
  if (hidGetNpadStyleSet(HidNpadIdType_Handheld) & HidNpadStyleTag_NpadHandheld)
    h = g.handheld;
  else {
    const u32 style = hidGetNpadStyleSet(HidNpadIdType_No1);
    if (style & HidNpadStyleTag_NpadFullKey) h = g.full;
    else if (style & HidNpadStyleTag_NpadJoyDual) h = g.dual[1];  // the right Joy-Con: the aiming hand
    else return false;
  }
  return hidGetSixAxisSensorStates(h, &s, 1) == 1;
}

float Axis(const HidVector& v, int axis) { return axis == 0 ? v.x : axis == 1 ? v.y : v.z; }

void AfterInputState(uint32_t user, void* raw) {
  const int mode = REXCVAR_GET(t4_gyro_mode);
  if (mode == 0 || user != 0 || !raw)
    return;
  auto* state = static_cast<rex::input::X_INPUT_STATE*>(raw);
  if (!Start())
    return;
  HidSixAxisSensorState s{};
  if (!Read(s))
    return;
  const uint64_t now = armGetSystemTick();
  const uint64_t freq = armGetSystemTickFreq();
  float rate[3] = {s.angular_velocity.x * 360.0f, s.angular_velocity.y * 360.0f, s.angular_velocity.z * 360.0f};
  const bool fresh = s.sampling_number != g.last_sample;
  g.last_sample = s.sampling_number;
  // C4: gravity, filtered (a new sample only; an accelerometer reading far from 1 G is a shake: skipped).
  const float a[3] = {s.acceleration.x, s.acceleration.y, s.acceleration.z};
  const float a_len = std::sqrt(a[0] * a[0] + a[1] * a[1] + a[2] * a[2]);
  if (fresh && a_len > 0.5f && a_len < 1.5f) {
    const bool first = g.up[0] == 0 && g.up[1] == 0 && g.up[2] == 0;
    for (int i = 0; i < 3; i++) g.up[i] = first ? a[i] : 0.9f * g.up[i] + 0.1f * a[i];
  }
  // Calibration (C4, C5): calibrate_ms of samples in a row whose spread on each axis stays under kSpreadDps (and whose
  // rate stays under kMaxBiasDps: a turn, not a bias) give the bias, their mean.
  if (!g.calibrated) {
    constexpr float kSpreadDps = 6.0f, kMaxBiasDps = 60.0f;
    const uint64_t cal_ticks = uint64_t(REXCVAR_GET(t4_gyro_calibrate_ms)) * freq / 1000;
    if (!g.cal_since) g.cal_since = now;
    if (fresh) {
      bool moved = false;
      for (int i = 0; i < 3; i++) {
        const float lo = g.bias_n ? std::min(g.cal_min[i], rate[i]) : rate[i];
        const float hi = g.bias_n ? std::max(g.cal_max[i], rate[i]) : rate[i];
        moved |= hi - lo > kSpreadDps || std::fabs(rate[i]) > kMaxBiasDps;
        g.cal_min[i] = lo, g.cal_max[i] = hi;
      }
      if (moved) {  // the window starts again from this sample
        g.bias_n = 0;
        g.cal_since = now;
        for (int i = 0; i < 3; i++) g.cal_min[i] = g.cal_max[i] = rate[i];
      }
      if (std::fabs(rate[0]) <= kMaxBiasDps && std::fabs(rate[1]) <= kMaxBiasDps && std::fabs(rate[2]) <= kMaxBiasDps) {
        if (g.bias_n == 0)
          for (int i = 0; i < 3; i++) g.bias_sum[i] = 0;
        for (int i = 0; i < 3; i++) g.bias_sum[i] += rate[i];
        g.bias_n++;
      }
    }
    if (now - g.cal_since >= cal_ticks && (g.bias_n >= 8 || cal_ticks == 0)) {
      for (int i = 0; i < 3; i++) g.bias[i] = g.bias_n ? float(g.bias_sum[i] / g.bias_n) : 0.0f;
      REXLOG_INFO("[gyro] C4: bias {:.2f} {:.2f} {:.2f} deg/s from {} still samples; gravity {:.2f} {:.2f} {:.2f} G; "
                  "yaw axis {}", g.bias[0], g.bias[1], g.bias[2], g.bias_n, g.up[0], g.up[1], g.up[2],
                  REXCVAR_GET(t4_gyro_yaw_axis));
      g.calibrated = true;
    } else if (now - g.start_tick > 10 * freq) {
      REXLOG_WARN("[gyro] C4: never still for {} ms in 10 s: bias 0, the drift follower alone",
                  REXCVAR_GET(t4_gyro_calibrate_ms));
      g.calibrated = true;
    }
    if (!g.calibrated) return;
  }
  for (int i = 0; i < 3; i++) rate[i] -= g.bias[i];
  const int ya = REXCVAR_GET(t4_gyro_yaw_axis), pa = REXCVAR_GET(t4_gyro_pitch_axis);
  // C4: the rate about the world's vertical (gravity), or a fixed axis (0-2, or no gravity yet).
  float yaw_rate = rate[ya < 3 ? ya : 2];
  const float up_len = std::sqrt(g.up[0] * g.up[0] + g.up[1] * g.up[1] + g.up[2] * g.up[2]);
  // The sign keeps axis 2's with the console flat: the HID accelerometer reads about (0, 0, -1) G flat on a table
  // (shortcut: from emulator sources, not measured; the calibration line logs it: check it on the console, G3).
  if (ya == 3 && up_len > 0.5f) yaw_rate = -(rate[0] * g.up[0] + rate[1] * g.up[1] + rate[2] * g.up[2]) / up_len;
  // Drift: still for half a second -> the bias follows slowly.
  // (C4: all three axes still: a roll alone would otherwise move the bias of the axes yaw 3 projects)
  if (std::fabs(rate[0]) < 3.0f && std::fabs(rate[1]) < 3.0f && std::fabs(rate[2]) < 3.0f) {
    if (!g.still_since) g.still_since = now;
    if (now - g.still_since > freq / 2)
      for (int i = 0; i < 3; i++) g.bias[i] += 0.02f * rate[i];
  } else {
    g.still_since = 0;
  }
  const float k = float(REXCVAR_GET(t4_gyro_smoothing)), steady = float(REXCVAR_GET(t4_gyro_steadiness_dps));
  const float yaw = Steady(yaw_rate * (REXCVAR_GET(t4_gyro_invert_yaw) ? 1.0f : -1.0f), steady);
  const float pitch = Steady(rate[pa] * (REXCVAR_GET(t4_gyro_invert_pitch) ? -1.0f : 1.0f), steady);
  g.yaw = k * g.yaw + (1.0f - k) * yaw;
  g.pitch = k * g.pitch + (1.0f - k) * pitch;
  const double dt = g.last_tick ? double(now - g.last_tick) / double(freq) : 0.0;
  g.last_tick = now;
  if (mode == 2 && state->gamepad.left_trigger < 30)
    return;  // aim only: the rates keep being smoothed, nothing added
  const float sens = float(REXCVAR_GET(t4_gyro_sensitivity)), full = float(REXCVAR_GET(t4_gyro_full_scale_dps));
  const float dz = float(REXCVAR_GET(t4_gyro_deadzone_dps)), mo = float(REXCVAR_GET(t4_gyro_min_output));
  const int16_t rx0 = int16_t(state->gamepad.thumb_rx), ry0 = int16_t(state->gamepad.thumb_ry);
  state->gamepad.thumb_rx = AddToStick(rx0, g.yaw, sens, full, dz, mo);
  state->gamepad.thumb_ry = AddToStick(ry0, g.pitch, sens, full, dz, mo);
  if (REXCVAR_GET(t4_gyro_log) && dt > 0.0 && dt < 0.25) {
    g.turned_yaw += g.yaw * dt, g.turned_pitch += g.pitch * dt;
    g.stick_x += std::fabs(float(int16_t(state->gamepad.thumb_rx) - rx0)) / 32767.0f;
    g.stick_y += std::fabs(float(int16_t(state->gamepad.thumb_ry) - ry0)) / 32767.0f;
    g.log_n++;
    if (!g.log_since) g.log_since = now;
    if (now - g.log_since >= freq) {
      REXLOG_INFO("[gyro] C5 1 s: controller turned yaw {:.1f} deg, pitch {:.1f} deg; stick added, mean of {} reads: "
                  "x {:.2f} y {:.2f}; bias {:.2f} {:.2f} {:.2f} deg/s; full scale {:.0f} deg/s, sensitivity {:.2f}",
                  g.turned_yaw, g.turned_pitch, g.log_n, g.stick_x / g.log_n, g.stick_y / g.log_n, g.bias[0],
                  g.bias[1], g.bias[2], full, sens);
      g.turned_yaw = g.turned_pitch = g.stick_x = g.stick_y = 0;
      g.log_n = 0;
      g.log_since = now;
    }
  }
}

// Installed at start; the hook itself returns at once while t4_gyro_mode is 0.
struct Install {
  Install() { rex::kernel::xam::g_after_input_state = &AfterInputState; }
} g_install;

}  // namespace
}  // namespace theft4::gyro
#endif  // REX_PLATFORM_SWITCH
