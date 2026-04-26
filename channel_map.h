#pragma once
#include <Arduino.h>
#include <Joystick.h>
#include "config.h"

// Joystick axis index values used by emit_channels() / set_axis().
#define AXIS_X  0
#define AXIS_Y  1
#define AXIS_RX 2
#define AXIS_RY 3

// Last-sent values, used to skip redundant HID emits and track button hysteresis.
extern uint16_t axis_last_us[NUM_AXES];
extern bool     btn_last_state[NUM_BUTTONS];

// Initialise axis/button tracking state and call Joystick.begin().
// Sets the HID axis ranges to match the receiver's observed pulse range
// (typically supplied by pwm_calibrate(); fall back to AXIS_MIN/MAX/CENTER
// from config.h if calibration is skipped).
void channel_map_init(uint16_t axis_min_us, uint16_t axis_max_us, uint16_t axis_center_us);

// Convert one frame of channel values (µs) into HID joystick events.
void emit_channels(const uint16_t *frame, uint8_t ch_count);

// Set all axes to AXIS_CENTER_US and release all buttons.
void reset_to_neutral();
