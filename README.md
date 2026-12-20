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
| ![Kid page](docs/photos/ui-1_idle_full.png) | ![Steam coming](docs/photos/ui-2_steam_coming.png) | ![Wave at the caboose](docs/photos/ui-3_wave_caboose.png) |
| ![Grown-up settings](docs/photos/ui-4_grownup_settings.png) | | |
## Wiring

| Function            | ESP32 GPIO | Notes |
|---------------------|-----------:|-------|
| WS2812B DIN         | 13 | 330 Ω series resistor; a 74AHCT125 level shifter to 5 V is recommended |
| NS4168 BCLK         | 26 | |
| NS4168 LRCLK        | 25 | |
| NS4168 SDATA        | 22 | |
| NS4168 CTRL         | –  | Strapped on this module (`AMP_CTRL_PIN -1`). To drive it, pick a free GPIO other than 27/33 |
| Trigger input       | –  | Disabled on this build (`TRIGGER_PIN -1`); set a GPIO to use a track detector or relay |
| Button1 (on/off)    | 33 | Momentary, GPIO to GND. Tap: crossing on / off. Hold 3 s: a train comes by |
| Button2 (signal)    | 27 | Momentary, GPIO to GND. Tap: while clear, starts the crossing; while active, steps to the next country signal. Hold 3 s: back to signal #1 |

The buttons work with no phone, computer or Wi-Fi: power the board and use them. Settings
persist across power cycles. They use the internal pull-ups, so no resistors are needed;
30 ms debounce. Taps act on release, so a 3 s hold never also counts as a tap.

Button2 steps through the presets (10 countries plus the classic wig-wag) in the order of the web UI's preset list (lights
and bell together), then wraps to the first. "Custom" is skipped. Signal #1 is
"USA / Canada - classic gong"; holding Button2 for 3 s jumps there (and starts the crossing
if it was clear). A tap acts when released, so a hold never also steps the signal.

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
Five voices are fitted to recordings of real crossings (pitch, overtones, ring time and strike
rate): the US mechanical gong, the US e-bell (Safetran), Japan's two-tone kan-kan, the French
electronic bell and the German Wecker. See [docs/bell-measurements.md](docs/bell-measurements.md)
for the recordings, method and numbers. The others (pneumatic heavy gong, electronic chime,
UK yodel, Russian trembler, Polish pulsed tone, siren) are still stylised, because no clean
recording of them was found.

