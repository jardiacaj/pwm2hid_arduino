// pwm2hid_arduino — RC receiver PWM channel outputs → USB HID joystick
//
// Target: Arduino Leonardo or Pro Micro (ATmega32U4)
// Requires: ArduinoJoystickLibrary by Matthew Heironimus
//
// Each receiver channel output is wired to a dedicated pin (pins 2–11).
// The firmware polls all pins in a tight loop, measures servo PWM pulse
// widths (1100–1900 µs), and reports them as USB HID axes and buttons.
//
// With SERIAL_DEBUG 1 the Serial.println() after each frame blocks polling
// for ~1 ms, causing one frame to be missed.  poll_frame() re-syncs on the
// next inter-frame gap automatically, so no stale data is ever emitted.
//
// See config.h to adjust pin assignments, timing, and debug settings.
// See channel_map.cpp to modify the channel-to-axis/button mapping.

#include "config.h"
#include "pwm_poller.h"
#include "channel_map.h"

extern Joystick_ Joystick;

static bool first_signal   = true;
static bool in_signal_loss = false;

void setup() {
#if SERIAL_DEBUG
    Serial.begin(SERIAL_BAUD);
    while (!Serial && millis() < 3000) {}
    Serial.println(F("pwm2hid_arduino starting"));
#endif

    pwm_poller_init();

#if SERIAL_DEBUG
    Serial.println(F("Calibrating — move sticks to full extent now..."));
#endif

    PwmTiming t;
    if (pwm_calibrate(&t)) {
#if SERIAL_DEBUG
        Serial.print(F("Calibrated: axis "));
        Serial.print(t.axis_min_us); Serial.print(F(" .. "));
        Serial.print(t.axis_max_us); Serial.print(F(" (centre "));
        Serial.print(t.axis_center_us); Serial.println(F(")"));
#endif
        channel_map_init(t.axis_min_us, t.axis_max_us, t.axis_center_us);
    } else {
#if SERIAL_DEBUG
        Serial.println(F("Calibration failed (no signal) — using config defaults"));
#endif
        channel_map_init(AXIS_MIN_US, AXIS_MAX_US, AXIS_CENTER_US);
    }
}

void loop() {
    uint16_t frame[NUM_CHANNELS];

    if (poll_frame(frame)) {
        if (first_signal || in_signal_loss) {
#if SERIAL_DEBUG
            Serial.println(first_signal ? F("RC signal acquired") : F("Signal restored"));
#endif
            first_signal   = false;
            in_signal_loss = false;
        }

        emit_channels(frame, NUM_CHANNELS);

#if SERIAL_DEBUG
        Serial.print(F("ch:"));
        for (uint8_t i = 0; i < NUM_CHANNELS; i++) {
            Serial.print(' ');
            Serial.print(frame[i]);
        }
        Serial.println();
        // Returning here causes the next poll_frame() to miss ~1 frame.
        // It will re-sync on the following inter-frame gap.
#endif
    } else if (!first_signal && !in_signal_loss) {
        in_signal_loss = true;
        reset_to_neutral();
#if SERIAL_DEBUG
        Serial.println(F("Signal lost — joystick reset to neutral"));
#endif
    }
}
