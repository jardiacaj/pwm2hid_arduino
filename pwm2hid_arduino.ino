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
static uint32_t last_valid_ms  = 0;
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

    last_valid_ms = millis();
}

void loop() {
    uint32_t now = millis();

    if (now - last_emit_ms >= EMIT_INTERVAL_MS) {
        last_emit_ms = now;

        // Atomic snapshot: copy channels and clear updated flags together.
        noInterrupts();
        uint16_t frame[NUM_CHANNELS];
        bool any_updated = false;
        for (uint8_t i = 0; i < NUM_CHANNELS; i++) {
            frame[i] = pwm_channels[i];
            if (pwm_updated[i]) {
                any_updated    = true;
                pwm_updated[i] = false;
            }
        }
        interrupts();

        if (any_updated) {
            last_valid_ms = now;

#if SERIAL_DEBUG
            if (first_signal) {
                Serial.println(F("RC signal acquired"));
            }
            if (in_signal_loss) {
                Serial.println(F("Signal restored"));
            }
#endif
            first_signal   = false;
            in_signal_loss = false;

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
    }

    if (!in_signal_loss && !first_signal &&
        (millis() - last_valid_ms) > SIGNAL_LOSS_MS) {
        in_signal_loss = true;
        reset_to_neutral();
#if SERIAL_DEBUG
        Serial.println(F("Signal lost — joystick reset to neutral"));
#endif
    }
}
