#include "pwm_reader.h"
#include "config.h"
#include <avr/interrupt.h>

volatile uint16_t pwm_channels[NUM_CHANNELS];
volatile bool     pwm_updated[NUM_CHANNELS];

// Rising-edge timestamps for each channel (written and read only inside ISRs).
static volatile uint32_t _rise[NUM_CHANNELS];

// Last-seen state of Port B for edge detection in PCINT0_vect.
static volatile uint8_t _last_pinb;

// ── External interrupt helpers ────────────────────────────────────────────

static inline void _on_edge(uint8_t ch, bool high) {
    uint32_t now = micros();
    if (high) {
        _rise[ch] = now;
    } else {
        uint32_t w = now - _rise[ch];
        if (w >= CHANNEL_MIN_US && w <= CHANNEL_MAX_US) {
            pwm_channels[ch] = (uint16_t)w;
            pwm_updated[ch]  = true;
        }
    }
}

// One callback per channel; reads the port register directly for minimal ISR latency.
// Port D: Pin 3 = PD0, Pin 2 = PD1, Pin 0 = PD2, Pin 1 = PD3
// Port E: Pin 7 = PE6
static void _isr_ch0() { _on_edge(0, (PIND >> PD0) & 1); }
static void _isr_ch1() { _on_edge(1, (PIND >> PD1) & 1); }
static void _isr_ch2() { _on_edge(2, (PIND >> PD2) & 1); }
static void _isr_ch3() { _on_edge(3, (PIND >> PD3) & 1); }
static void _isr_ch4() { _on_edge(4, (PINE >> PE6)  & 1); }

// ── PCINT0: handles Pin 8 (PB4/ch5), Pin 9 (PB5/ch6), Pin 10 (PB6/ch7) ──

#define _HANDLE_PCINT(ch_idx, pin_bit) \
    if (chg & (1 << (pin_bit))) { \
        if (cur & (1 << (pin_bit))) { \
            _rise[(ch_idx)] = now; \
        } else { \
            uint32_t _w = now - _rise[(ch_idx)]; \
            if (_w >= CHANNEL_MIN_US && _w <= CHANNEL_MAX_US) { \
                pwm_channels[(ch_idx)] = (uint16_t)_w; \
                pwm_updated[(ch_idx)]  = true; \
            } \
        } \
    }

ISR(PCINT0_vect) {
    uint32_t now = micros();
    uint8_t  cur = PINB;
    uint8_t  chg = cur ^ _last_pinb;
    _last_pinb   = cur;
    _HANDLE_PCINT(5, PB4)   // Pin 8  → ch6
    _HANDLE_PCINT(6, PB5)   // Pin 9  → ch7
    _HANDLE_PCINT(7, PB6)   // Pin 10 → ch8
}

#undef _HANDLE_PCINT

// ── Initialisation ────────────────────────────────────────────────────────

void pwm_reader_init() {
    for (uint8_t i = 0; i < NUM_CHANNELS; i++) {
        pwm_channels[i] = AXIS_CENTER_US;
        pwm_updated[i]  = false;
        _rise[i]        = 0;
    }

    // External interrupt pins (ch1–ch5)
    pinMode(CH1_PIN, INPUT);
    pinMode(CH2_PIN, INPUT);
    pinMode(CH3_PIN, INPUT);
    pinMode(CH4_PIN, INPUT);
    pinMode(CH5_PIN, INPUT);
    attachInterrupt(digitalPinToInterrupt(CH1_PIN), _isr_ch0, CHANGE);
    attachInterrupt(digitalPinToInterrupt(CH2_PIN), _isr_ch1, CHANGE);
    attachInterrupt(digitalPinToInterrupt(CH3_PIN), _isr_ch2, CHANGE);
    attachInterrupt(digitalPinToInterrupt(CH4_PIN), _isr_ch3, CHANGE);
    attachInterrupt(digitalPinToInterrupt(CH5_PIN), _isr_ch4, CHANGE);

    // PCINT0 pins (ch6–ch8) — manual setup; attachInterrupt() does not
    // support these pins on ATmega32U4.
    pinMode(CH6_PIN, INPUT);
    pinMode(CH7_PIN, INPUT);
    pinMode(CH8_PIN, INPUT);
    _last_pinb = PINB;
    PCICR  |= (1 << PCIE0);
    PCMSK0 |= (1 << PCINT4) | (1 << PCINT5) | (1 << PCINT6);
}
