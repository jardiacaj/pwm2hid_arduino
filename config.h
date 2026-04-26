#pragma once

// ── Pin assignments ────────────────────────────────────────────────────────
// Polling (not interrupts) is used, so any digital pin works.
// Sequential numbering makes wiring straightforward.
#define CH1_PIN   2
#define CH2_PIN   3
#define CH3_PIN   4
#define CH4_PIN   5
#define CH5_PIN   6
#define CH6_PIN   7
#define CH7_PIN   8
#define CH8_PIN   9
#define CH9_PIN   10
#define CH10_PIN  11
#define NUM_CHANNELS  10

// ── PWM acceptance window (µs) ─────────────────────────────────────────────
// Pulses outside this window are rejected as invalid.  Wide defaults accept
// most hobby receivers; narrow if noise is a problem.
#define CHANNEL_MIN_US   400
#define CHANNEL_MAX_US   2600

// ── Default axis range (µs) ────────────────────────────────────────────────
// Used before calibration completes (or if calibration fails).
// Standard RC: 1100–1900 µs.  Some systems use 1000–2000 µs.
#define AXIS_MIN_US      1100
#define AXIS_MAX_US      1900
#define AXIS_CENTER_US   1500

// ── Frame gap ──────────────────────────────────────────────────────────────
// Minimum all-LOW duration treated as inter-frame gap (fallback; overridden
// by calibration).  At 50 Hz the gap is ~18 ms; at 200 Hz ~3 ms.
#define FRAME_GAP_MIN_US  2000

// ── Calibration ────────────────────────────────────────────────────────────
// Number of frames to observe during startup calibration.
// At 50 Hz: ~1 s.  At 200 Hz: ~0.25 s.
// Move sticks to full extent during calibration for best axis range detection.
#define CALIB_FRAMES  50

// ── HID dimensions ─────────────────────────────────────────────────────────
#define NUM_AXES     4   // ch1=X, ch2=Y, ch5=Rx, ch6=Ry
#define NUM_BUTTONS  7   // ch3, ch4, ch7(×2 n-pos), ch8, ch9, ch10

// ── Axis central deadzone (% of half-range from centre) ────────────────────
// Stick values within ±AXIS_DEADZONE_PCT % of the centre (relative to half
// the calibrated axis range) snap to exactly centre, killing stick-at-rest
// jitter without affecting precision near the extremes.  0 disables.
#define AXIS_DEADZONE_PCT  0

// ── Button thresholds ──────────────────────────────────────────────────────
#define BUTTON_THRESHOLD_US   1500
#define BUTTON_HYSTERESIS_US  21

// ── Signal loss ────────────────────────────────────────────────────────────
// poll_frame() times out after SIGNAL_LOSS_MS with no valid frame.
#define SIGNAL_LOSS_MS  500

// ── Serial debug ───────────────────────────────────────────────────────────
// Set to 0 before deploying.  With SERIAL_DEBUG 1, the println() after each
// frame blocks polling for ~1 ms; poll_frame() re-syncs automatically.
#define SERIAL_DEBUG  1
#define SERIAL_BAUD   115200
