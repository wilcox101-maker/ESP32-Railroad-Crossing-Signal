// Railroad crossing flasher + bell
// ESP32-WROOM-32 · 24x WS2812B (LED 1-12 left lamp, 13-24 right lamp) · NS4168 I2S amp
// Toolchain: PlatformIO espressif32@6.9.0 (Arduino-ESP32 2.0.17), Adafruit NeoPixel 1.12.x
//
// Lights: 6 patterns, adjustable colour, speed (flashes/min per lamp), brightness,
//         LED (hard) or incandescent (filament rise/decay) rendering.
// Bell:   5 synthesised voices (see bells.h), volume, rate, tune, auto-silence.
// UI:     Wi-Fi AP (+ optional STA), web page at http://192.168.4.1/

#include <Arduino.h>
#include <WiFi.h>
#include <WebServer.h>
#include <ESPmDNS.h>
#include <Preferences.h>
#include <ArduinoOTA.h>
#include <Update.h>
#include <LittleFS.h>
#include <Adafruit_NeoPixel.h>
#include <driver/i2s.h>
#include <math.h>

#include "config.h"
#include "audio_engine.h"
#include "game_pad.h"
#include "wifi_manager.h"
#include "web_page.h"
#include "wifi_page.h"

// ---------------------------------------------------------------------------
// Settings (persisted in NVS) and runtime state
// ---------------------------------------------------------------------------
enum Mode : uint8_t { MODE_OFF = 0, MODE_FLASH = 1, MODE_STEADY = 2 };
enum Source : uint8_t { SRC_NONE = 0, SRC_WEB = 1, SRC_TRIGGER = 2, SRC_BUTTON = 3, SRC_TRAIN = 4, SRC_PAD = 5 };
enum Pattern : uint8_t {
  PAT_ALTERNATE = 0,   // classic alternating flash (US / most of the world)
  PAT_ALT_GAP   = 1,   // alternating with a short dark gap between lamps
  PAT_UNISON    = 2,   // both lamps together
  PAT_DOUBLE    = 3,   // alternating double-flash (strobe style)
  PAT_SWEEP     = 4,   // wig-wag sweep across all 24 LEDs
  PAT_UK        = 5,   // steady amber, then alternating flash (UK-style sequence)
  PAT_AMBER_RED = 6,   // steady amber, then steady red (German "Lichtzeichen" style)
  NUM_PATTERNS
};

struct Settings {
  uint8_t  fpm        = 45;        // flashes per minute, per lamp (20-120)
  uint8_t  brightness = 180;       // 10-255
  uint8_t  style      = 1;         // 0 = LED, 1 = incandescent
  uint8_t  pattern    = PAT_ALTERNATE;
  uint32_t color      = 0xFF0A00;  // lamp colour, RGB
  bool     bell       = true;
  uint8_t  bellType   = 0;         // index into BELL_VOICES
  uint8_t  volume     = 60;        // 0-100
  uint16_t bellRate   = 120;       // strikes (or warble cycles) per minute
  uint8_t  tune       = 100;       // bell pitch, % of voice base (50-200)
  uint16_t bellStopS  = 0;         // silence bell after N s (0 = never)
  uint16_t autoOffS   = 0;         // auto-clear after N s (0 = never)
  uint16_t trigClearS = 5;         // clear N s after trigger input releases
  uint8_t  amberS     = 3;         // amber-first patterns: steady amber duration
  uint8_t  idleWhite  = 0;         // "safe" white aspect when clear: 0 off, 1 flashing, 2 steady
  bool     bellSync   = false;     // strike once per lamp flash (German "im Blinkrhythmus")
  uint8_t  preset     = 0;         // last applied preset (0 = custom)
  uint8_t  demoMin    = 0;         // auto demo: a train comes by every ~N minutes (0 = off)
  uint8_t  nightLayers = NL_ALL;   // night soundscape: which layers play (NightLayer bits)
  uint8_t  nightLight = 1;         // and a dim amber night-light while it plays
  uint8_t  idleEyes   = 1;         // after a minute idle, the two rings become eyes that look around
  // Ring calibration, set on the web page (Eye calibration): for each lamp [left, right], how far
  // the ring is turned, in half LEDs (0-23), and whether its LEDs run anticlockwise.
  // Defaults = the first build, worked out from photos of the test spot (2026-12-23): the right
  // ring has LED 1 at 6 o'clock and runs clockwise; the left ring runs anticlockwise from 5 o'clock.
  uint8_t  ringRot[2]  = {22, 0};
  uint8_t  ringFlip[2] = {1, 0};
  // Brightness match between the two rings, in percent: above 0 dims the left ring (the first on the
  // wire), below 0 dims the right. For a right ring that is a little dimmer at the end of a long lead.
  int8_t   ringMatch = 0;
  // The name on the page header and browser tab. Set on the page (Train Conductor Settings, Name);
  // SITE_NAME from the build is the starting value.
  char     siteName[33] = SITE_NAME;
};

static const uint32_t AMBER = 0xFF6A00;
static const uint32_t MOON_WHITE = 0xB4C8FF;  // bluish "lunar white"
// The white aspect uses the centre 4 LEDs of each lamp (LED 5-8 and 17-20).
static inline bool isWhiteLed(int i) {
  int k = (i < RIGHT_FIRST) ? i - LEFT_FIRST : i - RIGHT_FIRST;
  return k >= 4 && k <= 7;
}

// ---------------------------------------------------------------------------
// Country presets. Light behaviour follows published descriptions of each country's
// crossings; bell sounds are stylised impressions (see bells.h), tune by ear.
// ---------------------------------------------------------------------------
struct Preset {
  const char *name;
  uint8_t  pat;     uint32_t col;   uint8_t fpm;   uint8_t style;
  uint8_t  idle;    uint8_t  btype; uint16_t brate; bool sync;
  uint16_t bstop;   uint8_t  amber; bool bell;
};
static const Preset PRESETS[] = {
  // name                                   pat col      fpm st idle bt rate sync bstop amb bell
  // Top 10, ordered by how many level crossings each system has (see README for sources).
  {"Custom",                                 0, 0xFF0A00, 45, 1, 0,  0, 120, false, 0, 3, true},
  {"USA / Canada - classic gong",            0, 0xFF0A00, 45, 1, 0,  0, 150, false, 0, 3, true},
  {"USA / Canada - modern LED + e-bell",     0, 0xFF0000, 45, 0, 0,  1, 160, false, 0, 3, true},
  {"Japan - alternating + kan-kan",          0, 0xFF0000, 50, 0, 0,  6, 125, false, 0, 3, true},
  {"Australia - alternating + bell",         0, 0xFF0A00, 50, 1, 0,  1, 140, false, 0, 3, true},
  {"France - single flashing red",           2, 0xFF0000, 60, 0, 0,  7, 168, false, 0, 3, true},
  {"Germany - red Blinklicht + Wecker",      2, 0xFF0000, 60, 1, 0, 10,  60, true,  0, 3, true},
  {"Germany - amber/red Lichtzeichen",       6, 0xFF0000, 60, 0, 0, 10,  50, false, 0, 3, true},
  {"Poland - alternating + alarm tone",      0, 0xFF0000, 50, 0, 0,  8, 240, false, 0, 3, true},
  {"UK - amber, then flashing red + yodel",  5, 0xFF0000, 50, 0, 0,  4, 200, false, 0, 3, true},
  {"Russia / CIS - red + moon-white",        0, 0xFF0000, 45, 1, 1,  5, 840, false, 0, 3, true},
  // Classic extra: the US wig-wag ("Magnetic Flagman", about 1914-1950s). A red lamp on a
  // swinging target, with a gong struck at each swing (Wikipedia "Wigwag (railroad)").
  // The sweep pattern swings the lit spot end to end; with sync on, the gong strikes at each
  // end. Swing rate is a choice: no published rate was found.
  {"USA 1920s-50s wig-wag (classic)",        4, 0xFF0A00, 30, 1, 0,  0, 120, true,  0, 3, true},
};
static const int NUM_PRESETS = sizeof(PRESETS) / sizeof(PRESETS[0]);

static Settings cfg;
static Preferences prefs;
static WebServer server(80);
static Adafruit_NeoPixel strip(LED_COUNT, LED_PIN, NEO_GRB + NEO_KHZ800);

static volatile Mode mode = MODE_OFF;
static Source        source = SRC_NONE;
static uint32_t      activeSinceMs = 0;
static uint32_t      triggerLastLowMs = 0;


// ---------------------------------------------------------------------------
// Persistence
// ---------------------------------------------------------------------------
static void loadSettings() {
  prefs.begin("xing", true);
  cfg.fpm        = prefs.getUChar("fpm", cfg.fpm);
  cfg.brightness = prefs.getUChar("bri", cfg.brightness);
  cfg.style      = prefs.getUChar("style", cfg.style);
  cfg.pattern    = prefs.getUChar("pat", cfg.pattern);
  cfg.color      = prefs.getULong("col", cfg.color);
  cfg.bell       = prefs.getBool("bell", cfg.bell);
  cfg.bellType   = prefs.getUChar("btype", cfg.bellType);
  cfg.volume     = prefs.getUChar("vol", cfg.volume);
  cfg.bellRate   = prefs.getUShort("brate", cfg.bellRate);
  cfg.tune       = prefs.getUChar("tune", cfg.tune);
  cfg.bellStopS  = prefs.getUShort("bstop", cfg.bellStopS);
  cfg.autoOffS   = prefs.getUShort("auto", cfg.autoOffS);
  cfg.trigClearS = prefs.getUShort("tclr", cfg.trigClearS);
  cfg.amberS     = prefs.getUChar("amber", cfg.amberS);
  cfg.idleWhite  = prefs.getUChar("idle", cfg.idleWhite);
  cfg.bellSync   = prefs.getBool("sync", cfg.bellSync);
  cfg.preset     = prefs.getUChar("preset", cfg.preset);
  cfg.demoMin    = prefs.getUChar("demo", cfg.demoMin);
  cfg.nightLayers = prefs.getUChar("nlay", cfg.nightLayers) & NL_ALL;
  cfg.nightLight = prefs.getUChar("nlite", cfg.nightLight) ? 1 : 0;
  cfg.idleEyes = prefs.getUChar("eyes", cfg.idleEyes) ? 1 : 0;
  cfg.ringRot[0] = prefs.getUChar("rrot0", cfg.ringRot[0]) % 24; cfg.ringRot[1] = prefs.getUChar("rrot1", cfg.ringRot[1]) % 24;
  prefs.getString("name", String(SITE_NAME)).toCharArray(cfg.siteName, sizeof(cfg.siteName));
  if (!cfg.siteName[0]) strlcpy(cfg.siteName, SITE_NAME, sizeof(cfg.siteName));
  cfg.ringMatch = (int8_t)constrain((int)prefs.getChar("rmatch", cfg.ringMatch), -20, 20);
  cfg.ringFlip[0] = prefs.getUChar("rflp0", cfg.ringFlip[0]) ? 1 : 0; cfg.ringFlip[1] = prefs.getUChar("rflp1", cfg.ringFlip[1]) ? 1 : 0;
  prefs.end();
  if (cfg.preset >= NUM_PRESETS) cfg.preset = 0;
  if (cfg.idleWhite > 2) cfg.idleWhite = 0;
  if (cfg.pattern >= NUM_PATTERNS) cfg.pattern = 0;
  if (cfg.bellType >= NUM_BELL_VOICES) cfg.bellType = 0;
  if (cfg.fpm < 20 || cfg.fpm > 120) cfg.fpm = 45;
  // Same limits as the web page, so a damaged or old saved value can never misbehave.
  if (cfg.brightness < 10) cfg.brightness = 10;
  if (cfg.style > 1) cfg.style = 1;
  if (cfg.volume > 100) cfg.volume = 100;
  if (cfg.bellRate < 30 || cfg.bellRate > 1200) cfg.bellRate = BELL_VOICES[cfg.bellType].defaultRate;
  if (cfg.tune < 50 || cfg.tune > 200) cfg.tune = 100;
  if (cfg.bellStopS > 600) cfg.bellStopS = 0;
  if (cfg.autoOffS > 3600) cfg.autoOffS = 0;
  if (cfg.trigClearS > 600) cfg.trigClearS = 5;
  if (cfg.amberS > 30) cfg.amberS = 3;
  if (cfg.demoMin > 60) cfg.demoMin = 0;
}

