# pwm2hid_arduino

Arduino firmware that reads individual PWM channel outputs from an RC receiver and presents the board as a USB HID joystick — no PC software, no audio interface, no Linux required.

Each receiver channel output is wired to a dedicated GPIO pin. The firmware polls all pins in a tight loop, measures servo PWM pulse widths, auto-detects the receiver's actual timing at startup, and reports the channels as USB joystick axes and buttons synchronised to the receiver's frame rate.

Works on **Arduino Leonardo** and **Arduino Pro Micro** (ATmega32U4), the only common Arduino-class boards with native USB HID support.

Default channel map matches the **Absima CR10P / Dumbo RC DDF-350** transmitter and its receiver (**Absima R10WP**, identical to the **DumboRC P10F(G)**). Mapping is easy to change in `channel_map.cpp`.

Related projects:
- [ppm2hid_arduino](https://github.com/jardiacaj/ppm2hid_arduino) — same board, reads a single PPM sum-signal wire instead of individual channel outputs
- [ppm2hid](https://github.com/jardiacaj/ppm2hid) — Python/Linux equivalent that reads PPM via an audio Line In jack

---

## Comparison: PWM vs PPM input

| | **pwm2hid_arduino** (this project) | **ppm2hid_arduino** |
|--|--|--|
| Wires to receiver | 1 wire per channel (up to 10) | 1 PPM wire total |
| Receiver requirement | Any receiver with per-channel servo outputs | Receiver with PPM sum-signal output |
| PPM mode activation | Not needed | Required (e.g. bind button × 3 on R10WP) |
| Channel count | Fixed by wiring (NUM_CHANNELS) | Auto-detected at startup |
| Pin requirement | Any digital pin (polling) | Interrupt-capable pin only |
| Timing resolution | ~4 µs (`micros()`) → ~200 steps | ~4 µs → ~200 steps |

---

## Hardware requirements

- Arduino Leonardo or Pro Micro (ATmega32U4)
- RC receiver with per-channel servo PWM outputs
- 3-wire connection per channel: signal, GND (shared), optional VCC

## Wiring

Channels map sequentially to Arduino pins 2–11:

```
RC Receiver    Arduino Leonardo / Pro Micro
───────────────────────────────────────────────────────────
Ch1  Signal ── Pin 2
Ch2  Signal ── Pin 3
Ch3  Signal ── Pin 4
Ch4  Signal ── Pin 5
Ch5  Signal ── Pin 6
Ch6  Signal ── Pin 7
Ch7  Signal ── Pin 8
Ch8  Signal ── Pin 9
Ch9  Signal ── Pin 10
Ch10 Signal ── Pin 11
GND         ── GND
VCC (opt.)  ── 5V pin   (see Power section below)
```

All channels share GND with the Arduino. Polling is used (no interrupts), so any digital pin works — pins 2–11 are chosen for sequential, easy wiring.

**3.3 V receivers:** The ATmega32U4 digital input threshold is ~1.5 V; 3.3 V signals are detected reliably without level shifting.

**Noise reduction (optional):** Add a 100 nF capacitor between each signal pin and GND, close to the connector.

**Fewer than 10 channels:** Reduce `NUM_CHANNELS` in `config.h` and connect only the channels you use, starting from Ch1/Pin 2.

## Power

**Powering the receiver from the Arduino 5V pin:** The 5V pin is the USB bus supply through a polyfuse (~500 mA total budget; the board itself draws 50–100 mA). This leaves ~400 mA for the receiver — sufficient for any standard receiver that does not drive servos directly.

Do **not** use a GPIO pin for receiver power; GPIO pins are limited to 40 mA and will be damaged by receiver current draw.

If the receiver also powers servos, use a separate BEC or battery pack and share only GND with the Arduino.

---

## Software requirements

- **Arduino IDE** 1.8+ or 2.x, **or** `arduino-cli` 0.35+
- **Board support:** Arduino AVR Boards (built-in)
- **Library:** [ArduinoJoystickLibrary](https://github.com/MHeironimus/ArduinoJoystickLibrary) by Matthew Heironimus

---

## Installation

### Arduino IDE

1. Clone or download this repository.
2. Open `pwm2hid_arduino/pwm2hid_arduino.ino` in the Arduino IDE.
3. Install the library: **Tools → Manage Libraries** → search `Joystick by Matthew Heironimus` → Install.
4. Select the board under **Tools → Board** (*Arduino Leonardo* or *SparkFun Pro Micro*) and the correct port.
5. Click **Upload**.

### arduino-cli

```bash
# One-time setup
arduino-cli core update-index
arduino-cli core install arduino:avr
arduino-cli lib install "Joystick"

# Install arduino-cli itself if needed (Linux):
curl -fsSL https://raw.githubusercontent.com/arduino/arduino-cli/master/install.sh | sh
# Then move the binary to a directory on your PATH, e.g.:
# mv bin/arduino-cli ~/.local/bin/

# Clone and compile
git clone https://github.com/jardiacaj/pwm2hid_arduino
arduino-cli compile --fqbn arduino:avr:leonardo pwm2hid_arduino

# Find your port
arduino-cli board list

# Upload (replace /dev/ttyACM0 with your port)
arduino-cli upload --fqbn arduino:avr:leonardo --port /dev/ttyACM0 pwm2hid_arduino
```

For Arduino Pro Micro substitute `arduino:avr:leonardo` with `SparkFun:avr:promicro` (requires [SparkFun board support](https://github.com/sparkfun/Arduino_Boards)).

---

## Startup calibration

When the firmware starts it observes `CALIB_FRAMES` (default 50) frames from the receiver to learn:

- **Frame rate / inter-frame gap** — adapts to receivers running anywhere from ~50 Hz to >200 Hz.
- **Axis range** — observes the actual stick travel and uses it as the HID axis range.

**Move the sticks to their full extent during calibration** (the first ~1 second after powering up, while the firmware prints `Calibrating...`). If the sticks are not moved, the firmware falls back to ±500 µs around the observed centre, or to `AXIS_MIN_US` / `AXIS_MAX_US` from `config.h` if no signal arrives within 5 seconds.

After calibration the firmware enters its main loop and synchronises one HID report per receiver frame.

---

## Configuration (`config.h`)

| Define | Default | Description |
|--------|---------|-------------|
| `CH1_PIN` … `CH10_PIN` | 2 … 11 | Sequential digital input pins |
| `NUM_CHANNELS` | `10` | Number of channels wired |
| `CHANNEL_MIN_US` | `400` | Shortest accepted pulse width |
| `CHANNEL_MAX_US` | `2600` | Longest accepted pulse width |
| `AXIS_MIN_US` | `1100` | Fallback axis minimum (used if calibration fails) |
| `AXIS_MAX_US` | `1900` | Fallback axis maximum (used if calibration fails) |
| `AXIS_CENTER_US` | `1500` | Fallback axis centre |
| `FRAME_GAP_MIN_US` | `2000` | Fallback inter-frame gap (overridden by calibration) |
| `CALIB_FRAMES` | `50` | Frames observed during startup calibration |
| `AXIS_DEADZONE_PCT` | `0` | Central deadzone — values within ±N % of the centre (relative to half the calibrated axis range) snap to centre |
| `BUTTON_THRESHOLD_US` | `1500` | Pulse width above which a button is pressed |
| `BUTTON_HYSTERESIS_US` | `21` | Hysteresis around button threshold |
| `SIGNAL_LOSS_MS` | `500` | ms without a valid frame before joystick resets to neutral |
| `SERIAL_DEBUG` | `1` | Print decoded channels to Serial Monitor (set `0` for production) |
| `SERIAL_BAUD` | `115200` | Serial baud rate |

---

## Default channel map (Absima CR10P)

| Channel | Transmitter control | Type | HID axis / button | Xbox 360 equivalent | Inverted |
|---------|-------------------|------|-------------------|---------------------|----------|
| 1 | Steering wheel | Axis | X | Left stick X | No |
| 2 | Throttle trigger | Axis | Y | Left stick Y | No |
| 3 | Momentary switch | Button | Button 0 | A | — |
| 4 | Momentary switch | Button | Button 1 | B | — |
| 5 | Aux proportional | Axis | Rx | Right stick X | No |
| 6 | Aux proportional | Axis | Ry | Right stick Y | No |
| 7 | 3-pos switch (low) | Button | Button 2 (>1300 µs) | LB | — |
| 7 | 3-pos switch (high) | Button | Button 3 (>1700 µs) | RB | — |
| 8 | Momentary switch | Button | Button 4 | X | — |
| 9 | Momentary switch | Button | Button 5 | Y | — |
| 10 | Momentary switch | Button | Button 6 | Back | — |

To change the mapping, edit `channel_map.cpp` → `emit_channels()`.

---

## Verification

**Serial Monitor:** With `SERIAL_DEBUG 1`, open the Serial Monitor at 115200 baud. You should see:

```
pwm2hid_arduino starting
Calibrating — move sticks to full extent now...
Calibrated: axis 1080 .. 1920 (centre 1500)
RC signal acquired
ch: 1500 1500 1500 1500 1500 1500 1500 1500 1500 1500
```

Moving sticks should change the corresponding values.

**Linux:**

```bash
# List joystick devices
ls /dev/input/js*

# Read raw joystick events (move sticks to see axis/button output)
jstest /dev/input/js0

# Full evdev event stream
evtest /dev/input/event<N>
```

**Windows / macOS:** The device appears in **Game Controllers** / **Joystick** system settings.

---

## Troubleshooting

| Symptom | Likely cause | Fix |
|---------|-------------|-----|
| "Calibration failed" | No PWM signal on Ch1 | Check wiring; verify receiver is bound and powered |
| Single channel stuck at centre | That pin is not connected or wrong wire | Check individual pin wiring |
| Axis range feels wrong / asymmetric | Sticks weren't moved during calibration | Power-cycle and move sticks fully during the calibration message |
| Axes jitter at neutral | PWM noise on the wire | Add bypass caps; increase `AXIS_DEADZONE_PCT` (e.g. `2` = ±2 % around centre) |
| Device not recognised as joystick | Wrong board | Must be Leonardo or Pro Micro (ATmega32U4) |

---

## License

MIT — see [LICENSE](LICENSE).
