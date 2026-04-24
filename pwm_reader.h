#pragma once
#include <Arduino.h>
#include "config.h"

// Per-channel pulse widths in µs, written by ISRs, read by the main loop.
// Initialised to AXIS_CENTER_US; valid after the first pulse on each pin.
extern volatile uint16_t pwm_channels[NUM_CHANNELS];

// Set to true by the ISR when a new pulse width is stored.
// The main loop clears this flag after copying the value.
extern volatile bool pwm_updated[NUM_CHANNELS];

// Attach all interrupts and initialise state.  Call once from setup().
void pwm_reader_init();