static void saveSettings() {
  prefs.begin("xing", false);
  prefs.putUChar("fpm", cfg.fpm);
  prefs.putUChar("bri", cfg.brightness);
  prefs.putUChar("style", cfg.style);
  prefs.putUChar("pat", cfg.pattern);
  prefs.putULong("col", cfg.color);
  prefs.putBool("bell", cfg.bell);
  prefs.putUChar("btype", cfg.bellType);
  prefs.putUChar("vol", cfg.volume);
  prefs.putUShort("brate", cfg.bellRate);
  prefs.putUChar("tune", cfg.tune);
  prefs.putUShort("bstop", cfg.bellStopS);
  prefs.putUShort("auto", cfg.autoOffS);
  prefs.putUShort("tclr", cfg.trigClearS);
  prefs.putUChar("amber", cfg.amberS);
  prefs.putUChar("idle", cfg.idleWhite);
  prefs.putBool("sync", cfg.bellSync);
  prefs.putUChar("preset", cfg.preset);
  prefs.putUChar("demo", cfg.demoMin);
  prefs.putUChar("nlay", cfg.nightLayers);
  prefs.putUChar("nlite", cfg.nightLight);
  prefs.putUChar("eyes", cfg.idleEyes);
  prefs.putUChar("rrot0", cfg.ringRot[0]); prefs.putUChar("rrot1", cfg.ringRot[1]);
  prefs.putString("name", cfg.siteName);
  prefs.putChar("rmatch", cfg.ringMatch);
  prefs.putUChar("rflp0", cfg.ringFlip[0]); prefs.putUChar("rflp1", cfg.ringFlip[1]);
  prefs.end();
}

static void setMode(Mode m, Source src) {
  if (m != MODE_OFF && (mode == MODE_OFF || m != mode)) activeSinceMs = millis();  // left lamp leads
  mode = m;
  source = (m == MODE_OFF) ? SRC_NONE : src;
  Serial.printf("[xing] mode=%u src=%u\n", (unsigned)m, (unsigned)source);
}

// ---------------------------------------------------------------------------
// Audio: bell synthesis -> I2S -> NS4168
// ---------------------------------------------------------------------------
static void i2sInit() {
  i2s_config_t ic = {};
  ic.mode = (i2s_mode_t)(I2S_MODE_MASTER | I2S_MODE_TX);
  ic.sample_rate = AUDIO_SAMPLE_RATE;
  ic.bits_per_sample = I2S_BITS_PER_SAMPLE_16BIT;
  ic.channel_format = I2S_CHANNEL_FMT_RIGHT_LEFT;
  ic.communication_format = I2S_COMM_FORMAT_STAND_I2S;  // NS4168 expects standard I2S
  ic.intr_alloc_flags = ESP_INTR_FLAG_LEVEL1;
  ic.dma_buf_count = 6;
  ic.dma_buf_len = 256;
  ic.use_apll = false;
  ic.tx_desc_auto_clear = true;

  i2s_pin_config_t pc = {};
  pc.mck_io_num = I2S_PIN_NO_CHANGE;
  pc.bck_io_num = I2S_BCLK_PIN;
  pc.ws_io_num = I2S_LRCK_PIN;
  pc.data_out_num = I2S_DOUT_PIN;
  pc.data_in_num = I2S_PIN_NO_CHANGE;

  ESP_ERROR_CHECK(i2s_driver_install(I2S_NUM_0, &ic, 0, nullptr));
  ESP_ERROR_CHECK(i2s_set_pin(I2S_NUM_0, &pc));
  i2s_zero_dma_buffer(I2S_NUM_0);
}

static inline void ampEnable(bool on) {
#if AMP_CTRL_PIN >= 0
  digitalWrite(AMP_CTRL_PIN, on ? HIGH : LOW);
#endif
}

static AudioEngine engine;
static volatile bool quietForUpdate = false;   // firmware is being written: no sound, no lights

static void audioTask(void *) {
  const int FRAMES = 256;
  static int16_t buf[FRAMES * 2];
  uint32_t silentSamples = 0;
  bool ampOn = false;
  for (;;) {
    engine.block();
    int peak = 0;
    for (int i = 0; i < FRAMES; i++) {
      const int16_t v = quietForUpdate ? 0 : engine.step();
      if (abs(v) > peak) peak = abs(v);
      buf[2 * i] = v;
      buf[2 * i + 1] = v;
    }
    // Amp power management: wake on sound, shut down after half a second of silence.
    if (peak > 1) {
      silentSamples = 0;
      if (!ampOn) { ampEnable(true); ampOn = true; }
    } else {
      silentSamples += FRAMES;
      if (ampOn && silentSamples > AUDIO_SAMPLE_RATE / 2) { ampEnable(false); ampOn = false; }
    }
    size_t written;
    i2s_write(I2S_NUM_0, buf, sizeof(buf), &written, portMAX_DELAY);
  }
}
// ---------------------------------------------------------------------------
// Lights
// ---------------------------------------------------------------------------
// ---------------------------------------------------------------------------
// Idle eyes. After IDLE_EYES_MS with nothing happening, the two lamp rings become a pair of eyes:
// a bright "pupil" on each ring shows where they look. They glance about, sometimes roll right
// round or go cross-eyed, blink, and drift through the colours of the rainbow. Anything the
// child does (page, controller, buttons) puts the lamps straight back to normal.
// Ring layout (config.h): LED 1 at 6 o'clock, clockwise, so seen from the front
// LED 1 = down, 4 = left, 7 = up, 10 = right, on both rings.
// ---------------------------------------------------------------------------
#define IDLE_EYES_MS 60000UL
static uint32_t lastActivityMs = 0;
static uint32_t eyesForceUntilMs = 0;     // "wake the eyes" on the page: show them now, for 2 minutes
static inline void touchActivity() { lastActivityMs = millis(); eyesForceUntilMs = 0; }
// What the lamps are showing, for the page: 0 the crossing (or dark), 1 eyes, 2 night-light, 3 calibration.
static volatile uint8_t lampShow = 0;
static uint8_t lastRgb[LED_COUNT][3];     // the colours last sent to the LEDs (the page draws them)

static inline float ringGap(float a, float b) {          // shortest way round a 12-LED ring, signed
  float d = a - b;
  while (d > 6.0f) d -= 12.0f;
  while (d < -6.0f) d += 12.0f;
  return d;
}

// A direction (0 down, 3 left, 6 up, 9 right, as seen from the front; fractions allowed) -> the
// place on that lamp's ring, in LEDs, using the calibration from the web page.
static inline float ringIndex(int eye, float dir) {
  const float rot = cfg.ringRot[eye] * 0.5f;
  return fmodf((cfg.ringFlip[eye] ? rot - dir : rot + dir) + 24.0f, 12.0f);
}

// The other way: which direction (0 down ... 6 up) LED k of that lamp sits at.
static inline float ringDir(int eye, int k) {
  const float rot = cfg.ringRot[eye] * 0.5f;
  return fmodf((cfg.ringFlip[eye] ? rot - k : k - rot) + 24.0f, 12.0f);
}

// Eye calibration: while it is open on the web page, both lamps show one small steady pupil at
// calDir, so the rings can be turned and flipped until the two agree.
static uint32_t eyeCalUntilMs = 0;
static uint8_t  eyeCalDir = 6;
static void eyeCalFrame(float *target, uint32_t &col) {
  col = 0x30FF60;
  for (int e = 0; e < 2; e++) {
    const float at = ringIndex(e, eyeCalDir);
    for (int k = 0; k < LEFT_COUNT; k++) { const float d = ringGap((float)k, at); target[(e ? RIGHT_FIRST : LEFT_FIRST) + k] = 0.9f * expf(-d * d / 0.45f); }
  }
}

