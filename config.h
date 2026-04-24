#pragma once

// ── Pin assignments ────────────────────────────────────────────────────────
// All pins must be interrupt-capable on ATmega32U4 (Arduino Leonardo / Pro Micro).
// Ch1–Ch5 use external interrupts (INT0–INT3, INT6).
// Ch6–Ch8 use pin-change interrupts (PCINT4–PCINT6, Port B).
//
// Pin  | ATmega32U4 | Interrupt
// -----|------------|----------
//   3  | PD0        | INT0
//   2  | PD1        | INT1
//   0  | PD2        | INT2   (hardware UART RX – safe; Serial uses USB CDC)
//   1  | PD3        | INT3   (hardware UART TX – safe; Serial uses USB CDC)
//   7  | PE6        | INT6
//   8  | PB4        | PCINT4
//   9  | PB5        | PCINT5
//  10  | PB6        | PCINT6
#define CH1_PIN  3
#define CH2_PIN  2
#define CH3_PIN  0
#define CH4_PIN  1
#define CH5_PIN  7
#define CH6_PIN  8
#define CH7_PIN  9
#define CH8_PIN  10
#define NUM_CHANNELS  8

// ── PWM timing (µs) ────────────────────────────────────────────────────────
#define CHANNEL_MIN_US   500     // shortest pulse accepted as a valid channel value
#define CHANNEL_MAX_US   2100    // longest pulse accepted as a valid channel value
#define AXIS_MIN_US      1100    // axis minimum (stick at full negative)
#define AXIS_MAX_US      1900    // axis maximum (stick at full positive)
#define AXIS_CENTER_US   1500    // axis neutral / centre

// ── HID dimensions ─────────────────────────────────────────────────────────
#define NUM_AXES     4   // X, Y, Rx, Ry
#define NUM_BUTTONS  5   // ch3, ch4, ch7×2 (3-pos), ch8

// ── Axis deadband (µs) ─────────────────────────────────────────────────────
// Suppress HID events when axis has not moved by at least this much.
// micros() resolution is 4 µs on ATmega32U4 at 16 MHz, giving ~200 steps
// across the 800 µs axis range.  0 disables the deadband entirely.
#define AXIS_DEADBAND_US  0

// ── Button thresholds ──────────────────────────────────────────────────────
#define BUTTON_THRESHOLD_US   1500
#define BUTTON_HYSTERESIS_US  21

// ── HID report rate ────────────────────────────────────────────────────────
// A HID report is sent when all wired channels have fresh data (one full
// receiver frame) AND at least MIN_EMIT_INTERVAL_MS has elapsed — this
// automatically syncs to the receiver's actual frame rate (50/100/200 Hz…).
//
// MAX_EMIT_INTERVAL_MS is a fallback: if not all channels update within this
// window (e.g. receiver has fewer channels than NUM_CHANNELS), we emit with
// whatever data is available.  Set equal to MIN_EMIT_INTERVAL_MS to always
// emit at a fixed rate regardless of channel completion.
#define MIN_EMIT_INTERVAL_MS   5    // maximum emit rate: 200 Hz
#define MAX_EMIT_INTERVAL_MS  50    // minimum emit rate:  20 Hz (fallback)

// ── Signal loss ────────────────────────────────────────────────────────────
// Time (ms) with no valid pulse before the joystick is reset to neutral.
#define SIGNAL_LOSS_MS  500

// ── Serial debug ───────────────────────────────────────────────────────────
// Set to 0 before deploying; debug output costs ~10 µs per println().
#define SERIAL_DEBUG  1
#define SERIAL_BAUD   115200
