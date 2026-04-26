#include "pwm_poller.h"
#include "config.h"

// Inter-frame gap threshold (µs) used by poll_frame().  Updated by
// pwm_calibrate() based on the observed frame period.  Falls back to
// FRAME_GAP_MIN_US until calibrated.
static uint32_t _gap_threshold_us = (uint32_t)FRAME_GAP_MIN_US;

// Read all 10 channel pins in one pass using direct port register access.
// Returns a 10-bit mask: bit i is HIGH when channel (i+1)'s pin is HIGH.
//
// Pin → ATmega32U4 port/bit mapping (Arduino Leonardo / Pro Micro):
//   Pin 2  → PD1    Pin 3  → PD0    Pin 4  → PD4    Pin 5  → PC6
//   Pin 6  → PD7    Pin 7  → PE6    Pin 8  → PB4    Pin 9  → PB5
//   Pin 10 → PB6    Pin 11 → PB7
static inline uint16_t _sample() {
    uint8_t d = PIND;
    uint8_t c = PINC;
    uint8_t e = PINE;
    uint8_t b = PINB;
    return (uint16_t)(
        (uint16_t)(((d >> PD1) & 1)      )  |  // pin 2,  ch1
        (uint16_t)(((d >> PD0) & 1) <<  1)  |  // pin 3,  ch2
        (uint16_t)(((d >> PD4) & 1) <<  2)  |  // pin 4,  ch3
        (uint16_t)(((c >> PC6) & 1) <<  3)  |  // pin 5,  ch4
        (uint16_t)(((d >> PD7) & 1) <<  4)  |  // pin 6,  ch5
        (uint16_t)(((e >> PE6) & 1) <<  5)  |  // pin 7,  ch6
        (uint16_t)(((b >> PB4) & 1) <<  6)  |  // pin 8,  ch7
        (uint16_t)(((b >> PB5) & 1) <<  7)  |  // pin 9,  ch8
        (uint16_t)(((b >> PB6) & 1) <<  8)  |  // pin 10, ch9
        (uint16_t)(((b >> PB7) & 1) <<  9)     // pin 11, ch10
    );
}

void pwm_poller_init() {
    const uint8_t pins[NUM_CHANNELS] = {
        CH1_PIN, CH2_PIN, CH3_PIN, CH4_PIN, CH5_PIN,
        CH6_PIN, CH7_PIN, CH8_PIN, CH9_PIN, CH10_PIN
    };
    for (uint8_t i = 0; i < NUM_CHANNELS; i++) {
        pinMode(pins[i], INPUT);
    }
}

// Three-phase frame capture parameterised by the inter-frame gap threshold
// and the acceptance window for individual pulses.  Optionally records the
// micros() timestamp of the frame's first rising edge in *frame_start_out.
//
// Returns true with raw pulse widths in frame_out[] (NOT clamped — the
// caller / Joystick library handles range mapping), or false on timeout
// or out-of-range pulse.
static bool _poll_frame_inner(uint16_t *frame_out,
                              uint32_t *frame_start_out,
                              uint32_t  gap_threshold_us,
                              uint32_t  pulse_min_us,
                              uint32_t  pulse_max_us) {
    uint32_t start_ms = millis();

    // Phase 1: find inter-frame gap — all channels LOW for >= gap_threshold.
    {
        uint32_t gap_since = micros();
        for (;;) {
            if (millis() - start_ms > (uint32_t)SIGNAL_LOSS_MS) return false;
            if (_sample() == 0) {
                if (micros() - gap_since >= gap_threshold_us) break;
            } else {
                gap_since = micros();
            }
        }
    }

    // Phase 2: wait for frame start — first rising edge on any channel.
    while (_sample() == 0) {
        if (millis() - start_ms > (uint32_t)SIGNAL_LOSS_MS) return false;
    }
    uint32_t frame_start = micros();
    if (frame_start_out) *frame_start_out = frame_start;

    // Phase 3: capture pulse widths.
    uint32_t rise_us[NUM_CHANNELS] = {};
    uint16_t completed   = 0;
    uint16_t seen_high   = 0;
    uint16_t prev        = 0;
    const uint16_t ALL   = (uint16_t)((1u << NUM_CHANNELS) - 1u);

    // Record channels already HIGH when we enter the capture loop.
    {
        uint32_t now = micros();
        uint16_t cur = _sample();
        for (uint8_t i = 0; i < NUM_CHANNELS; i++) {
            if (cur & (uint16_t)(1u << i)) {
                rise_us[i]  = now;
                seen_high  |= (uint16_t)(1u << i);
            }
        }
        prev = cur;
    }

    while (completed != ALL) {
        if (micros() - frame_start > pulse_max_us + 500UL)
            return false;   // timeout — frame likely interrupted (e.g. Serial print)

        uint32_t now = micros();
        uint16_t cur = _sample();
        uint16_t chg = cur ^ prev;

        for (uint8_t i = 0; i < NUM_CHANNELS; i++) {
            uint16_t bit = (uint16_t)(1u << i);
            if (!(chg & bit)) continue;
            if (cur & bit) {             // rising edge
                rise_us[i]  = now;
                seen_high  |= bit;
            } else if (seen_high & bit) { // falling edge (only after a seen rise)
                uint32_t w = now - rise_us[i];
                if (w < pulse_min_us || w > pulse_max_us)
                    return false;        // out-of-range pulse — discard frame
                frame_out[i] = (uint16_t)w;
                completed   |= bit;
            }
        }
        prev = cur;
    }

    return true;
}