// What the eyes do, picked at random: look around (mostly), look up, look down, a wink with either
// eye, a blink, a slow sleepy blink, a double blink, cross-eyed, wall-eyed, a roll right round, a
// dizzy spin (each eye its own way) and a wide-eyed surprise.
// The campfire's colour for each LED (0..1 red, green, blue), while the night-light shows.
static float fireRgb[LED_COUNT][3];
// How white each LED is while the eyes show (0 the eye's colour, 1 white): the middle of the pupil.
static float eyeWhite[LED_COUNT];
static void eyesFrame(float *target, uint32_t &col, uint32_t now, float dt) {
  static float pos[2] = {6, 6}, vel[2] = {0, 0}, to[2] = {6, 6}, roll = 0, rollDir[2] = {1, 1};
  // An eyelid: it comes down from the top of the ring to the bottom, rests, and goes back up.
  static uint32_t nextActMs = 0, nextBlinkMs = 0, lidStartMs[2] = {0, 0}, lidDurMs[2] = {0, 0}, blinkAgainMs = 0, wideEndMs = 0, uncrossMs = 0;
  auto shut = [&](int e, uint32_t ms) { lidStartMs[e] = now; lidDurMs[e] = ms; };
  if ((int32_t)(now - nextActMs) >= 0) {
    const uint32_t r = esp_random();
    nextActMs = now + 1800 + (r >> 20) % 4200;       // unhurried: a look lasts 2 to 6 s
    // Mostly plain looks: left, right, down and around. The silly ones are rare treats.
    auto look = [&](float dir) {                       // both eyes together, a little off the exact spot
      float g = dir + ((int)((r >> 12) % 100) - 50) * 0.012f;
      if (g < 0) g += 12.0f;
      to[0] = to[1] = g; uncrossMs = 0;
    };
    switch (r % 44) {
      case 0: look(to[0]); roll = 12.0f; rollDir[0] = rollDir[1] = 1; nextActMs = now + 3800; break;    // roll right round
      case 1: to[0] = 9; to[1] = 3; uncrossMs = now + 1700; nextActMs = now + 3600; break;     // cross-eyed, briefly
      case 2: shut(0, 1000); nextBlinkMs = now + 2600; break;                                   // wink, left eye
      case 3: shut(1, 1000); nextBlinkMs = now + 2600; break;                                   // wink, right eye
      case 4: shut(0, 1700); shut(1, 1700); nextBlinkMs = now + 4000; break;                    // slow, sleepy blink
      case 5: shut(0, 380); shut(1, 380); blinkAgainMs = now + 560; break;                      // double blink
      case 6: wideEndMs = now + 1400; look(6); nextActMs = now + 2200; break;                   // surprise!
      case 7: case 8: case 9: look(6); break;                                                   // up
      case 10: case 11: case 12: case 13: case 14: case 15: case 16: look(0); break;            // down
      case 17: case 18: case 19: case 20: case 21: case 22: case 23: case 24: case 25: look(3); break;   // left
      case 26: case 27: case 28: case 29: case 30: case 31: case 32: case 33: case 34: look(9); break;   // right
      default: {                                                                                // around: the corners
        static const float LOOK[6] = {1.5f, 10.5f, 4.5f, 7.5f, 2.2f, 9.8f};
        look(LOOK[(r >> 8) % 6]);
      }
    }
  }
  // crossed eyes do not stay: after a moment both look the same way again
  if (uncrossMs && (int32_t)(now - uncrossMs) >= 0) { uncrossMs = 0; to[0] = to[1] = (esp_random() & 1) ? 3.0f : 9.0f; }
  if (roll > 0.0f) {                                    // turning: one lap in 2.8 s, slowing into the stop
    const float step = fminf(roll, dt * fminf(12.0f / 2.8f, 1.2f + roll * 1.6f));
    roll -= step;
    for (int e = 0; e < 2; e++) to[e] = fmodf(to[e] + rollDir[e] * step + 12.0f, 12.0f);
  }
  for (int e = 0; e < 2; e++) {
    // The eye is a little mass on a spring: it starts gently, swings over and settles (about 0.8 s).
    // Both eyes use the same spring, so with the same target they move as one.
    const float w = 5.8f, h = fminf(dt, 0.05f);
    vel[e] += (w * w * ringGap(to[e], pos[e]) - 2.0f * 0.92f * w * vel[e]) * h;
    pos[e] += vel[e] * h;
    if (pos[e] < 0) pos[e] += 12.0f; else if (pos[e] >= 12.0f) pos[e] -= 12.0f;
  }
  // Looking the same way again (after crossed eyes, say): once the two are nearly together, lock them.
  if (to[0] == to[1] && fabsf(ringGap(pos[0], pos[1])) < 0.08f && fabsf(vel[0] - vel[1]) < 0.4f) { pos[1] = pos[0]; vel[1] = vel[0]; }
  // never quite still: a slow drift of about a third of an LED
  const float ts = now * 0.001f;
  const float both = 0.22f * sinf(ts * 0.71f) + 0.11f * sinf(ts * 1.9f + 1.0f);     // the same for both, so the eyes stay in step
  const float drift[2] = {both, both};
  if (blinkAgainMs && (int32_t)(now - blinkAgainMs) >= 0) { blinkAgainMs = 0; shut(0, 380); shut(1, 380); }
  if ((int32_t)(now - nextBlinkMs) >= 0) { shut(0, 440); shut(1, 440); nextBlinkMs = now + 3500 + esp_random() % 6000; }   // ordinary blink
  const bool wide = (int32_t)(now - wideEndMs) < 0;
  // colour: once round the rainbow every 45 s
  const float h = fmodf(now * (6.0f / 45000.0f), 6.0f), x = 1.0f - fabsf(fmodf(h, 2.0f) - 1.0f);
  const float rgb[6][3] = {{1, x, 0}, {x, 1, 0}, {0, 1, x}, {0, x, 1}, {x, 0, 1}, {1, 0, x}};
  const float *c = rgb[(int)h % 6];
  col = ((uint32_t)(c[0] * 255) << 16) | ((uint32_t)(c[1] * 255) << 8) | (uint32_t)(c[2] * 255);
  for (int e = 0; e < 2; e++) {
    const float gaze = fmodf(pos[e] + drift[e] + 12.0f, 12.0f);               // a direction: 0 down, 3 left, 6 up, 9 right
    // how far the lid is down: 0 open, 1 shut. Down in the first 40 % of the time, up in the last 40 %.
    float lid = 0.0f;
    if (lidDurMs[e] && now - lidStartMs[e] < lidDurMs[e]) {
      const float p = (float)(now - lidStartMs[e]) / lidDurMs[e];
      lid = p < 0.4f ? p / 0.4f : p < 0.6f ? 1.0f : (1.0f - p) / 0.4f;
      lid = lid * lid * (3.0f - 2.0f * lid);        // eased: the lid starts and lands softly
    }
    const float edge = 1.1f - 1.3f * lid;           // the lid's lower edge, as a height (1 top, 0 bottom)
    // The pupil is always three LEDs: the eye's colour, white, the eye's colour. The rest of the
    // ring is unlit. It steps from LED to LED, and holds its LED until the gaze is clearly nearer
    // the next one, so it never flickers between two.
    // The step is chosen as a direction, the same sum for both eyes, and only then turned into each
    // ring's own LED by the calibration: so the two pupils always step together.
    static int ctrDir[2] = {6, 6};
    if (fabsf(ringGap(gaze, (float)ctrDir[e])) > 0.62f) ctrDir[e] = (int)lroundf(gaze) % 12;
    const int ctr = ((int)lroundf(ringIndex(e, (float)ctrDir[e])) % LEFT_COUNT + LEFT_COUNT) % LEFT_COUNT;
    // A closed eye is a lit arc in the eye's colour: six LEDs, from the right-hand side round the
    // bottom (directions 9, 10, 11, 0, 1, 2). With the rings calibrated as built that is LEDs 3, 2,
    // 1, 12, 11 and 10 of each ring; it goes through the calibration, so both lids always match.
    // It comes on as the lid arrives at the bottom and goes as the lid lifts.
    const float shutAmt = lid > 0.72f ? (lid - 0.72f) / 0.28f : 0.0f;
    for (int k = 0; k < LEFT_COUNT; k++) {
      const int away = abs((int)lroundf(ringGap((float)k, (float)ctr)));
      float lvl = away == 0 ? 1.0f : away == 1 ? (wide ? 0.95f : 0.6f) : 0.0f;
      float open = 1.0f;
      if (lid > 0.0f) {                              // the lid wipes the pupil out from the top down
        const float h = 0.5f - 0.5f * cosf(ringDir(e, k) * (3.14159265f / 6.0f));
        open = (edge - h) * 5.0f + 0.5f;
        open = open < 0.0f ? 0.0f : open > 1.0f ? 1.0f : open;
        lvl *= open;
      }
      const int kd = (int)lroundf(ringDir(e, k)) % 12;
      const bool lidLed = kd <= 2 || kd >= 9;
      const float lidLvl = lidLed ? 0.6f * shutAmt : 0.0f;
      target[(e ? RIGHT_FIRST : LEFT_FIRST) + k] = fmaxf(lvl, lidLvl);
      // only the middle of the pupil is white, and not while the eye is shut
      eyeWhite[(e ? RIGHT_FIRST : LEFT_FIRST) + k] = away == 0 ? open * (1.0f - shutAmt) : 0.0f;
    }
  }
}
static float ledLevel[LED_COUNT];      // smoothed 0..1 per LED
static volatile bool ledPowerLimited = false;
static volatile float ledEstMa = 0.0f;

static inline bool inWin(float ph, float a, float b) { return ph >= a && ph < b; }