### Trains (the page a child uses)
The top of the web page is made for a young child: big **ON / OFF**, a banner that says what
is happening ("The steam train is coming!", "Wave at the caboose!"), a **Pick a train!** grid
a **Pick a crossing!** grid (country flags; a tap switches the crossing's lights and bell to that country and turns it on) and **Make a sound!** buttons. Everything else is under **Grown-up settings**.

**Pick a train!** Each plays a whole "train comes by" scene: the crossing comes on, the train
approaches with its horn or bell rising in pitch and volume (Doppler), passes over the rail
joint with wheel clicks and rumble, and leaves; then the crossing clears.

| Train | Speed | Sounds |
|---|---|---|
| Freight | 40 mph | K5LA horn crossing call, engine bell, 2 diesels + 10 cars + caboose, slack clanks |
| Steam | 30 mph | three-chime whistle, engine bell, chuffs (4 per wheel turn) |
| Passenger | 79 mph | Nathan P3 horn, engine bell, quick whoosh |
| Bullet | 270 km/h | no horn: rising whine and a rush of air, 16 cars |
| Europe | 120 km/h | two-tone horn (high/low), electric motor hum |
| Trolley | 15 mph | "clang-clang" gong, wheels squealing on the curve |

**Make a sound!** Horn, whistle, engine bell, crossing bell, and **All aboard!**: a spoken
"All aboard!" (a small formant speech synthesiser, no recording stored) followed by the
conductor's whistle.

**OFF stops everything**: the crossing, any train, horns, whistles, bells and the voice fade
out within 30 ms, and the auto-demo wait starts over.

**No phone needed:** hold Button1 for 3 s and a train comes by; each hold plays the next type.
The **auto demo** (grown-up settings) sends a random train every ~2-60 minutes while idle.

**Grown-up settings** also has the 7 rule-book **horn signals**, playable on four horns
(diesel K5LA, steam whistle, passenger P3, European two-tone):

| Signal | Sounds | Rule (CROR 14 / GCOR) |
|---|---|---|
| Grade crossing | long long short long | 14 (l) |
| Proceed, releasing brakes | long long | 14 (b) |
| Backing up | short short short | 14 (h) |
| Acknowledge | short short | 14 (g) |
| Approaching station | short | 14 (m) |
| Curve or station ahead | long short | 14 (q) |
| Warning, people or animals | series of shorts | 14 (p) |

Source: the horn signal table in [Wikipedia "Train horn"](https://en.wikipedia.org/wiki/Train_horn).
Sources for speeds, horns and sounds, and which values are choices:
[docs/bell-measurements.md](docs/bell-measurements.md). All train sounds use the bell volume.
### Classic wig-wag
The extra preset **USA 1920s-50s wig-wag** imitates the "Magnetic Flagman": one red lamp on a
swinging target, with a gong struck at each swing (Wikipedia
["Wigwag (railroad)"](https://en.wikipedia.org/wiki/Wigwag_(railroad))). The sweep pattern
swings the lit spot from end to end, and with bell sync on, the gong strikes at each end.
No published swing rate was found; 30 swings a minute each way is a choice.

Selecting a type loads its usual rate. Volume, rate and tune can then be adjusted, and the bell can
be silenced after a set time, as at crossings whose bell stops once the gates are down.

## Country presets
Choose one in the **Country preset** card. Each sets pattern, colour, speed, the white "safe"
lamp, bell voice, rate and timing in one step. Any change you make afterwards switches the
preset to *Custom*. Light behaviour follows published descriptions of each country's
crossings. Bell sounds are synthesised imitations of each type of device, to be adjusted by
ear; they are not recordings.

The 10 presets cover the systems with the most level crossings, ordered by crossing count:

| # | Preset | Lights | Bell | Level crossings (approx.) |
|---|---|---|---|---|
| 1 | USA / Canada - classic gong | Alternating red, 45/min | Mechanical gong | US ~210,000 (FRA/BTS 2015); Canada ~23,000 public + private (Transport Canada) |
| 2 | USA / Canada - modern e-bell | Alternating red, 45/min | Electronic bell | (as above) |
| 3 | Japan | Alternating red | Two-tone electronic "kan-kan" | ~33,000 (MIC, FY2019) |
| 4 | Australia | Alternating red | Electronic bell | 20,000+ (national strategy, 2022) |
| 5 | France | Single flashing red | European electronic bell | ~14,000 (Eurostat 2024) |
| 6 | Germany - Blinklicht | Single flashing red (both lamps together) | Slow bell, striking in time with the flash | ~13,000 (Eurostat 2024) |
| 7 | Germany - Lichtzeichen | Steady amber, then steady red | Slow bell | (as above) |
| 8 | Poland | Alternating red | Pulsed alarm tone | ~12,000 (Eurostat 2024) |
| 9 | UK | Steady amber, then alternating red | Two-tone yodel | ~6,000, of which ~1,500 public road (ORR) |
| 10 | Russia / CIS | Alternating red; moon-white lamp flashes when clear | Trembler bell | Large network; no current published total found |

Sources: [FRA crossing overview](https://railroads.fra.dot.gov/program-areas/highway-rail-grade-crossing/highway-rail-grade-crossings-overview),
[BTS Table 2-12](https://www.bts.gov/archive/publications/state_transportation_statistics/state_transportation_statistics_2015/chapter-2/table2_12),
[Transport Canada](https://tc.canada.ca/en/rail-transportation/grade-crossings/grade-crossings-regulations-what-you-need-know),
[MIC (Japan)](https://www.soumu.go.jp/main_content/000779942.pdf),
[Eurostat](https://ec.europa.eu/eurostat/statistics-explained/index.php?title=Characteristics_of_the_railway_network_in_Europe),
[Level crossings in the UK](https://en.wikipedia.org/wiki/Level_crossings_in_the_United_Kingdom),
[Level crossings by country](https://en.wikipedia.org/wiki/Level_crossings_by_country).
All the bell voices stay selectable in the Bell card, including ones no preset uses.

The white "safe" lamp uses the centre four LEDs of each lamp (LED 5-8 and 17-20).

## HTTP API
- `GET /api/state`: all settings and the current state as JSON
- `GET /api/bells`: the bell voices and their default rates
- `GET /api/presets`: the country preset names (apply one with `/api/set?preset=N`)
- `POST|GET /api/set?mode=1&pat=0&col=%23ff0a00&fpm=45&btype=1&vol=60…`: any subset of keys
  (`mode` 0 = clear, 1 = active, 2 = lamp test)
- `POST /api/strike`: test the bell
- `POST /api/horn?type=0-3&call=N`: diesel K5LA (0), steam whistle (1), passenger P3 (2) or European two-tone (3) playing horn signal N (see `GET /api/horncalls`)
- `POST /api/scene?type=N` (`?stop=1` to stop): train N comes by (`GET /api/trains` lists them)
- `POST /api/allaboard`: the conductor's whistle
- `POST /api/locobell`: ring the engine bell for 8 s
- `demo=N` in `/api/set`: auto demo every ~N minutes (0 = off)
- `POST /api/reset`: put every setting back to the defaults (preset 1) and clear the crossing; Wi-Fi settings are compiled in and unchanged

Settings persist in NVS. The active/clear state does not, so the crossing always boots clear.
