#include "channel_map.h"
#include "config.h"
#include <Joystick.h>

// Joystick object — defined here; extern-declared in the .ino.
// 7 buttons, 0 hat switches, X/Y/Rx/Ry axes only.
Joystick_ Joystick(
    JOYSTICK_DEFAULT_REPORT_ID,
    JOYSTICK_TYPE_JOYSTICK,
    NUM_BUTTONS,   // buttonCount
    0,             // hatSwitchCount
    true,          // includeXAxis
    true,          // includeYAxis
    false,         // includeZAxis
    true,          // includeRxAxis
    true,          // includeRyAxis
    false,         // includeRzAxis
    false,         // includeRudder
    false,         // includeThrottle
    false,         // includeAccelerator
    false,         // includeBrake
    false          // includeSteering
);

uint16_t axis_last_us[NUM_AXES];
bool     btn_last_state[NUM_BUTTONS];

// Calibrated axis range — set by channel_map_init() so that the inversion
// math in update_axis() and the neutral fallback in reset_to_neutral()
// track the receiver's actual pulse range, not the config.h defaults.
static uint16_t _axis_min      = AXIS_MIN_US;
static uint16_t _axis_max      = AXIS_MAX_US;
static uint16_t _axis_center   = AXIS_CENTER_US;
// Width of the central deadzone in µs, computed from AXIS_DEADZONE_PCT and
// the calibrated axis range at init time.
static uint16_t _deadzone_us   = 0;

// ── Channel map — Absima CR10P / Dumbo RC DDF-350 profile ─────────────────
//
// ch   pin  type  HID
//  1    2   axis  X       steering
//  2    3   axis  Y       throttle
//  3    4   btn   btn 0   momentary switch
//  4    5   btn   btn 1   momentary switch
//  5    6   axis  Rx      aux proportional
//  6    7   axis  Ry      aux proportional
//  7    8   n-pos btn 2 (>1300 µs) + btn 3 (>1700 µs)  3-pos switch
//  8    9   btn   btn 4   momentary switch
//  9   10   btn   btn 5
// 10   11   btn   btn 6

static void set_axis(uint8_t axis_idx, int32_t value_us) {
    switch (axis_idx) {
        case AXIS_X:  Joystick.setXAxis(value_us);  break;
        case AXIS_Y:  Joystick.setYAxis(value_us);  break;
        case AXIS_RX: Joystick.setRxAxis(value_us); break;
        case AXIS_RY: Joystick.setRyAxis(value_us); break;
    }
}

static void update_axis(uint8_t axis_idx, uint16_t raw_us, bool invert) {
    int32_t value = invert ? ((int32_t)_axis_min + (int32_t)_axis_max - (int32_t)raw_us)
                           : (int32_t)raw_us;
    if (_deadzone_us > 0 && (uint32_t)abs(value - (int32_t)_axis_center) <= _deadzone_us) {
        value = (int32_t)_axis_center;
    }
    if ((uint16_t)value != axis_last_us[axis_idx]) {
        axis_last_us[axis_idx] = (uint16_t)value;
        set_axis(axis_idx, value);
    }
}

static void update_button(uint8_t btn_idx, uint16_t raw_us,
                          uint16_t threshold, uint16_t hysteresis) {
    int16_t hys     = btn_last_state[btn_idx] ? (int16_t)hysteresis : -(int16_t)hysteresis;
    bool    pressed = (int32_t)raw_us > ((int32_t)threshold - hys);
    if (pressed != btn_last_state[btn_idx]) {
        btn_last_state[btn_idx] = pressed;
        Joystick.setButton(btn_idx, pressed ? 1 : 0);
    }
}

void channel_map_init(uint16_t axis_min_us, uint16_t axis_max_us, uint16_t axis_center_us) {
    _axis_min    = axis_min_us;
    _axis_max    = axis_max_us;
    _axis_center = axis_center_us;
    // Half-range × pct / 100 → µs threshold around centre.
    _deadzone_us = (uint16_t)(((uint32_t)(axis_max_us - axis_min_us) * AXIS_DEADZONE_PCT) / 200UL);

    Joystick.setXAxisRange(_axis_min,  _axis_max);
    Joystick.setYAxisRange(_axis_min,  _axis_max);
    Joystick.setRxAxisRange(_axis_min, _axis_max);
    Joystick.setRyAxisRange(_axis_min, _axis_max);

    for (uint8_t i = 0; i < NUM_AXES;    i++) axis_last_us[i]   = _axis_center;
    for (uint8_t i = 0; i < NUM_BUTTONS; i++) btn_last_state[i] = false;

    Joystick.begin(false);
}

void emit_channels(const uint16_t *frame, uint8_t ch_count) {
    if (ch_count >= 1)  update_axis(AXIS_X,  frame[0], false);  // ch1 steering
    if (ch_count >= 2)  update_axis(AXIS_Y,  frame[1], false);  // ch2 throttle
    if (ch_count >= 3)  update_button(0, frame[2], BUTTON_THRESHOLD_US, BUTTON_HYSTERESIS_US);
    if (ch_count >= 4)  update_button(1, frame[3], BUTTON_THRESHOLD_US, BUTTON_HYSTERESIS_US);
    if (ch_count >= 5)  update_axis(AXIS_RX, frame[4], false);  // ch5 Rx
    if (ch_count >= 6)  update_axis(AXIS_RY, frame[5], false);  // ch6 Ry
    if (ch_count >= 7) {                                         // ch7 3-pos switch
        update_button(2, frame[6], 1300, BUTTON_HYSTERESIS_US);
        update_button(3, frame[6], 1700, BUTTON_HYSTERESIS_US);
    }
    if (ch_count >= 8)  update_button(4, frame[7], BUTTON_THRESHOLD_US, BUTTON_HYSTERESIS_US);
    if (ch_count >= 9)  update_button(5, frame[8], BUTTON_THRESHOLD_US, BUTTON_HYSTERESIS_US);
    if (ch_count >= 10) update_button(6, frame[9], BUTTON_THRESHOLD_US, BUTTON_HYSTERESIS_US);

    Joystick.sendState();
}

void reset_to_neutral() {
    for (uint8_t i = 0; i < NUM_AXES; i++) {
        axis_last_us[i] = _axis_center;
        set_axis(i, _axis_center);
    }
    for (uint8_t i = 0; i < NUM_BUTTONS; i++) {
        btn_last_state[i] = false;
        Joystick.setButton(i, 0);
    }
    Joystick.sendState();
}