static void renderLights(float dt) {
  float target[LED_COUNT] = {0};
  const uint32_t now = millis();
  const uint32_t elapsed = now - activeSinceMs;
  const uint32_t periodMs = 60000UL / cfg.fpm;  // one flash of each lamp
  const float ph = (float)(elapsed % periodMs) / periodMs;
  uint32_t col = cfg.color;

  float tl = 0, tr = 0;  // lamp targets for lamp-based patterns
  bool perLed = false;
  bool whiteAspect = false;  // idle "safe" light active this frame

  if (mode == MODE_STEADY) {
    tl = tr = 1;
  } else if (mode == MODE_FLASH) {
    switch (cfg.pattern) {
      default:
      case PAT_ALTERNATE: tl = ph < 0.5f;  tr = !tl; break;
      case PAT_ALT_GAP:   tl = inWin(ph, 0.0f, 0.42f); tr = inWin(ph, 0.5f, 0.92f); break;
      case PAT_UNISON:    tl = tr = ph < 0.5f; break;
      case PAT_DOUBLE:
        tl = inWin(ph, 0.0f, 0.12f) || inWin(ph, 0.20f, 0.32f);
        tr = inWin(ph, 0.5f, 0.62f) || inWin(ph, 0.70f, 0.82f);
        break;
      case PAT_SWEEP: {
        // Bright head swings end to end across both lamps (ping-pong), one swing per lamp flash.
        perLed = true;
        float tri = ph < 0.5f ? ph * 2.0f : 2.0f - ph * 2.0f;
        float pos = tri * (LED_COUNT - 1);
        for (int i = 0; i < LED_COUNT; i++) {
          float d = (i - pos) / 2.2f;
          target[i] = expf(-d * d);
        }
        break;
      }
      case PAT_AMBER_RED:
        tl = tr = 1;
        if (elapsed < (uint32_t)cfg.amberS * 1000UL) col = AMBER;
        break;
      case PAT_UK:
        if (elapsed < (uint32_t)cfg.amberS * 1000UL) {
          tl = tr = 1; col = AMBER;
        } else {
          uint32_t e2 = elapsed - cfg.amberS * 1000UL;
          float ph2 = (float)(e2 % periodMs) / periodMs;
          tl = ph2 < 0.5f; tr = !tl;
        }
        break;
    }
  }

  if (!perLed) {
    for (int i = 0; i < LEFT_COUNT; i++) target[LEFT_FIRST + i] = tl;
    for (int i = 0; i < RIGHT_COUNT; i++) target[RIGHT_FIRST + i] = tr;
  }

  // Idle white "safe / working" aspect while the crossing is clear. Flashing: 0.5 s on
  // every 1.5 s (Belgian practice is a half-second flash at regular intervals).
  if (mode == MODE_OFF && cfg.idleWhite) {
    whiteAspect = true;
    bool on = cfg.idleWhite == 2 || (now % 1500UL) < 500UL;
    for (int i = 0; i < LED_COUNT; i++) target[i] = (on && isWhiteLed(i)) ? 0.55f : 0.0f;
  }

  // Night soundscape: the night-light is a campfire on each ring (below).
  uint8_t show = 0;
  if (mode == MODE_OFF && nightOn && cfg.nightLight) {
    whiteAspect = false; show = 2;
    col = 0xFF5A00;
    // A campfire on each ring: a white-hot heart, flames that lick up both sides and flicker, and now
    // and then a spark that climbs and dies. Colour goes with heat, as in a real fire: white at the
    // heart, then yellow, orange, and deep red where it is coolest.
    // The fire follows the sound: thunder makes it flare, a quiet spell lets it sink, and turning the
    // volume down dims it too. (nightLevel is the loudness before the volume control.)
    static float glow = 0.0f, flick[LED_COUNT], flickTo[LED_COUNT], lick[4] = {0.5f, 0.5f, 0.5f, 0.5f}, lickTo[4] = {0.5f, 0.5f, 0.5f, 0.5f};
    static uint32_t flickAtMs[LED_COUNT], lickAtMs[4], sparkStartMs[2] = {0, 0}, nextSparkMs = 0;
    static float sparkDir[2] = {0, 0};
    // measured on the PC over 3 minutes: usually 0.24-0.45, thunder up to 0.93
    const float want = fminf(1.0f, fmaxf(0.0f, (nightLevel - 0.15f) * 1.8f));
    glow += (want - glow) * fminf(1.0f, dt * (want > glow ? 14.0f : 2.5f));
    // Brightness follows the volume: the volume setting sets the fire's overall level (a quarter at
    // 0, full at 100), and the sound of the moment moves it from about half of that up to full.
    const float vol = 0.25f + 0.75f * (cfg.volume / 100.0f);
    const float bright = vol * (0.50f + 0.80f * glow);
    for (int j = 0; j < 4; j++) {                  // four tongues of flame: left and right side of each ring
      if ((int32_t)(now - lickAtMs[j]) >= 0) { lickAtMs[j] = now + 180 + esp_random() % 520; lickTo[j] = 0.15f + 0.85f * (esp_random() % 1000) * 0.001f; }
      lick[j] += (lickTo[j] - lick[j]) * fminf(1.0f, dt * 5.0f);
    }
    if ((int32_t)(now - nextSparkMs) >= 0) {       // a spark every few seconds, on one ring
      const int e = esp_random() & 1;
      sparkStartMs[e] = now | 1; sparkDir[e] = (esp_random() & 1) ? 3.0f : 9.0f;       // from LED 4 or LED 10, towards LED 7
      nextSparkMs = now + 2500 + esp_random() % 6000;
    }
    // The fire is laid out from the bottom of each ring: the bottom LED is the white-hot heart, and
    // the rest are pairs climbing each side from it, with one LED at the tip. On a ring whose LED 1
    // is at the bottom that is LED 1, then 2 and 12, 3 and 11, 4 and 10, 5 and 9, 6 and 8, and 7.
    // Where the bottom is comes from the eye calibration, so both rings burn the same way up.
    for (int e = 0; e < 2; e++) {
      float sparkAt = -1.0f, sparkLvl = 0.0f;       // a spark climbs from half way to the tip in 0.7 s
      if (sparkStartMs[e]) {
        const float sp = (now - sparkStartMs[e]) / 700.0f;
        if (sp >= 1.0f) sparkStartMs[e] = 0;
        else { sparkAt = sparkDir[e] + (6.0f - sparkDir[e]) * sp; sparkLvl = (1.0f - sp) * (1.0f - sp); }
      }
      for (int k = 0; k < LEFT_COUNT; k++) {
        const int i = (e ? RIGHT_FIRST : LEFT_FIRST) + k;
        if ((int32_t)(now - flickAtMs[i]) >= 0) { flickAtMs[i] = now + 50 + esp_random() % 110; flickTo[i] = (esp_random() % 1000) * 0.001f; }
        flick[i] += (flickTo[i] - flick[i]) * fminf(1.0f, dt * 16.0f);
        const int kd = (int)lroundf(ringDir(e, k)) % 12;        // where this LED sits: 0 bottom ... 6 top
        const int level = kd <= 6 ? kd : 12 - kd;               // 0 at the bottom LED, 1 for the pair beside it, ... 6 at the top
        if (level == 0) {                           // the heart: white, breathing a little with the flames
          fireRgb[i][0] = fireRgb[i][1] = fireRgb[i][2] = 0.80f;
          target[i] = fminf(1.0f, (0.62f + 0.12f * flick[i] + 0.10f * lick[2 * e]) * bright);
          continue;
        }
        // How high the flame reaches right now: both sides of a ring rise and fall together, one a
        // touch above the other, and higher when the sound swells.
        const float side = kd < 6 ? lick[2 * e + 1] : 1.0f - lick[2 * e + 1];
        const float reach = 0.60f + 0.75f * fminf(1.0f, (0.8f * lick[2 * e] + 0.2f * side) * (0.8f + 0.5f * glow));
        const float up = (level / 6.0f) / reach;
        float heat = up < 1.0f ? 1.0f - up * sqrtf(up) : 0.0f;               // hottest next to the heart, cooling to the tip
        // the dither: each LED flickers by itself, more towards the tip, so the flame's edge dances
        heat *= 1.0f - (0.25f + 0.07f * level) * (1.0f - flick[i]);
        if (sparkLvl > 0.0f) { const float d = (float)kd - sparkAt; heat = fmaxf(heat, sparkLvl * 0.8f * expf(-d * d * 3.0f)); }
        fireRgb[i][0] = fminf(1.0f, heat * 2.4f);                            // red first,
        fireRgb[i][1] = fminf(0.72f, fmaxf(0.0f, heat * 1.25f - 0.28f));     // then green makes orange, then yellow
        fireRgb[i][2] = 0.0f;
        target[i] = heat < 0.03f ? 0.0f : fminf(1.0f, (0.45f + 0.55f * heat) * bright);
      }
    }
  }
  // Idle for a minute: the rings become eyes (they win over the white "safe" lamp)
  bool eyes = false;
  if (eyesForceUntilMs && (int32_t)(now - eyesForceUntilMs) >= 0) eyesForceUntilMs = 0;
  const bool idleEyes = cfg.idleEyes && !nightOn && now - lastActivityMs >= IDLE_EYES_MS;
  if (mode == MODE_OFF && !sceneActive && (idleEyes || eyesForceUntilMs)) {
    eyes = true; whiteAspect = false; show = 1;
    eyesFrame(target, col, now, dt);
  }
  if (eyeCalUntilMs && (int32_t)(now - eyeCalUntilMs) < 0 && mode == MODE_OFF) {     // calibration wins over everything idle
    eyes = true; whiteAspect = false; show = 3;
    eyeCalFrame(target, col);
  } else eyeCalUntilMs = 0;
  lampShow = show;

  // LED style is instant (except the sweep, which needs a short tail); incandescent
  // models a filament: faster warm-up than cool-down.
  const float tauRise = show == 2 ? 0.030f : eyes ? 0.035f : cfg.style ? 0.045f : (perLed ? 0.010f : 0.0f);
  const float tauFall = show == 2 ? 0.080f : eyes ? 0.050f : cfg.style ? 0.110f : (perLed ? 0.060f : 0.0f);
  const float kR = tauRise > 0 ? 1.0f - expf(-dt / tauRise) : 1.0f;
  const float kF = tauFall > 0 ? 1.0f - expf(-dt / tauFall) : 1.0f;

  const float cr = (col >> 16) & 0xFF, cg = (col >> 8) & 0xFF, cb = col & 0xFF;
  float pr[LED_COUNT], pg[LED_COUNT], pb[LED_COUNT];
  float dutySum = 0.0f;  // sum of channel duties, 0..3 per LED
  for (int i = 0; i < LED_COUNT; i++) {
    float t = target[i];
    ledLevel[i] += (t - ledLevel[i]) * (t > ledLevel[i] ? kR : kF);
    // Perceptual curve so fades look right on WS2812 PWM; brightness scales the whole lamp.
    float lv = powf(ledLevel[i], 2.2f) * (cfg.brightness / 255.0f);
    // Filament tint: dimming incandescent lamps shift warmer (less green/blue relative to red).
    float warm = (cfg.style && !eyes) ? (0.55f + 0.45f * ledLevel[i]) : 1.0f;
    if (whiteAspect && isWhiteLed(i)) {
      const float wr = (MOON_WHITE >> 16) & 0xFF, wg = (MOON_WHITE >> 8) & 0xFF, wb = MOON_WHITE & 0xFF;
      pr[i] = wr * lv; pg[i] = wg * lv; pb[i] = wb * lv;
    } else if (show == 2) {                              // night-light: the campfire's own colours
      pr[i] = 255.0f * fireRgb[i][0] * lv; pg[i] = 255.0f * fireRgb[i][1] * lv; pb[i] = 255.0f * fireRgb[i][2] * lv;
    } else if (show == 1 && eyeWhite[i] > 0.0f) {        // idle eyes: the white middle of the pupil
      const float wmix = eyeWhite[i], wv = 200.0f;      // a little under full white, so it does not glare
      pr[i] = (cr + (wv - cr) * wmix) * lv; pg[i] = (cg + (wv - cg) * wmix) * lv; pb[i] = (cb + (wv - cb) * wmix) * lv;
    } else {
      pr[i] = cr * lv; pg[i] = cg * lv * warm; pb[i] = cb * lv * warm;
    }
    dutySum += (pr[i] + pg[i] + pb[i]) / 255.0f;
  }

  // Power cap: scale the whole frame so estimated LED current stays within budget.
  float estMa = LED_COUNT * LED_IDLE_MA + dutySum * LED_MA_PER_CHANNEL;
  float avail = LED_BUDGET_MA - LED_COUNT * LED_IDLE_MA;
  float scale = (estMa > LED_BUDGET_MA && dutySum > 0) ? avail / (dutySum * LED_MA_PER_CHANNEL) : 1.0f;
  ledPowerLimited = scale < 0.999f;
  ledEstMa = LED_COUNT * LED_IDLE_MA + dutySum * LED_MA_PER_CHANNEL * scale;

  // Brightness match: the brighter ring is turned down a few percent to meet the other.
  const float trimL = cfg.ringMatch > 0 ? 1.0f - cfg.ringMatch * 0.01f : 1.0f, trimR = cfg.ringMatch < 0 ? 1.0f + cfg.ringMatch * 0.01f : 1.0f;
  for (int i = 0; i < LED_COUNT; i++) {
    const float trim = i >= RIGHT_FIRST ? trimR : trimL;
    pr[i] *= trim; pg[i] *= trim; pb[i] *= trim;
    lastRgb[i][0] = (uint8_t)lroundf(pr[i] * scale); lastRgb[i][1] = (uint8_t)lroundf(pg[i] * scale); lastRgb[i][2] = (uint8_t)lroundf(pb[i] * scale);
    strip.setPixelColor(i, lastRgb[i][0], lastRgb[i][1], lastRgb[i][2]);
  }
  strip.show();
}

// ---------------------------------------------------------------------------
// Push buttons. A press counts once the input has held a new level for
// BUTTON_DEBOUNCE_MS (the stable-interval method of Arduino's Debounce example and
// the Bounce2 library). Button1 acts on the press edge. Button2 tells a short press
// (acts on release) from a long hold (acts once at BUTTON_LONG_MS while still held),
// the click / long-press split used by the OneButton library.
// ---------------------------------------------------------------------------
enum BtnEvent : uint8_t { BTN_NONE = 0, BTN_PRESS, BTN_SHORT, BTN_LONG };

struct Button {
  int8_t   pin;
  bool     stable;     // debounced level, true = pressed
  bool     last;       // last raw reading
  uint32_t changeMs;   // when the raw reading last changed
  uint32_t downMs;     // when the debounced press began
  bool     longDone;   // long-hold event already sent for this press
};
static Button btnPower   = {BUTTON_POWER_PIN, false, false, 0, 0, false};
static Button btnPattern = {BUTTON_PATTERN_PIN, false, false, 0, 0, false};

