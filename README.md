# Railroad Crossing — ESP32-WROOM-32

Crossing flasher on a 24-LED WS2812B strip (LED 1–12 = left lamp, 13–24 = right lamp) with a
synthesised crossing bell played through an NS4168 I2S amplifier, controlled from a built-in web UI.

Toolchain: PlatformIO, `espressif32@6.9.0` (Arduino-ESP32 2.0.17 / ESP-IDF 4.4), Adafruit NeoPixel 1.12.x.
Uses the legacy `driver/i2s.h` API — still builds on Arduino core 3.x with a deprecation warning.

## Photos
| | |
|---|---|
| ![Crossbuck mast build](docs/photos/06-crossbuck-mast-build.jpg) Crossbuck mast: two 12-LED ring lamps; round yellow advance sign on the second post | ![Bench test](docs/photos/05-bench-test-setup.jpg) Bench test: ESP32 board, strip, amp, 4 Ω speaker |
| ![ESP32 board](docs/photos/03-esp32-expansion-board.jpg) ESP32-WROOM-32D on the G/V/S expansion board (COM8) | ![NS4168 amp](docs/photos/01-ns4168-amp-board.jpg) NS4168 amp board: G / V / BCL / LRC / DIN; CTRL tied on the board |
| ![Strip input](docs/photos/02-strip-input-pads.jpg) Strip input end: GND / Din / +5V | ![Strip wiring](docs/photos/04-strip-wiring-lever-connectors.jpg) White/grey = GND, green (330 Ω inline) = Din, red = +5V; lever connectors |

### Web UI (phone width)
| | | |
|---|---|---|
| ![Full page](docs/photos/ui-1_idle_full.png) | ![Active](docs/photos/ui-2_active_alternating.png) | ![Presets](docs/photos/ui-5_presets_belgium_idle_white.png) |
| ![Wig-wag](docs/photos/ui-3_wigwag_sweep.png) | ![UK amber](docs/photos/ui-4_uk_amber.png) | |

## Wiring

| Function            | ESP32 GPIO | Notes |
|---------------------|-----------:|-------|
| WS2812B DIN         | 13 | 330 Ω series resistor; a 74AHCT125 level shifter to 5 V is recommended |
| NS4168 BCLK         | 26 | |
| NS4168 LRCLK        | 25 | |
| NS4168 SDATA        | 22 | |
| NS4168 CTRL         | –  | Strapped on this module (`AMP_CTRL_PIN -1`). To drive it, pick a free GPIO other than 27/33 |
| Trigger input       | –  | Disabled on this build (`TRIGGER_PIN -1`); set a GPIO to use a track detector or relay |
| Button1 (on/off)    | 33 | Momentary, GPIO to GND. Each press toggles the crossing active / clear |
| Button2 (signal)    | 27 | Momentary, GPIO to GND. Tap: while clear, starts the crossing; while active, steps to the next country signal. Hold 3 s: back to signal #1 |

The buttons work with no phone, computer or Wi-Fi: power the board and use them. Settings
persist across power cycles. They use the internal pull-ups, so no resistors are needed;
30 ms debounce, acting on the press.

Button2 steps through the 21 country presets in the order of the web UI's preset list (lights
and bell together), then wraps to the first. "Custom" is skipped. Signal #1 is
"USA / Canada - classic gong"; holding Button2 for 3 s jumps there (and starts the crossing
if it was clear). A tap acts when released, so a hold never also steps the signal. The preset table below groups
countries that share a description, so it has 17 rows for the 21 presets.

Strip power: 5 V supply, 1000 µF across the strip input, and common ground with the ESP32.
Worst case is 24 LEDs at full white, about 1.4 A. In red-only patterns at full brightness it is
around 0.3 A.

## Use

1. `pio run -t upload` (port COM8 is set in `platformio.ini`).
2. Join Wi-Fi `Crossing-XXXX`. The password is `AP_PASSWORD`: set your own in `src/local_config.h`
   (copy `src/local_config.example.h`; that file is not committed). Without it the default is
   `crossing1234`. `SITE_NAME` there sets the web page header.
3. Open http://192.168.4.1/ (or http://crossing.local/ if you set `STA_SSID` to join your LAN).

### Light patterns
Alternating (standard) · alternating with dark gap · unison · alternating double-flash ·
wig-wag sweep · UK sequence (steady amber, then alternating red). Colour, speed (20–120 flashes/min
per lamp; the US MUTCD range is 35–65), brightness and lamp style (LED instant or incandescent fade)
are all adjustable.

### Bell types (all synthesised in real time, no sample files)
- Mechanical gong (classic): a hammer striking a steel dome, with a bright, long ring
- Electronic bell (e-bell): a clean, short electronic "ding"
- Pneumatic classic (heavy gong): a lower, heavier gong with a hammer bounce and uneven cadence
- Electronic chime (tone): a soft, near-pure tone
- Two-tone yodel alarm (UK style): a continuous warble

Selecting a type loads its usual rate. Volume, rate and tune can then be adjusted, and the bell can
be silenced after a set time, as at crossings whose bell stops once the gates are down.

## Country presets
Choose one in the **Country preset** card. Each sets pattern, colour, speed, the white "safe"
lamp, bell voice, rate and timing in one step. Any change you make afterwards switches the
preset to *Custom*. Light behaviour follows published descriptions of each country's
crossings. Bell sounds are synthesised imitations of each type of device, to be adjusted by
ear; they are not recordings.

| Preset | Lights | Bell |
|---|---|---|
| USA / Canada (classic, modern) | Alternating red, 45/min | Mechanical gong or e-bell |
| UK | Steady amber, then alternating red | Two-tone yodel |
| Germany (Blinklicht) | Single flashing red (both lamps together) | Slow bell, striking in time with the flash |
| Germany (Lichtzeichen) | Steady amber, then steady red | Slow bell |
| France, Denmark | Single flashing red | European electronic bell |
| Belgium, Finland, Sweden / Norway | Alternating red; white lamp flashes when clear | Electronic bell / gong; bell stops after 10 s (as when barriers are down) |
| Netherlands | Alternating red | European electronic bell |
| Russia / CIS | Alternating red; moon-white lamp flashes when clear | Trembler bell (continuous rapid ring) |
| Poland, Turkey | Alternating red | Pulsed alarm tone |
| Czech / Slovakia | Alternating red; white lamp when clear | Pulsed alarm tone |
| Hungary | Alternating red; white lamp when clear | Silent |
| Japan | Alternating red | Two-tone electronic "kan-kan" |
| China | Alternating red; steady white lamp when clear | Pulsed alarm tone |
| Australia | Alternating red | Electronic bell |
| New Zealand | Alternating red, 50/min | Bell |
| Thailand | Slow alternating red, 35/min | Bell |
| Indonesia | Alternating red | Siren wail |

The white "safe" lamp uses the centre four LEDs of each lamp (LED 5-8 and 17-20).

## HTTP API
- `GET /api/state`: all settings and the current state as JSON
- `GET /api/bells`: the bell voices and their default rates
- `GET /api/presets`: the country preset names (apply one with `/api/set?preset=N`)
- `POST|GET /api/set?mode=1&pat=0&col=%23ff0a00&fpm=45&btype=1&vol=60…`: any subset of keys
  (`mode` 0 = clear, 1 = active, 2 = lamp test)
- `POST /api/strike`: test the bell

Settings persist in NVS. The active/clear state does not, so the crossing always boots clear.
