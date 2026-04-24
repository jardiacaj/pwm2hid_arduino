// pwm2hid_arduino — RC receiver PWM channel outputs → USB HID joystick
//
// Target: Arduino Leonardo or Pro Micro (ATmega32U4)
// Requires: ArduinoJoystickLibrary by Matthew Heironimus
//
// Each receiver channel output is wired to a dedicated interrupt-capable pin.
// The firmware measures servo PWM pulse widths (1100–1900 µs) and reports
// them as USB HID joystick axes and buttons at ~50 Hz.
//
// See config.h to adjust pin assignments, timing, and debug settings.
// See channel_map.cpp to modify the channel-to-axis/button mapping.

#include "config.h"
#include "pwm_reader.h"
#include "channel_map.h"

// Joystick is defined in channel_map.cpp; extern here for the linker.
extern Joystick_ Joystick;

static bool     first_signal   = true;
static bool     in_signal_loss = false;
static uint32_t last_emit_ms   = 0;

void setup() {
#if SERIAL_DEBUG
    Serial.begin(SERIAL_BAUD);
    while (!Serial && millis() < 3000) {}
    Serial.println(F("pwm2hid_arduino starting"));
    Serial.println(F("Waiting for RC signal..."));
#endif

    channel_map_init();
    pwm_reader_init();

    last_emit_ms = millis();
}

void loop() {
    uint32_t now     = millis();
    uint32_t elapsed = now - last_emit_ms;

    // Atomic snapshot: read all channels and check which have fresh data.
    noInterrupts();
    uint16_t frame[NUM_CHANNELS];
    bool all_updated = true;
    bool any_updated = false;
    for (uint8_t i = 0; i < NUM_CHANNELS; i++) {
        frame[i] = pwm_channels[i];
        if (pwm_updated[i]) any_updated = true;
        else                all_updated = false;
    }
    // Emit when a complete receiver frame is ready (all channels fresh) and
    // the minimum interval has elapsed, OR when the maximum interval expires
    // with at least some data (fallback for receivers with fewer channels).
    bool do_emit = (all_updated && elapsed >= MIN_EMIT_INTERVAL_MS) ||
                   (any_updated && elapsed >= MAX_EMIT_INTERVAL_MS);
    if (do_emit) {
        for (uint8_t i = 0; i < NUM_CHANNELS; i++) pwm_updated[i] = false;
    }
    interrupts();

    if (do_emit) {
        last_emit_ms = now;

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
#endif
    }

    if (!in_signal_loss && !first_signal &&
        (millis() - last_emit_ms) > SIGNAL_LOSS_MS) {
        in_signal_loss = true;
        reset_to_neutral();
#if SERIAL_DEBUG
        Serial.println(F("Signal lost — joystick reset to neutral"));
#endif
    }
}