static void applyPreset(int i);

// Returns BTN_PRESS on the press edge, then either BTN_LONG (once, while held past
// BUTTON_LONG_MS) or BTN_SHORT on a release before that.
static BtnEvent buttonEvent(Button &b, uint32_t now) {
  if (b.pin < 0) return BTN_NONE;
  bool raw = digitalRead(b.pin) == LOW;
  if (raw != b.last) { b.last = raw; b.changeMs = now; }
  if (raw != b.stable && now - b.changeMs >= BUTTON_DEBOUNCE_MS) {
    b.stable = raw;
    if (raw) { b.downMs = now; b.longDone = false; return BTN_PRESS; }
    return b.longDone ? BTN_NONE : BTN_SHORT;
  }
  if (b.stable && !b.longDone && now - b.downMs >= BUTTON_LONG_MS) {
    b.longDone = true;
    return BTN_LONG;
  }
  return BTN_NONE;
}

static void selectPreset(int i, uint32_t now) {
  applyPreset(i);
  saveSettings();
  if (mode != MODE_FLASH) setMode(MODE_FLASH, SRC_BUTTON);
  activeSinceMs = now;  // restart the sequence (amber-first patterns)
  Serial.printf("[xing] preset=%d %s\n", i, PRESETS[i].name);
}

// "Train comes by": the crossing activates now; the audio task plays the train and reports
// when it has gone (sceneDone), and the control loop then clears the crossing.
static void startTrainScene(int type) {
  if (type < 0 || type >= NUM_TRAINS) type = 0;
  sceneReq = (int8_t)type;
  setMode(MODE_FLASH, SRC_TRAIN);
  Serial.printf("[xing] train scene: %s\n", TRAINS[type].name);
}

// Night soundscape (night_fx.h): on until nightEndMs (0 = no limit); the engine fades it out.
static uint32_t nightEndMs = 0;
static uint16_t nightMinutes = 0;    // what was asked for (NIGHT_FOREVER = no limit)
#define NIGHT_FOREVER 9999
static void startNight(uint16_t minutes) {
  nightMinutes = minutes;
  nightEndMs = minutes >= NIGHT_FOREVER ? 0 : (millis() + minutes * 60000UL) | 1;
  nightLayers = cfg.nightLayers;
  nightOn = true;
  Serial.printf("[night] on, %u min\n", (unsigned)minutes);
}
static void stopNight() { if (nightOn) Serial.println("[night] off"); nightOn = false; nightEndMs = 0; }

static uint32_t bellSampleUntil = 0; // "Pick a bell!": ring the chosen bell until then (0 = no)
static uint32_t nextDemoMs = 0;   // auto demo: when the next train comes (0 = re-arm)

// OFF: the crossing clears and every sound stops (train, horns, whistles, bells, voice).
// It also restarts the auto-demo wait, so a demo train doesn't arrive right after OFF.
static void stopCrossing() {
  if (sceneActive) sceneCancel = true;
  silenceAll = true;
  stopNight();
  bellSampleUntil = 0;
  setMode(MODE_OFF, SRC_NONE);
  nextDemoMs = 0;
}

static void updateButtons(uint32_t now) {
  const BtnEvent ePower = buttonEvent(btnPower, now), ePattern = buttonEvent(btnPattern, now);
  if (ePower || ePattern) touchActivity();
  switch (ePower) {
    case BTN_SHORT:   // tap: crossing on / off (acts on release, so a hold never also toggles)
      if (mode == MODE_OFF) setMode(MODE_FLASH, SRC_BUTTON);
      else stopCrossing();
      break;
    case BTN_LONG: {  // hold 3 s: a train comes by, a different type each time
      static uint8_t nextType = 0;
      startTrainScene(nextType);
      nextType = (nextType + 1) % NUM_TRAINS;
    }
      break;
    default:
      break;
  }
  switch (ePattern) {
    case BTN_SHORT:
      // While clear, a press starts the crossing on the current signal so the change is
      // visible without the web UI; presses while active step to the next country preset
      // (lights + bell), skipping "Custom" (index 0) and wrapping after the last.
      if (mode == MODE_OFF) { setMode(MODE_FLASH, SRC_BUTTON); break; }
      selectPreset(cfg.preset + 1 >= NUM_PRESETS ? 1 : cfg.preset + 1, now);
      break;
    case BTN_LONG:
      selectPreset(1, now);  // hold: back to signal #1, and start it if clear
      break;
    default:
      break;
  }
}

// ---------------------------------------------------------------------------
// SNES or NES controller (see game_pad.h for the button layout)
// ---------------------------------------------------------------------------
#if PAD_CLOCK_PIN >= 0
static uint16_t readPad() {             // about 0.2 ms; slow edges suit a long cable
  uint16_t pressed = 0;
  digitalWrite(PAD_LATCH_PIN, HIGH); delayMicroseconds(12);
  digitalWrite(PAD_LATCH_PIN, LOW);  delayMicroseconds(6);
  for (int i = 0; i < 16; i++) {
    if (digitalRead(PAD_DATA_PIN) == LOW) pressed |= 1 << i;
    digitalWrite(PAD_CLOCK_PIN, HIGH); delayMicroseconds(6);
    digitalWrite(PAD_CLOCK_PIN, LOW);  delayMicroseconds(6);
  }
  return pressed;
}

static void updateControl();
// Factory reset of the saved settings: defaults, then preset #1, crossing cleared and quiet.
// Wi-Fi name/password come from the build (config.h / local_config.h) and are unchanged.
static void resetAllSettings() {
  stopCrossing();
  const Settings old = cfg;
  cfg = Settings();
  for (int e = 0; e < 2; e++) { cfg.ringRot[e] = old.ringRot[e]; cfg.ringFlip[e] = old.ringFlip[e]; }
  cfg.ringMatch = old.ringMatch; strlcpy(cfg.siteName, old.siteName, sizeof(cfg.siteName));   // how it was built stays
  applyPreset(1);
  saveSettings();
  setMode(MODE_OFF, SRC_NONE);
  Serial.println("[xing] settings reset to defaults");
  resetSayReq = true;            // the voice says "Reset!" once the sounds have faded out
  updateControl();
}

static void playHorn(uint8_t kind, uint8_t call) { hornCallReq = call; hornKindReq = kind; }

// ---------------------------------------------------------------------------
// My sounds (clip_player.h): recordings kept as files /c0.u ... /c9.u in LittleFS, on the
// partition named "spiffs". Their names are in NVS ("clips"). loop() feeds the playing clip to
// the audio task's ring buffer.
// ---------------------------------------------------------------------------
static bool clipFsOk = false;
static File clipFile;

static void clipPath(char *out, size_t n, int slot) { snprintf(out, n, "/c%d.u", slot); }

static String clipName(int slot) {
  Preferences p; char k[4]; snprintf(k, sizeof k, "n%d", slot);
  p.begin("clips", false);
  String s = p.getString(k, "");
  p.end();
  return s;
}

static void clipSetName(int slot, const String &name) {
  Preferences p; char k[4]; snprintf(k, sizeof k, "n%d", slot);
  p.begin("clips", false);
  if (name.length()) p.putString(k, name.substring(0, 20)); else p.remove(k);
  p.end();
}

static void clipFill() {             // top the ring up from the open file
  uint8_t buf[512];
  while (clipFile && clipFile.available()) {
    const uint16_t room = clipRoom();
    if (room < 64) return;
    const int n = clipFile.read(buf, room < sizeof(buf) ? room : sizeof(buf));
    if (n <= 0) break;
    clipFeed(buf, (uint16_t)n);
  }
}

static void clipService() {          // called from loop()
  const uint8_t st = clipState;
  if (st == CLIP_WANTED) {
    if (clipFile) clipFile.close();
    char path[12]; clipPath(path, sizeof path, clipSlot);
    clipHead = clipTail = 0;         // safe: the audio task does not read while WANTED
    if (clipFsOk) clipFile = LittleFS.open(path, "r");
    if (!clipFile) { clipState = CLIP_IDLE; return; }
    clipFill();
    clipState = CLIP_PLAYING;
  } else if (st == CLIP_PLAYING) {
    clipFill();
    if (!clipFile || !clipFile.available()) { if (clipFile) clipFile.close(); clipState = CLIP_DRAINING; }
  } else if (st == CLIP_IDLE && clipFile) {
    clipFile.close();
  }
}

static void sendClips() {
  String j; j.reserve(700);
  j = "{\"clips\":[";
  for (int i = 0; i < NUM_CLIPS; i++) {
    char path[12]; clipPath(path, sizeof path, i);
    size_t bytes = 0;
    if (clipFsOk && LittleFS.exists(path)) { File f = LittleFS.open(path, "r"); if (f) { bytes = f.size(); f.close(); } }
    j += i ? "," : "";
    j += "{\"name\":\"" + wifimgr::jsonEsc(bytes ? clipName(i) : String()) + "\",\"ms\":" + String((unsigned)(bytes * 1000 / CLIP_RATE)) + "}";
  }
  j += "],\"free_kb\":" + String(clipFsOk ? (unsigned)((LittleFS.totalBytes() - LittleFS.usedBytes()) / 1024) : 0) + "}";
  server.sendHeader("Cache-Control", "no-store");
  server.send(200, "application/json", j);
}

// A firmware update is starting. Writing flash pauses everything else in short bursts, which
// would break up a playing sound and freeze the lamps part-lit, so go quiet and dark first.
static uint32_t restartAtMs = 0;     // set by /api/restart: when to restart (0 = not asked)
static void quietDownForUpdate() {
  stopCrossing();
  quietForUpdate = true;
  delay(60);                      // let the audio task send silence
  strip.clear();
  strip.show();
}

