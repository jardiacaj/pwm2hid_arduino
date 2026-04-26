#pragma once
#include <Arduino.h>
#include "config.h"

// Calibration result: detected axis range and neutral centre.
struct PwmTiming {
    uint16_t axis_min_us;    // minimum observed pulse on axis channels
    uint16_t axis_max_us;    // maximum observed pulse on axis channels
    uint16_t axis_center_us; // midpoint (neutral / centre position)
};

// Set all channel pins as inputs.  Call once from setup().
void pwm_poller_init();

// Observe CALIB_FRAMES frames using a wide acceptance window.
// Detects the inter-frame gap duration and axis pulse range.
// Updates the internal gap threshold used by poll_frame().
//
// Move sticks to full extent during calibration for best range detection.
// If sticks are not moved, defaults to centre ± 500 µs.
//
// Returns true with *timing_out populated, or false if no signal arrives
// within ~5 seconds.
bool pwm_calibrate(PwmTiming *timing_out);

// Block until one complete receiver frame is captured.
//
// Syncs on the inter-frame gap (as detected by calibration, or the
// FRAME_GAP_MIN_US fallback), then records pulse widths for all channels.
//
// Returns true with raw pulse widths in frame_out[], or false on timeout
// (signal absent for >= SIGNAL_LOSS_MS).
//
// Missed frames during Serial output are harmless: the next call re-syncs
// on the following gap before capturing a fresh frame.
bool poll_frame(uint16_t *frame_out);
