#pragma once
// ---------------------------------------------------------------------------
// Hardware configuration — ESP32-WROOM-32
// Pins avoid the strapping pins (0, 2, 5, 12, 15) and flash pins (6-11).
// ---------------------------------------------------------------------------

// WS2812B strip: 24 LEDs. 1-12 = left lamp, 13-24 = right lamp.
#define LED_PIN          13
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
// Active LOW, internal pull-up. Set to -1 to disable.
#define TRIGGER_PIN      32

// Power budget (5 V supply). LED current is estimated every frame and the whole strip is
// scaled down if it would exceed LED_BUDGET_MA. For a 5 V 2 A brick:
//   2000 mA * 0.9 derating = 1800 mA, minus ESP32 Wi-Fi peaks (~350 mA) and
//   the NS4168 into 4 ohm (~600 mA peak) -> 850 mA left for the LEDs.
#define LED_MA_PER_CHANNEL 20.0f   // WS2812B at full duty, per colour channel
#define LED_IDLE_MA         1.0f   // per LED, even when dark
#define LED_BUDGET_MA     850.0f

// Audio
#define AUDIO_SAMPLE_RATE 22050

// Speaker protection. The NS4168 is bridge-tied: at full scale a sine gives
// P = VDD^2 / (2 * R) = 5^2 / (2 * 4) = 3.1 W into 4 ohm, and a clipped (square) signal
// approaches VDD^2 / R = 6.25 W. A look-ahead-free peak limiter holds output at or below
// this fraction of full scale, so it never clips:
//   peak sine power = 3.125 W * ceiling^2 -> 0.89 gives ~2.5 W, inside a 3 W / 4 ohm speaker.
// Recompute for other speakers: ceiling = sqrt(P_speaker_W * 2 * R_ohm) / VDD.
#define SPEAKER_OHMS      4.0f
#define SPEAKER_WATTS     3.0f
#define AMP_VDD_VOLTS     5.0f
#define OUTPUT_CEILING    0.89f

// ---------------------------------------------------------------------------
// Wi-Fi
// The board always starts its own access point. If STA_SSID is not empty it
// also joins that network (AP+STA), so the UI is reachable both ways.
// ---------------------------------------------------------------------------
#define AP_SSID_PREFIX   "Crossing-"      // the last 4 hex digits of the MAC are appended
#define AP_PASSWORD      "crossing1234"   // 8+ chars; change before use
#define STA_SSID         ""
#define STA_PASSWORD     ""
#define MDNS_NAME        "crossing"       // http://crossing.local when on STA