static void updatePad(uint32_t now) {
  static GamePad  pad;
  static uint32_t lastReadMs = 0, saveAtMs = 0;
  static int8_t   train = -1;           // last train sent from the controller
  if (saveAtMs && (int32_t)(now - saveAtMs) >= 0) { saveAtMs = 0; saveSettings(); }
  if (now - lastReadMs < 4) return;
  lastReadMs = now;
  const uint16_t before = pad.stable;
  const PadAction a = pad.update(readPad(), now);
  if (pad.stable != before) { touchActivity(); Serial.printf("[pad] buttons %03X\n", (unsigned)pad.stable); }
  switch (a) {
    case PADA_HORN:        playHorn(1, 0); break;
    case PADA_WHISTLE:     playHorn(2, 0); break;
    case PADA_LOOK_OUT:    playHorn(1, 6); break;
    case PADA_ALL_ABOARD:  allAboardReq = true; break;
    case PADA_ENGINE_BELL: locoBellReq = true; break;
    case PADA_CHOO:        fxReq = FX_CHOO; break;
    case PADA_DIESEL:      fxReq = FX_DIESEL; break;
    case PADA_BRAKES:      fxReq = FX_GRIND; break;
    case PADA_COUPLE:      fxReq = FX_COUPLE; break;
    case PADA_CLACK:       fxReq = FX_CLACK; break;
    case PADA_CHIME:       fxReq = FX_CHIME; break;
    case PADA_AIR:         fxReq = FX_AIR; break;
    case PADA_RESET:       resetAllSettings(); break;
    case PADA_NIGHT:       // night sounds until stopped; the same sounds and campfire as picked on the page
      if (nightOn) stopNight();
      else { if (mode != MODE_OFF || sceneActive) stopCrossing(); startNight(NIGHT_FOREVER); }
      break;
    case PADA_CLIP_1 ... PADA_CLIP_10: clipReq = (int8_t)(a - PADA_CLIP_1); break;   // My sounds
    case PADA_ON_OFF:      if (mode == MODE_OFF) setMode(MODE_FLASH, SRC_PAD); else stopCrossing(); break;
    case PADA_CROSSING:    selectPreset(cfg.preset + 1 >= NUM_PRESETS ? 1 : cfg.preset + 1, now); break;
    case PADA_TRAIN_NEXT:  train = (train + 1) % NUM_TRAINS; startTrainScene(train); break;
    case PADA_TRAIN_PREV:  train = train <= 0 ? NUM_TRAINS - 1 : train - 1; startTrainScene(train); break;
    case PADA_VOL_UP:
    case PADA_VOL_DOWN: {
      const int v = (int)cfg.volume + (a == PADA_VOL_UP ? 10 : -10);
      cfg.volume = v > 100 ? 100 : v < 0 ? 0 : v;
      if (mode == MODE_OFF) strikeRequest = true;   // one bell strike, to hear the new volume
      saveAtMs = (now + 2000) | 1;                  // save once, after the last change
      break;
    }
    default: break;
  }
}
#endif

// ---------------------------------------------------------------------------
// Control logic: trigger input, buttons, timers, bell gating
// ---------------------------------------------------------------------------
static void updateControl() {
  uint32_t now = millis();

#if TRIGGER_PIN >= 0
  static bool trigStable = false, trigLast = false;
  static uint32_t trigChangeMs = 0;
  bool raw = digitalRead(TRIGGER_PIN) == LOW;
  if (raw != trigLast) { trigLast = raw; trigChangeMs = now; }
  if (now - trigChangeMs > 30) trigStable = raw;  // 30 ms debounce

  if (trigStable) {
    triggerLastLowMs = now;
    if (mode == MODE_OFF) setMode(MODE_FLASH, SRC_TRIGGER);
  } else if (source == SRC_TRIGGER && mode != MODE_OFF &&
             now - triggerLastLowMs > (uint32_t)cfg.trigClearS * 1000UL) {
    setMode(MODE_OFF, SRC_NONE);
  }
#endif

  updateButtons(now);
#if PAD_CLOCK_PIN >= 0
  updatePad(now);
#endif

  // Train scene finished: gates up, crossing clear.
  if (sceneDone) { sceneDone = false; if (source == SRC_TRAIN) setMode(MODE_OFF, SRC_NONE); }

  // Auto demo: while idle, a train comes by every demoMin minutes (+/- 25 %).
  static uint8_t  lastDemoMin = 0;
  if (cfg.demoMin != lastDemoMin || nextDemoMs == 0) {
    lastDemoMin = cfg.demoMin;
    nextDemoMs = now + (uint32_t)(cfg.demoMin * 60000UL * (0.75f + 0.5f * (esp_random() / 4294967295.0f)));
  }
  if (cfg.demoMin && mode == MODE_OFF && !sceneActive && (int32_t)(now - nextDemoMs) >= 0) {
    startTrainScene((int)(esp_random() % NUM_TRAINS));
    nextDemoMs = 0;  // re-arm after this one
  }

  uint32_t elapsedS = (now - activeSinceMs) / 1000UL;
  bool triggerHeld = (source == SRC_TRIGGER) && (now - triggerLastLowMs < 100);
  if (mode == MODE_FLASH && source != SRC_TRAIN && cfg.autoOffS && !triggerHeld && elapsedS >= cfg.autoOffS)
    setMode(MODE_OFF, SRC_NONE);

  bellRinging = (mode == MODE_FLASH) && cfg.bell &&
                (cfg.bellStopS == 0 || elapsedS < cfg.bellStopS);
  if (bellSampleUntil) {
    if ((int32_t)(now - bellSampleUntil) < 0) bellRinging = true; else bellSampleUntil = 0;
  }
  // Sync: one strike per lamp flash; the wig-wag sweep strikes at each end of its swing.
  uint16_t rate = cfg.bellSync ? (cfg.pattern == PAT_SWEEP ? cfg.fpm * 2 : cfg.fpm)
                               : (cfg.bellRate ? cfg.bellRate : 120);
  bellIntervalSamples = (uint32_t)AUDIO_SAMPLE_RATE * 60UL / rate;
  float v = cfg.volume / 100.0f;
  masterVolume = v;               // applied after the limiter, so quality never depends on it
  bellTune = cfg.tune / 100.0f;
  bellVoice = cfg.bellType;
  nightLayers = cfg.nightLayers;
  if (mode != MODE_OFF || sceneActive || nightOn || bellSampleUntil) lastActivityMs = now;   // busy is not idle
  if (nightOn && nightEndMs && (int32_t)(now - nightEndMs) >= 0) stopNight();   // sleep timer: fade out
}

// ---------------------------------------------------------------------------
// Web server
// ---------------------------------------------------------------------------
static const char *srcName(Source s) {
  return s == SRC_WEB ? "web" : s == SRC_TRIGGER ? "trigger" : s == SRC_BUTTON ? "button" :
         s == SRC_TRAIN ? "train" : s == SRC_PAD ? "controller" : "none";
}

static void sendState() {
  uint32_t now = millis();
  if (server.method() == HTTP_POST) touchActivity();   // someone pressed something (the page's own polling is GET)
  String staIp = wifimgr::connected() ? WiFi.localIP().toString() : "";
  char json[1400];
  const String homeSsid = wifimgr::connected() ? wifimgr::jsonEsc(wifimgr::ssid) : String();
  snprintf(json, sizeof(json),
    "{\"mode\":%u,\"src\":\"%s\",\"elapsed_ms\":%lu,\"ringing\":%s,"
    "\"fpm\":%u,\"bri\":%u,\"style\":%u,\"pat\":%u,\"col\":\"#%06lX\","
    "\"bell\":%u,\"btype\":%u,\"vol\":%u,\"brate\":%u,\"tune\":%u,"
    "\"bstop\":%u,\"auto\":%u,\"tclr\":%u,\"amber\":%u,\"led_ma\":%u,\"plim\":%s,"
    "\"idle\":%u,\"sync\":%u,\"preset\":%u,\"demo\":%u,\"train\":%s,\"ttype\":%d,\"tphase\":%u,"
    "\"ap\":\"%s\",\"apip\":\"%s\",\"staip\":\"%s\",\"heap\":%u,\"minheap\":%u,"
    "\"ssid\":\"%s\",\"rssi\":%d,\"up\":%lu,\"fw\":\"" FW_VERSION " (" __DATE__ ")\","
    "\"night\":%u,\"nleft\":%lu,\"nmin\":%u,\"nlay\":%u,\"nlite\":%u,\"eyes\":%u,\"cal\":[%u,%u,%u,%u],\"match\":%d,\"rst\":%d,\"name\":\"%s\",\"lamps\":%u}",
    (unsigned)mode, srcName(source),
    (unsigned long)(mode ? now - activeSinceMs : 0), bellRinging ? "true" : "false",
    cfg.fpm, cfg.brightness, cfg.style, cfg.pattern, (unsigned long)(cfg.color & 0xFFFFFF),
    cfg.bell ? 1 : 0, cfg.bellType, cfg.volume, cfg.bellRate, cfg.tune,
    cfg.bellStopS, cfg.autoOffS, cfg.trigClearS, cfg.amberS,
    (unsigned)ledEstMa, ledPowerLimited ? "true" : "false",
    cfg.idleWhite, cfg.bellSync ? 1 : 0, cfg.preset, cfg.demoMin, sceneActive ? "true" : "false", (int)sceneType, (unsigned)scenePhase,
    wifimgr::apOn ? AP_SSID : "", "192.168.4.1", staIp.c_str(),
    (unsigned)(ESP.getFreeHeap() / 1024), (unsigned)(ESP.getMinFreeHeap() / 1024),
    homeSsid.c_str(), wifimgr::connected() ? (int)WiFi.RSSI() : 0, (unsigned long)(now / 1000),
    nightOn ? 1u : 0u, (unsigned long)(nightOn && nightEndMs ? (nightEndMs - now) / 1000 : 0), (unsigned)nightMinutes,
    (unsigned)cfg.nightLayers, (unsigned)cfg.nightLight, (unsigned)cfg.idleEyes,
    (unsigned)cfg.ringRot[0], (unsigned)cfg.ringFlip[0], (unsigned)cfg.ringRot[1], (unsigned)cfg.ringFlip[1],
    (int)cfg.ringMatch, (int)esp_reset_reason(), wifimgr::jsonEsc(String(cfg.siteName)).c_str(), (unsigned)lampShow);
  server.sendHeader("Cache-Control", "no-store");
  server.send(200, "application/json", json);
}

static void sendBellList() {
  String j; j.reserve(640); j = "[";
  for (int i = 0; i < NUM_BELL_VOICES; i++) {
    if (i) j += ",";
    j += "{\"name\":\"";
    j += BELL_VOICES[i].name;
    j += "\",\"rate\":";
    j += BELL_VOICES[i].defaultRate;
    j += "}";
  }
  j += "]";
  server.send(200, "application/json", j);
}

static void sendPresetList() {
  String j; j.reserve(640); j = "[";
  for (int i = 0; i < NUM_PRESETS; i++) {
    if (i) j += ",";
    j += "\"";
    j += PRESETS[i].name;
    j += "\"";
  }
  j += "]";
  server.send(200, "application/json", j);
}

static void applyPreset(int i) {
  const Preset &p = PRESETS[i];
  cfg.preset = i;
  if (i == 0) return;  // "Custom" keeps current settings
  cfg.pattern = p.pat;   cfg.color = p.col;     cfg.fpm = p.fpm;     cfg.style = p.style;
  cfg.idleWhite = p.idle; cfg.bellType = p.btype; cfg.bellRate = p.brate;
  cfg.bellSync = p.sync; cfg.bellStopS = p.bstop; cfg.amberS = p.amber; cfg.bell = p.bell;
  cfg.tune = 100;
}

static long argClamp(const char *name, long lo, long hi, long cur) {
  if (!server.hasArg(name)) return cur;
  long v = server.arg(name).toInt();
  return v < lo ? lo : v > hi ? hi : v;
}

template <typename T>
static void updField(T &field, const char *name, long lo, long hi, bool &changed) {
  long v = argClamp(name, lo, hi, (long)field);
  if (v != (long)field) { field = (T)v; changed = true; }
}