bool poll_frame(uint16_t *frame_out) {
    return _poll_frame_inner(frame_out, nullptr,
                             _gap_threshold_us,
                             (uint32_t)CHANNEL_MIN_US,
                             (uint32_t)CHANNEL_MAX_US);
}

// Wide-window capture used during calibration.  Accepts a much shorter gap
// (300 µs — high-rate receivers) and very loose pulse range (300–3000 µs)
// so we can detect the receiver's actual timing rather than assuming it.
static bool _capture_wide(uint16_t *frame_out, uint32_t *frame_start_out) {
    return _poll_frame_inner(frame_out, frame_start_out,
                             300UL, 300UL, 3000UL);
}

bool pwm_calibrate(PwmTiming *timing_out) {
    // Axis channels (1, 2, 5, 6) — used to learn the stick range.
    static const uint8_t AXIS_CH_IDX[] = {0, 1, 4, 5};
    const uint8_t N_AXIS_CH = sizeof(AXIS_CH_IDX) / sizeof(AXIS_CH_IDX[0]);

    uint16_t axis_min = 0xFFFF;
    uint16_t axis_max = 0;
    uint32_t prev_start = 0;
    uint32_t period_sum = 0;
    uint16_t period_n   = 0;
    uint16_t max_pulse  = 0;

    uint32_t deadline_ms = millis() + 5000UL;
    uint16_t frame[NUM_CHANNELS];
    uint16_t captured = 0;

    while (captured < CALIB_FRAMES) {
        if ((int32_t)(millis() - deadline_ms) > 0) break;

        uint32_t frame_start;
        if (!_capture_wide(frame, &frame_start)) {
            continue;   // timeout/discard — try again
        }

        // Track per-axis-channel range.
        for (uint8_t k = 0; k < N_AXIS_CH; k++) {
            uint16_t v = frame[AXIS_CH_IDX[k]];
            if (v < axis_min) axis_min = v;
            if (v > axis_max) axis_max = v;
        }

        // Track maximum pulse width across all channels (for gap calc).
        for (uint8_t i = 0; i < NUM_CHANNELS; i++) {
            if (frame[i] > max_pulse) max_pulse = frame[i];
        }

        // Inter-frame period from start-to-start.
        if (captured > 0) {
            uint32_t period = frame_start - prev_start;
            if (period > 0 && period < 50000UL) {  // sanity bound
                period_sum += period;
                period_n   += 1;
            }
        }
        prev_start = frame_start;
        captured  += 1;
    }

    if (captured == 0) return false;

    // Derive inter-frame gap threshold from observed period.
    // Gap ≈ period − max_pulse.  Threshold at 60 % of that, min 500 µs.
    if (period_n > 0) {
        uint32_t avg_period = period_sum / period_n;
        uint32_t gap_est    = (avg_period > max_pulse) ? (avg_period - max_pulse) : 0;
        uint32_t threshold  = (gap_est * 6UL) / 10UL;
        if (threshold < 500UL) threshold = 500UL;
        _gap_threshold_us = threshold;
    }

    // Derive axis range.  If sticks weren't moved, fall back to ±500 µs
    // around the observed centre.
    if (axis_max <= axis_min || (axis_max - axis_min) < 100) {
        uint16_t centre = (axis_max + axis_min) / 2;
        if (centre < AXIS_CENTER_US - 200 || centre > AXIS_CENTER_US + 200) {
            // Observed centre is implausible — use config defaults.
            timing_out->axis_min_us    = AXIS_MIN_US;
            timing_out->axis_max_us    = AXIS_MAX_US;
            timing_out->axis_center_us = AXIS_CENTER_US;
        } else {
            timing_out->axis_min_us    = centre - 500;
            timing_out->axis_max_us    = centre + 500;
            timing_out->axis_center_us = centre;
        }
    } else {
        timing_out->axis_min_us    = axis_min;
        timing_out->axis_max_us    = axis_max;
        timing_out->axis_center_us = (uint16_t)(((uint32_t)axis_min + axis_max) / 2);
    }

    return true;
}
