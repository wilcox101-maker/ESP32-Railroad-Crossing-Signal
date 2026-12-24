#pragma once
// Per-build private settings (site name, Wi-Fi passwords) live in src/local_config.h, which is
// not committed. Copy src/local_config.example.h to src/local_config.h and edit it.
#define FW_VERSION "1.0"
// The release build (pio run -e release) leaves local_config.h out, so a published binary
// carries only the defaults below.
#if __has_include("local_config.h") && !defined(NO_LOCAL_CONFIG)
#include "local_config.h"
#endif
#ifndef SITE_NAME
#define SITE_NAME        "Railroad Crossing"   // web page header and tab title
#endif
// ---------------------------------------------------------------------------
// Hardware configuration — ESP32-WROOM-32
// Pins avoid the strapping pins (0, 2, 5, 12, 15) and flash pins (6-11).
// ---------------------------------------------------------------------------

// WS2812B strip: 24 LEDs. 1-12 = left lamp, 13-24 = right lamp.
#define LED_PIN          13
// Each lamp is a ring of 12 LEDs. How each ring is turned, and which way round its LEDs run, is
// set on the web page (Train Conductor Settings, Eye calibration) and saved on the board, because
// it depends on how the rings were mounted. The defaults suit the first build: seen from the front,
// the right ring has LED 1 at 6 o'clock and runs clockwise; the left ring runs anticlockwise from
// 5 o'clock.
#define LED_COUNT        24
#define LEFT_FIRST       0     // index of LED 01
#define LEFT_COUNT       12
#define RIGHT_FIRST      12    // index of LED 13
#define RIGHT_COUNT      12

// NS4168 I2S mono class-D amplifier
#define I2S_BCLK_PIN     26
#define I2S_LRCK_PIN     25
#define I2S_DOUT_PIN     22
// NS4168 CTRL pin: LOW = shutdown, ~3.3 V = left channel. The firmware sends the
// same signal on both channels, so channel select does not matter.
// Driving CTRL from a GPIO lets the firmware cut idle hiss. If your module
// straps CTRL itself, set this to -1.
#define AMP_CTRL_PIN     -1    // this module (5-pin G/V/BCL/LRC/DIN) straps CTRL on-board

// Optional external trigger (track detector, switch, relay contact).
// Active LOW, internal pull-up. Set to -1 to disable (nothing is wired to it on this build).
#define TRIGGER_PIN      -1

// Optional push buttons. This build has none: the SNES controller does it all, so both are -1 (off).
// To add them, set 33 and 27 and wire each GPIO to GND (active LOW, internal pull-up).
// GPIO27 and GPIO33 are general I/O with internal pull-ups; they are not strapping pins
// (0, 2, 5, 12, 15) and not the input-only pins 34-39, which have no internal pull-ups
// (ESP-IDF GPIO reference).
#define BUTTON_POWER_PIN    -1   // Button1: toggle the crossing on/off
#define BUTTON_PATTERN_PIN  -1   // Button2: cycle to the next country signal (preset)
#define BUTTON_DEBOUNCE_MS  30   // input must hold steady this long to count (same as trigger)
#define BUTTON_LONG_MS    3000   // hold Button2 this long to go back to signal #1

// Original SNES controller (an NES one works too), hardwired: 5 wires, powered from 3.3 V so its data line is safe for
// the ESP32. Nothing happens if no controller is connected. Set PAD_CLOCK_PIN to -1 to disable.
// To match wires soldered the other way round, set these in local_config.h instead.
#ifndef PAD_CLOCK_PIN
#define PAD_CLOCK_PIN      18
#endif
#ifndef PAD_LATCH_PIN
#define PAD_LATCH_PIN      19
#endif
#ifndef PAD_DATA_PIN
#define PAD_DATA_PIN       21   // internal pull-up: reads "no buttons" when unplugged
#endif

// Power budget (5 V supply). LED current is estimated every frame and the whole strip is
// scaled down if it would exceed LED_BUDGET_MA. For a 5 V 2 A brick:
//   2000 mA * 0.9 derating = 1800 mA, minus ESP32 Wi-Fi peaks (~350 mA) and
//   the NS4168 into 4 ohm (~600 mA peak) -> 850 mA left for the LEDs.
#define LED_MA_PER_CHANNEL 20.0f   // WS2812B at full duty, per colour channel
#define LED_IDLE_MA         1.0f   // per LED, even when dark
#define LED_BUDGET_MA     850.0f

// Audio
#define AUDIO_SAMPLE_RATE 32000   // the NS4168 accepts 8-96 kHz

// Speaker protection. The NS4168 is bridge-tied: at full scale a sine gives
// P = VDD^2 / (2 * R) = 5^2 / (2 * 4) = 3.1 W into 4 ohm, and a clipped (square) signal
// approaches VDD^2 / R = 6.25 W. A look-ahead peak limiter (audio_core.h) holds output at or below
// this fraction of full scale, so it never clips:
//   peak sine power = 3.125 W * ceiling^2 -> 0.89 gives ~2.5 W, inside a 3 W / 4 ohm speaker.
// Recompute for other speakers: ceiling = sqrt(P_speaker_W * 2 * R_ohm) / VDD.
#define SPEAKER_OHMS      4.0f
#define SPEAKER_WATTS     3.0f
#define AMP_VDD_VOLTS     5.0f
#define OUTPUT_CEILING    0.89f

// ---------------------------------------------------------------------------
// Wi-Fi
// Wi-Fi manager (wifi_manager.h), like WLED: the crossing joins the home Wi-Fi saved on the web
// page, and starts its own access point whenever it isn't on that network.
// ---------------------------------------------------------------------------
// The crossing's own Wi-Fi. Name and password are printed in the docs and the kids' manual so
// anyone can join; change them in local_config.h if you want a private one. WPA2 needs a
// password of 8 to 63 characters, and the ESP32 will not start the network with a shorter one.
#ifndef AP_SSID
#define AP_SSID          "RR_Crossing"
#endif
#ifndef AP_PASSWORD
#define AP_PASSWORD      "RR123456"
#endif
static_assert(sizeof(AP_PASSWORD) - 1 >= 8 && sizeof(AP_PASSWORD) - 1 <= 63, "AP_PASSWORD must be 8-63 characters (WPA2)");
// Updates over Wi-Fi (OTA): PlatformIO's espota upload and the web page's firmware card both ask
// for this password. Set your own in local_config.h for a private one.
#ifndef OTA_PASSWORD
#define OTA_PASSWORD     AP_PASSWORD
#endif
// Optional home Wi-Fi to try on the very first start (normally set on the web page instead,
// see wifi_manager.h).
#ifndef STA_SSID
#define STA_SSID         ""
#endif
#ifndef STA_PASSWORD
#define STA_PASSWORD     ""
#endif
#define MDNS_NAME        "crossing"       // http://crossing.local when on STA