static void handleSet() {
  touchActivity();
  if (server.hasArg("eyes")) { cfg.idleEyes = server.arg("eyes").toInt() ? 1 : 0; saveSettings(); }   // not part of a preset
  bool changed = false;
  bool presetApplied = false;
  if (server.hasArg("preset")) {
    long pi = argClamp("preset", 0, NUM_PRESETS - 1, cfg.preset);
    applyPreset((int)pi);
    changed = presetApplied = true;
  }
#define upd(f, n, lo, hi) updField(f, n, lo, hi, changed)
  upd(cfg.fpm, "fpm", 20, 120);
  upd(cfg.brightness, "bri", 10, 255);
  upd(cfg.style, "style", 0, 1);
  upd(cfg.pattern, "pat", 0, NUM_PATTERNS - 1);
  if (server.hasArg("col")) {
    String c = server.arg("col");
    c.replace("#", "");
    uint32_t v = strtoul(c.c_str(), nullptr, 16) & 0xFFFFFF;
    if (v != cfg.color) { cfg.color = v; changed = true; }
  }
  if (server.hasArg("bell")) {
    bool b = server.arg("bell").toInt() != 0;
    if (b != cfg.bell) { cfg.bell = b; changed = true; }
  }
  if (server.hasArg("btype")) {
    uint8_t old = cfg.bellType;
    upd(cfg.bellType, "btype", 0, NUM_BELL_VOICES - 1);
    // Switching voice loads that voice's natural rate unless the request also sets one.
    if (cfg.bellType != old && !server.hasArg("brate")) cfg.bellRate = BELL_VOICES[cfg.bellType].defaultRate;
  }
  upd(cfg.volume, "vol", 0, 100);
  upd(cfg.bellRate, "brate", 30, 1200);
  upd(cfg.tune, "tune", 50, 200);
  upd(cfg.bellStopS, "bstop", 0, 600);
  upd(cfg.autoOffS, "auto", 0, 3600);
  upd(cfg.trigClearS, "tclr", 0, 600);
  upd(cfg.amberS, "amber", 0, 30);
  upd(cfg.idleWhite, "idle", 0, 2);
  upd(cfg.demoMin, "demo", 0, 60);
  if (server.hasArg("sync")) {
    bool b = server.arg("sync").toInt() != 0;
    if (b != cfg.bellSync) { cfg.bellSync = b; changed = true; }
  }
#undef upd
  // A manual change after a preset marks the setup as Custom.
  bool onlyVolume = server.args() == 1 && server.hasArg("vol");  // volume isn't part of a preset
  if (changed && !presetApplied && !onlyVolume) cfg.preset = 0;
  if (changed) saveSettings();

  if (server.hasArg("mode")) {
    Mode m = (Mode)argClamp("mode", 0, 2, mode);
    if (m == MODE_OFF) stopCrossing(); else setMode(m, SRC_WEB);
  }
  if ((server.hasArg("pat") || presetApplied) && mode == MODE_FLASH) activeSinceMs = millis();  // restart sequence
  updateControl();
  sendState();
}

static void setupWeb() {
  server.on("/", HTTP_GET, [] { server.send_P(200, "text/html", INDEX_HTML); });
  server.on("/api/state", HTTP_GET, sendState);
  server.on("/api/bells", HTTP_GET, sendBellList);
  server.on("/api/presets", HTTP_GET, sendPresetList);
  server.on("/api/set", HTTP_POST, handleSet);
  server.on("/api/set", HTTP_GET, handleSet);  // convenient for curl / automation
  server.on("/api/strike", HTTP_POST, [] { strikeRequest = true; sendState(); });
  // Factory reset of the saved settings: defaults, then preset #1, crossing cleared.
  // Wi-Fi name/password come from the build (config.h / local_config.h) and are unchanged.
  server.on("/api/reset", HTTP_POST, [] { resetAllSettings(); sendState(); });
  // A train comes by (stop=1 ends it early and clears the crossing).
  server.on("/api/scene", HTTP_POST, [] {
    if (server.hasArg("stop")) stopCrossing(); else startTrainScene((int)argClamp("type", 0, NUM_TRAINS - 1, 0));
    sendState();
  });
  server.on("/api/locobell", HTTP_POST, [] { locoBellReq = true; sendState(); });
  // Restart the board (the same as unplugging it and plugging it back in). Settings, Wi-Fi, My
  // sounds and the calibration are all kept. The answer goes out first; loop() restarts a moment later.
  server.on("/api/restart", HTTP_POST, [] {
    stopCrossing();
    server.send(200, "application/json", "{\"restarting\":true}");
    restartAtMs = (millis() + 600) | 1;
  });
  // The name on the page: up to 32 characters. Plain text only: control characters and the
  // characters that mean something to HTML or JSON are dropped, and the page shows it as text.
  server.on("/api/name", HTTP_POST, [] {
    String in = server.arg("name"), out;
    in.trim();
    for (size_t i = 0; i < in.length() && out.length() < sizeof(cfg.siteName) - 1; i++) {
      const char ch = in[i];
      if ((uint8_t)ch < 0x20 || ch == '<' || ch == '>' || ch == '"' || ch == '\\' || ch == '&') continue;
      out += ch;
    }
    // do not cut a multi-byte character in half at the end
    while (out.length() && ((uint8_t)out[out.length() - 1] & 0xC0) == 0x80 && out.length() >= sizeof(cfg.siteName) - 1) out.remove(out.length() - 1);
    if (!out.length()) out = SITE_NAME;                 // empty: back to the build's name
    out.toCharArray(cfg.siteName, sizeof(cfg.siteName));
    saveSettings();
    sendState();
  });
  // What the lamps show right now: 24 LEDs x RRGGBB, as hex. The page draws its rings from this
  // while the eyes, the night-light or the calibration spot are on.
  server.on("/api/leds", HTTP_GET, [] {
    char hex[LED_COUNT * 6 + 1];
    for (int i = 0; i < LED_COUNT; i++) snprintf(hex + 6 * i, 7, "%02X%02X%02X", lastRgb[i][0], lastRgb[i][1], lastRgb[i][2]);
    server.sendHeader("Cache-Control", "no-store");
    server.send(200, "text/plain", hex);
  });
  // Wake the eyes now (they normally wait for a quiet minute); they stay 2 minutes, or until anything is pressed.
  server.on("/api/eyes", HTTP_POST, [] {
    if (mode != MODE_OFF) stopCrossing();
    sendState();
    eyesForceUntilMs = (millis() + 120000UL) | 1;      // after sendState, which counts as activity
  });
  // Eye calibration: eye=0|1 with turn=-1|1 (half an LED) or flip=1; dir=0..11 picks where the test
  // pupil points (6 = up); done=1 ends it. Each call keeps the test pupil showing for 2 minutes.
  server.on("/api/eyecal", HTTP_POST, [] {
    const int e = (int)argClamp("eye", 0, 1, 0);
    bool changed = false;
    if (server.hasArg("turn")) { cfg.ringRot[e] = (uint8_t)((cfg.ringRot[e] + 24 + argClamp("turn", -1, 1, 0)) % 24); changed = true; }
    if (server.hasArg("flip")) { cfg.ringFlip[e] ^= 1; changed = true; }
    if (server.hasArg("match")) { cfg.ringMatch = (int8_t)constrain(cfg.ringMatch + (int)argClamp("match", -1, 1, 0), -20, 20); changed = true; }
    if (server.hasArg("dir")) eyeCalDir = (uint8_t)argClamp("dir", 0, 11, 6);
    if (changed) saveSettings();
    if (server.hasArg("done")) eyeCalUntilMs = 0;
    else { if (mode != MODE_OFF) stopCrossing(); eyeCalUntilMs = (millis() + 120000UL) | 1; }
    sendState();
  });
  // Night soundscape: min=0 stops, min=15/30/60/120 starts the sleep timer, min=9999 has no limit.
  // layers=<NightLayer bits> and light=0|1 are saved and apply at once.
  server.on("/api/night", HTTP_POST, [] {
    bool changed = false;
    if (server.hasArg("layers")) { cfg.nightLayers = (uint8_t)argClamp("layers", 0, NL_ALL, cfg.nightLayers); changed = true; }
    if (server.hasArg("light")) { cfg.nightLight = argClamp("light", 0, 1, cfg.nightLight) ? 1 : 0; changed = true; }
    if (changed) saveSettings();
    if (server.hasArg("min")) {
      const long m = argClamp("min", 0, NIGHT_FOREVER, 0);
      if (m == 0) stopNight(); else startNight((uint16_t)(m > 240 ? NIGHT_FOREVER : m));
    }
    updateControl();
    sendState();
  });
  // Pick a bell: it becomes the crossing's bell and rings for 3 s so it can be heard
  server.on("/api/bell", HTTP_POST, [] {
    cfg.bellType = (uint8_t)argClamp("type", 0, NUM_BELL_VOICES - 1, cfg.bellType);
    cfg.bellRate = BELL_VOICES[cfg.bellType].defaultRate;
    cfg.bellSync = false;
    cfg.preset = 0;   // the crossing is now a custom mix
    saveSettings();
    bellSampleUntil = (millis() + 3000) | 1;
    updateControl();
    sendState();
  });
  // One-shot sounds: type = index into FX_NAMES (extra_fx.h)
  server.on("/api/fx", HTTP_POST, [] { fxReq = (int8_t)argClamp("type", 0, NUM_FX - 1, 0); sendState(); });
  server.on("/api/allaboard", HTTP_POST, [] { allAboardReq = true; sendState(); });
  server.on("/api/tune", HTTP_POST, [] { tuneReq = true; sendState(); });
  server.on("/api/trains", HTTP_GET, [] {
    String j; j.reserve(640); j = "[";
    for (int i = 0; i < NUM_TRAINS; i++) { if (i) j += ","; j += "\""; j += TRAINS[i].name; j += "\""; }
    server.send(200, "application/json", j + "]");
  });
  server.on("/api/horncalls", HTTP_GET, [] {
    String j; j.reserve(640); j = "[";
    for (int i = 0; i < NUM_HORN_CALLS; i++) { if (i) j += ","; j += "\""; j += HORN_CALLS[i].name; j += "\""; }
    server.send(200, "application/json", j + "]");
  });
  // Train horn (type=0, diesel) or steam whistle (type=1) playing horn signal `call`.
  server.on("/api/horn", HTTP_POST, [] {
    hornCallReq = (uint8_t)argClamp("call", 0, NUM_HORN_CALLS - 1, 0);
    hornKindReq = (uint8_t)(argClamp("type", 0, 3, 0) + 1);   // 0 diesel, 1 steam, 2 P3, 3 EU
    sendState();
  });
  // Wi-Fi manager (wifi_manager.h): status, scan, join, forget. The password is never sent back.
  static auto sendWifi = [] { char j[320]; wifimgr::statusJson(j, sizeof j); server.send(200, "application/json", j); };
  server.on("/api/wifi", HTTP_GET, [] { sendWifi(); });
  server.on("/wifi", HTTP_GET, [] { server.send_P(200, "text/html", WIFI_HTML); });   // setup page
  server.on("/api/wifi/scan", HTTP_GET, [] {
    server.sendHeader("Cache-Control", "no-store");
    server.send(200, "application/json", wifimgr::scanJson());
  });
  server.on("/api/wifi/save", HTTP_POST, [] {
    const String s = server.arg("ssid"), p = server.arg("pass");
    if (!wifimgr::valid(s, p)) { server.send(400, "application/json", "{\"error\":\"name 1-32 characters, password empty or 8-63\"}"); return; }
    wifimgr::join(s, p);
    sendWifi();
  });
  server.on("/api/wifi/forget", HTTP_POST, [] { wifimgr::forget(); sendWifi(); });
  // My sounds: list, play, delete, and upload (POST /api/clip?slot=N&name=..., the file is raw
  // mu-law made by the web page; anything past 5 s is dropped).
  server.on("/api/clips", HTTP_GET, sendClips);
  server.on("/api/clip/play", HTTP_POST, [] { clipReq = (int8_t)argClamp("slot", 0, NUM_CLIPS - 1, 0); sendState(); });
  server.on("/api/clip/delete", HTTP_POST, [] {
    const int slot = (int)argClamp("slot", 0, NUM_CLIPS - 1, 0);
    if (clipSlot == slot && clipState != CLIP_IDLE) { clipState = CLIP_IDLE; if (clipFile) clipFile.close(); }
    char path[12]; clipPath(path, sizeof path, slot);
    if (clipFsOk) LittleFS.remove(path);
    clipSetName(slot, "");
    sendClips();
  });
  static File upFile; static size_t upBytes = 0; static bool upOk = false;
  server.on("/api/clip", HTTP_POST, [] {
    if (!upOk) { server.send(400, "application/json", "{\"error\":\"could not save the sound\"}"); return; }
    clipSetName((int)argClamp("slot", 0, NUM_CLIPS - 1, 0), server.arg("name").length() ? server.arg("name") : String("My sound"));
    sendClips();
  }, [] {
    HTTPUpload &up = server.upload();
    if (up.status == UPLOAD_FILE_START) {
      const int slot = (int)argClamp("slot", 0, NUM_CLIPS - 1, 0);
      if (clipSlot == slot && clipState != CLIP_IDLE) { clipState = CLIP_IDLE; if (clipFile) clipFile.close(); }
      char path[12]; clipPath(path, sizeof path, slot);
      upBytes = 0;
      upOk = clipFsOk && (upFile = LittleFS.open(path, "w"));
    } else if (up.status == UPLOAD_FILE_WRITE) {
      size_t n = up.currentSize;
      if (upBytes + n > CLIP_MAX_BYTES) n = CLIP_MAX_BYTES - upBytes;       // keep the first 5 s
      if (upOk && n && upFile.write(up.buf, n) != n) upOk = false;          // storage full
      upBytes += n;
    } else if (up.status == UPLOAD_FILE_END) {
      if (upFile) upFile.close();
      upOk = upOk && upBytes > 0;
      Serial.printf("[clip] slot %d: %u bytes %s\n", (int)argClamp("slot", 0, NUM_CLIPS - 1, 0), (unsigned)upBytes, upOk ? "saved" : "FAILED");
    } else if (up.status == UPLOAD_FILE_ABORTED) {
      if (upFile) upFile.close();
      upOk = false;
    }
  });
  // Firmware update from the web page: POST /update?pw=<OTA_PASSWORD> with the .bin file. The new
  // firmware goes into the spare app slot and only runs if it arrived whole.
  static bool otaOk = false;
  server.on("/update", HTTP_POST, [] {
    server.sendHeader("Connection", "close");
    server.send(otaOk ? 200 : 400, "application/json", otaOk ? "{\"ok\":true}" : "{\"error\":\"update failed or wrong password\"}");
    if (otaOk) { delay(300); ESP.restart(); }
  }, [] {
    HTTPUpload &up = server.upload();
    if (up.status == UPLOAD_FILE_START) {
      otaOk = server.arg("pw") == OTA_PASSWORD;
      if (!otaOk) { Serial.println("[ota] web update refused: wrong password"); return; }
      quietDownForUpdate();
      Serial.printf("[ota] web update: %s\n", up.filename.c_str());
      otaOk = Update.begin(UPDATE_SIZE_UNKNOWN);
    } else if (up.status == UPLOAD_FILE_WRITE) {
      if (otaOk && Update.write(up.buf, up.currentSize) != up.currentSize) otaOk = false;
    } else if (up.status == UPLOAD_FILE_END) {
      if (otaOk) otaOk = Update.end(true);
      if (!otaOk) quietForUpdate = false;
      Serial.printf("[ota] web update %s (%u bytes)\n", otaOk ? "done" : "FAILED", (unsigned)up.totalSize);
    } else if (up.status == UPLOAD_FILE_ABORTED) {
      if (otaOk) Update.abort();
      otaOk = false; quietForUpdate = false;
    }
  });
  // Captive portal: while the crossing's own Wi-Fi is on, any other address (a phone checking for
  // internet, or a typed web address) is sent to the crossing's page.
  server.onNotFound([] {
    if (wifimgr::apOn && server.hostHeader() != wifimgr::AP_IP.toString()) {
      // Not on a home Wi-Fi: greet the phone with the Wi-Fi setup page, as WLED does. The page
      // itself goes on to the play page if no Wi-Fi network is in range.
      server.sendHeader("Location", wifimgr::connected() ? "http://192.168.4.1/" : "http://192.168.4.1/wifi");
      server.send(302, "text/plain", "");
      return;
    }
    server.send(404, "text/plain", "not found");
  });
  server.begin();
}

