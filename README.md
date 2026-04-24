# pwm2hid_arduino

Arduino firmware that reads individual PWM channel outputs from an RC receiver and presents the board as a USB HID joystick — no PC software, no audio interface, no Linux required.

Each receiver channel output is wired to a dedicated interrupt-capable pin. The firmware measures servo PWM pulse widths (1100–1900 µs) and reports them as USB joystick axes and buttons at ~50 Hz.

Works on **Arduino Leonardo** and **Arduino Pro Micro** (ATmega32U4), the only common Arduino-class boards with native USB HID support.

Default channel map matches the **Absima CR10P / Dumbo RC DDF-350** transmitter and its receiver (**Absima R10WP**, identical to the **DumboRC P10F(G)**). Mapping is easy to change in `channel_map.cpp`.

Related projects:
- [ppm2hid_arduino](https://github.com/jardiacaj/ppm2hid_arduino) — same board, reads a single PPM sum-signal wire instead of individual channel outputs
- [ppm2hid](https://github.com/jardiacaj/ppm2hid) — Python/Linux equivalent that reads PPM via an audio Line In jack

---

## Comparison: PWM vs PPM input

| | **pwm2hid_arduino** (this project) | **ppm2hid_arduino** |
|--|--|--|
| Wires to receiver | 1 wire per channel (8 wires) | 1 PPM wire total |
| Receiver requirement | Any receiver with per-channel servo outputs | Receiver with PPM sum-signal output |
| PPM mode activation | Not needed | Required (e.g. bind button × 3 on R10WP) |
| Channel count | Fixed by wiring | Auto-detected at startup |
| Timing resolution | ~4 µs (`micros()`) → ~200 steps | ~4 µs → ~200 steps |

---

## Hardware requirements

- Arduino Leonardo or Pro Micro (ATmega32U4)
- RC receiver with per-channel servo PWM outputs
- 3-wire connection per channel: signal, GND (shared), optional VCC

## Wiring

```
RC Receiver    Arduino Leonardo / Pro Micro
───────────────────────────────────────────────────────────
Ch1 Signal  ── Pin 3   (INT0 / PD0)
Ch2 Signal  ── Pin 2   (INT1 / PD1)
Ch3 Signal  ── Pin 0   (INT2 / PD2)  *
Ch4 Signal  ── Pin 1   (INT3 / PD3)  *
Ch5 Signal  ── Pin 7   (INT6 / PE6)
Ch6 Signal  ── Pin 8   (PCINT4 / PB4)
Ch7 Signal  ── Pin 9   (PCINT5 / PB5)
Ch8 Signal  ── Pin 10  (PCINT6 / PB6)
GND         ── GND
VCC (opt.)  ── 5V pin  (see Power section below)
```

\* Pins 0 and 1 are the hardware UART RX/TX lines, but are available as GPIO on Leonardo because `Serial` uses USB CDC. Do not use them if you also need hardware `Serial1`.

All 8 channels share GND with the Arduino.

**3.3 V receivers:** The ATmega32U4 digital input threshold is ~1.5 V; 3.3 V signals are detected reliably without level shifting.

**Noise reduction (optional):** Add a 100 nF capacitor between each signal pin and GND, close to the connector.

**Unused channels:** Leave unconfigured pins unconnected or connected to GND. A floating interrupt pin may generate spurious events; see `CHANNEL_MIN_US` / `CHANNEL_MAX_US` in `config.h` — out-of-range pulses are discarded.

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

## Configuration (`config.h`)

| Define | Default | Description |
|--------|---------|-------------|
| `CH1_PIN` … `CH8_PIN` | 3,2,0,1,7,8,9,10 | Interrupt-capable input pins |
| `NUM_CHANNELS` | `8` | Number of channels wired |
| `CHANNEL_MIN_US` | `500` | Shortest accepted pulse width |
| `CHANNEL_MAX_US` | `2100` | Longest accepted pulse width |
| `AXIS_MIN_US` | `1100` | Axis minimum value (µs) |
| `AXIS_MAX_US` | `1900` | Axis maximum value (µs) |
| `AXIS_CENTER_US` | `1500` | Axis neutral/centre value |
| `AXIS_DEADBAND_US` | `0` | Suppress axis updates within ±N µs of last value |
| `BUTTON_THRESHOLD_US` | `1500` | PPM value above which a button is pressed |
| `BUTTON_HYSTERESIS_US` | `21` | Hysteresis around button threshold |
| `MIN_EMIT_INTERVAL_MS` | `5` | Minimum ms between HID reports (max rate: 200 Hz) |
| `MAX_EMIT_INTERVAL_MS` | `50` | Fallback emit interval when not all channels update (min rate: 20 Hz) |
| `SIGNAL_LOSS_MS` | `500` | ms without pulses before joystick resets to neutral |
| `SERIAL_DEBUG` | `1` | Print decoded channels to Serial Monitor (set `0` for production) |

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

To change the mapping, edit `channel_map.cpp` → `emit_channels()`.

---

## Verification

**Serial Monitor:** With `SERIAL_DEBUG 1`, open the Serial Monitor at 115200 baud. You should see:

```
pwm2hid_arduino starting
Waiting for RC signal...
RC signal acquired
ch: 1500 1500 1500 1500 1500 1500 1500 1500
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
| "Waiting for RC signal..." never advances | Wrong pins, no signal, or receiver not outputting PWM | Check wiring; verify receiver is bound and powered |
| Single channel stuck at center | That pin is not connected or wrong wire | Check individual pin wiring |
| Axes jitter at neutral | PWM noise or floating pin | Add bypass caps; increase `AXIS_DEADBAND_US` |
| Device not recognised as joystick | Wrong board | Must be Leonardo or Pro Micro (ATmega32U4) |
| Channels 3–4 pins conflict with Serial1 | Using hardware UART | Move ch3/ch4 to different interrupt pins (e.g. pin 6 with PCINT) or disable `Serial1` |

---

## License

MIT — see [LICENSE](LICENSE).