// ---------------------------------------------------------------------------
void setup() {
  Serial.begin(115200);
  delay(200);
  Serial.println("\n[xing] Railroad crossing starting");

#if AMP_CTRL_PIN >= 0
  pinMode(AMP_CTRL_PIN, OUTPUT);
  digitalWrite(AMP_CTRL_PIN, LOW);
#endif
#if TRIGGER_PIN >= 0
  pinMode(TRIGGER_PIN, INPUT_PULLUP);
#endif
#if PAD_CLOCK_PIN >= 0
  pinMode(PAD_CLOCK_PIN, OUTPUT); digitalWrite(PAD_CLOCK_PIN, LOW);
  pinMode(PAD_LATCH_PIN, OUTPUT); digitalWrite(PAD_LATCH_PIN, LOW);
  pinMode(PAD_DATA_PIN, INPUT_PULLUP);
#endif
#if BUTTON_POWER_PIN >= 0
  pinMode(BUTTON_POWER_PIN, INPUT_PULLUP);
#endif
#if BUTTON_PATTERN_PIN >= 0
  pinMode(BUTTON_PATTERN_PIN, INPUT_PULLUP);
#endif

  loadSettings();

  strip.begin();
  strip.clear();
  strip.show();

  i2sInit();
  updateControl();
  {  // Boot check: worse than anything that can really happen (sounds take turns, see
     // AudioEngine): a freight train passing with horn and bells, plus an effect and the voice.
    engine.init();
    bellRinging = true; sceneReq = 0;
    engine.block(); engine.bell.toStrike = 0;
    fxStart(engine.fx, FX_COUPLE); voiceText = ALL_ABOARD_SPEECH; voiceReq = true;
    engine.mix();
    engine.scene.n = (uint32_t)(17.5f * AUDIO_SAMPLE_RATE);
    hornStart(engine.horn, 1, SCENE_HORN);
#ifdef AUDIO_PROFILE
    {
      volatile float sink = 0; uint32_t t0;
      #define PROF(name, expr) t0 = ESP.getCycleCount(); for (int i = 0; i < 1024; i++) sink = (float)(expr); \
        Serial.printf("[prof] %-8s %4u cycles\n", name, (unsigned)((ESP.getCycleCount() - t0) / 1024));
      PROF("bell", engine.bell.step(engine.rng)) PROF("horn", hornSample(engine.horn, engine.rng, 1.0f))
      PROF("scene", sceneSample(engine.scene, engine.horn, engine.rng))
      PROF("engbell", locoBellSample(engine.loco, LOCO_BELL, engine.rng, 1.0f, true))
      PROF("voice", voiceSample(engine.voice, engine.rng)) PROF("effect", fxSample(engine.fx, engine.rng))
      PROF("output", engine.outStage.out(2.0f * lutSin(i * 90000000u), 0.6f))
      Serial.printf("[prof] budget %u cycles\n", (unsigned)(240000000 / AUDIO_SAMPLE_RATE));
    }
#endif
    uint32_t took[24], worst = 0, sum = 0;
    for (int b = 0; b < 24; b++) {
      const uint32_t t0 = micros();
      for (int i = 0; i < 256; i++) engine.step();
      took[b] = micros() - t0; sum += took[b]; worst = max(worst, took[b]);
    }
    const float blockUs = 256.0f * 1e6f / AUDIO_SAMPLE_RATE;
#ifdef AUDIO_PROFILE
    for (int b = 0; b < 24; b++) Serial.printf("%s%.0f", b ? " " : "[prof] blocks %: ", 100.0f * took[b] / blockUs);
    Serial.println();
#endif
    Serial.printf("[audio] %d Hz, busiest mix uses %.0f%% of one core (worst block %.0f%%), free memory %u KB\n",
                  AUDIO_SAMPLE_RATE, 100.0f * sum / 24 / blockUs, 100.0f * worst / blockUs, (unsigned)(ESP.getFreeHeap() / 1024));
    engine = AudioEngine(); hornEchoClear();
    sceneActive = false; sceneDone = false; sceneType = -1; scenePhase = 0; bellRinging = false;
    engine.init();
  }
  xTaskCreatePinnedToCore(audioTask, "bell", 8192, nullptr, 5, nullptr, 0);

  // Files for My sounds. The first start formats the partition, which takes a few seconds.
  clipFsOk = clipInit() && LittleFS.begin(true);
  Serial.printf("[clip] storage %s, %u KB free\n", clipFsOk ? "ready" : "NOT available",
                clipFsOk ? (unsigned)((LittleFS.totalBytes() - LittleFS.usedBytes()) / 1024) : 0);
  wifimgr::setup();
  // Updates over Wi-Fi (arduino-esp32 ArduinoOTA, PlatformIO upload_protocol = espota). The
  // default partition table has two app slots, so a failed or cut-off update leaves the old
  // firmware running. mDNS is left to the Wi-Fi manager.
  ArduinoOTA.setHostname(MDNS_NAME);
  ArduinoOTA.setPassword(OTA_PASSWORD);
  ArduinoOTA.setMdnsEnabled(false);
  ArduinoOTA.onStart([] { quietDownForUpdate(); Serial.println("[ota] update starting"); });
  ArduinoOTA.onEnd([] { Serial.println("[ota] update done, restarting"); });
  ArduinoOTA.onError([](ota_error_t e) { quietForUpdate = false; Serial.printf("[ota] update failed (%u)\n", (unsigned)e); });
  ArduinoOTA.begin();  setupWeb();
}

void loop() {
  static uint32_t lastFrameUs = micros();
  server.handleClient();
  if (restartAtMs && (int32_t)(millis() - restartAtMs) >= 0) { quietDownForUpdate(); delay(150); ESP.restart(); }
  wifimgr::loop(millis());
  ArduinoOTA.handle();
  clipService();
  updateControl();

  uint32_t nowUs = micros();
  if (nowUs - lastFrameUs >= 10000 && !quietForUpdate) {  // 100 Hz render
    float dt = (nowUs - lastFrameUs) / 1e6f;
    lastFrameUs = nowUs;
    renderLights(dt);
  }
  delay(1);
}
