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
#include <Adafruit_NeoPixel.h>
#include <driver/i2s.h>
#include <math.h>

#include "config.h"
#include "bells.h"
#include "web_page.h"

// ---------------------------------------------------------------------------
// Settings (persisted in NVS) and runtime state
// ---------------------------------------------------------------------------
enum Mode : uint8_t { MODE_OFF = 0, MODE_FLASH = 1, MODE_STEADY = 2 };
enum Source : uint8_t { SRC_NONE = 0, SRC_WEB = 1, SRC_TRIGGER = 2, SRC_BUTTON = 3, SRC_TRAIN = 4 };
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

// Shared with the audio task (aligned word writes from loop, reads from the audio task)
static volatile bool     bellRinging = false;
static volatile uint32_t bellIntervalSamples = AUDIO_SAMPLE_RATE / 2;
static volatile float    bellGain = 0.2f;
static volatile float    bellTune = 1.0f;
static volatile uint8_t  bellVoice = 0;
static volatile bool     strikeRequest = false;

static String apSsid;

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
  prefs.end();
  if (cfg.preset >= NUM_PRESETS) cfg.preset = 0;
  if (cfg.idleWhite > 2) cfg.idleWhite = 0;
  if (cfg.pattern >= NUM_PATTERNS) cfg.pattern = 0;
  if (cfg.bellType >= NUM_BELL_VOICES) cfg.bellType = 0;
  if (cfg.fpm < 20 || cfg.fpm > 120) cfg.fpm = 45;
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
#define SINE_BITS 11
#define SINE_SIZE (1 << SINE_BITS)
static float sineLut[SINE_SIZE];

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

static inline uint32_t lcg(uint32_t &s) { s = s * 1664525u + 1013904223u; return s; }
static inline float rand01(uint32_t &s) { return ((lcg(s) >> 8) & 0xFFFF) / 65535.0f; }

#include "train_fx.h"
#include "extra_fx.h"

static void audioTask(void *) {
  const int FRAMES = 256;
  static int16_t buf[FRAMES * 2];

  uint32_t phase[6] = {0};
  float env[6] = {0};
  float decayMul[6] = {0};
  float clickEnv = 0.0f, clickMul = 0.0f;
  uint32_t rng = 0x12345678;

  uint8_t curVoice = 0xFF;
  uint32_t samplesToStrike = 0, bounceIn = 0;
  float bounceLevel = 0.0f;
  uint32_t lfoPhase = 0;      // yodel warble
  float contEnv = 0.0f;       // yodel on/off ramp
  uint32_t silentSamples = 0;
  bool ampOn = false;
  float limGain = 1.0f;
  const float limRelease = 1.0f - expf(-1.0f / (0.150f * AUDIO_SAMPLE_RATE));
  const uint32_t ampOffAfter = AUDIO_SAMPLE_RATE / 2;
  // static: keeps these (~400 bytes) off this task's stack
  static HornState horn;
  static LocoBell  loco;
  static Scene     scene;
  static Voice     voice;
  static Fx        fx;
  uint32_t locoManualLeft = 0;   // samples left of a manual locomotive-bell ring
  uint32_t whistleIn = 0;        // samples until the "All aboard!" whistle follows the voice
  float    fade = 1.0f;          // OFF: master fade-out, then everything is reset
  bool     fading = false;

  for (;;) {
    const uint8_t vi = bellVoice < NUM_BELL_VOICES ? bellVoice : 0;
    const BellVoice &V = BELL_VOICES[vi];
    if (vi != curVoice) {
      curVoice = vi;
      for (int p = 0; p < 6; p++) decayMul[p] = expf(-1.0f / (V.p[p].decay * AUDIO_SAMPLE_RATE));
      clickMul = expf(-1.0f / (V.clickDecayS * AUDIO_SAMPLE_RATE));
    }
    const float base = V.baseHz * bellTune;
    const float gain = bellGain * V.level;
    const bool ringing = bellRinging;
    const uint32_t interval = bellIntervalSamples;

    const float kPhase = 4294967296.0f / AUDIO_SAMPLE_RATE;
    const uint32_t lfoInc = (uint32_t)(4294967296.0 / (interval ? interval : 1));
    uint32_t inc[6];
    float pAmp[6];  // partial levels, muted above ~0.45 fs so high tune settings cannot alias
    for (int p = 0; p < V.n; p++) {
      float hz = base * V.p[p].ratio;
      inc[p] = (uint32_t)((double)hz * 4294967296.0 / AUDIO_SAMPLE_RATE);
      pAmp[p] = hz < 0.45f * AUDIO_SAMPLE_RATE ? V.p[p].amp : 0.0f;
    }

    if (hornKindReq) {  // web horn / whistle request (call index set first)
      uint8_t call = hornCallReq < NUM_HORN_CALLS ? hornCallReq : 0;
      hornStart(horn, hornKindReq, HORN_CALLS[call].ms);
      hornKindReq = 0;
    }
    if (locoBellReq) { locoBellReq = false; locoManualLeft = 8 * AUDIO_SAMPLE_RATE; }
    if (allAboardReq) { allAboardReq = false; voiceReq = true; whistleIn = (uint32_t)(1.35f * AUDIO_SAMPLE_RATE); }
    if (fxReq >= 0) { fxStart(fx, fxReq); fxReq = -1; }
    if (silenceAll) { silenceAll = false; fading = true; }

    float peak = 0.0f;
    for (int i = 0; i < FRAMES; i++) {
      float s = 0.0f;

      if (V.cmod) {
        // "Test bell" plays two seconds of a continuous voice.
        if (strikeRequest) { strikeRequest = false; samplesToStrike = 2 * AUDIO_SAMPLE_RATE; }
        if (samplesToStrike) samplesToStrike--;
        const float tgt = (ringing || samplesToStrike) ? 1.0f : 0.0f;
        contEnv += (tgt - contEnv) * 0.002f;  // ~20 ms ramp, no clicks
        lfoPhase += lfoInc;
        float lfo = sineLut[lfoPhase >> (32 - SINE_BITS)];
        float f = base, gate = 1.0f;
        if (V.cmod == 1) {         // yodel: soft-square switch between two pitches
          float sw = lfo * 6.0f; if (sw > 1) sw = 1; if (sw < -1) sw = -1;
          f = base * (1.2f + 0.2f * sw);
        } else if (V.cmod == 2) {  // pulsed beeps: on for half of each cycle, soft edges
          gate = lfo * 8.0f; if (gate > 1) gate = 1; if (gate < 0) gate = 0;
        } else {                   // wail: slow sine sweep
          f = base * (1.3f + 0.3f * lfo);
        }
        for (int p = 0; p < V.n; p++) {
          uint32_t pinc = (uint32_t)(f * V.p[p].ratio * kPhase);  // float: no soft-double per sample
          s += pAmp[p] * sineLut[phase[p] >> (32 - SINE_BITS)];
          phase[p] += pinc;
        }
        s *= contEnv * gate;
      } else {
        bool strike = false;
        float strikeLevel = 1.0f;
        if (strikeRequest) { strikeRequest = false; strike = true; }
        if (ringing) {
          if (samplesToStrike == 0) {
            strike = true;
            float j = 1.0f + V.jitter * (2.0f * rand01(rng) - 1.0f);
            samplesToStrike = (uint32_t)(interval * j);
          }
          samplesToStrike--;
        } else {
          samplesToStrike = 0;  // first strike lands immediately on activation
        }
        if (bounceIn && --bounceIn == 0) { strike = true; strikeLevel = bounceLevel; }

        if (strike) {
          float vary = strikeLevel * (0.9f + 0.2f * rand01(rng));  // ±10 % hammer variation
          for (int p = 0; p < V.n; p++) {
            float a = pAmp[p] * vary;
            env[p] = strikeLevel < 1.0f ? env[p] + a : a;  // a bounce adds to the ring
          }
          clickEnv = V.clickAmp * vary;
          if (strikeLevel >= 1.0f && V.bounceDelayS > 0) {
            bounceIn = (uint32_t)(V.bounceDelayS * AUDIO_SAMPLE_RATE * (0.85f + 0.3f * rand01(rng)));
            bounceLevel = V.bounceAmp;
          }
        }

        for (int p = 0; p < V.n; p++) {
          if (env[p] > 1e-4f) {
            s += env[p] * sineLut[phase[p] >> (32 - SINE_BITS)];
            env[p] *= decayMul[p];
          } else {
            env[p] = 0.0f;
          }
          phase[p] += inc[p];
        }
        if (clickEnv > 1e-4f) {
          s += clickEnv * (((int32_t)(lcg(rng) >> 16) - 32768) / 32768.0f);
          clickEnv *= clickMul;
        }
      }

      // Peak limiter: instant gain reduction to the ceiling, ~150 ms release. Prevents clipping,
      // which would push a bridge-tied 4 ohm load well past the speaker's rating.
      s *= gain;
      if (whistleIn && --whistleIn == 0) hornStart(horn, 5, ALL_ABOARD);
      {  // train effects share the bell's volume control
        const float sc = sceneSample(scene, horn, rng);
        const float hp = scene.on ? scene.pitch : 1.0f, hg = scene.on ? scene.gain : 1.0f;
        const float h = hornSample(horn, rng, hp) * hg;
        if (locoManualLeft) locoManualLeft--;
        const uint8_t bv = scene.on ? TRAINS[scene.type].bellVoice : (uint8_t)LOCO_BELL;
        const float lb = bv == 0xFF ? 0.0f
                       : locoBellSample(loco, bv, rng, hp, scene.bellOn || locoManualLeft) * hg;
        // Weights set so that, at closest approach, horn and passing train are about as loud
        // as the crossing bell (rendered with tools/bell-analysis/host_render.cpp).
        // While the train passes, the crossing bell is ducked up to ~6 dB under it.
        if (scene.on) s *= 1.0f - 0.5f * fminf(1.0f, scene.rumble);
        s += (8.0f * h + 3.0f * lb + 5.0f * sc + VOICE_GAIN * voiceSample(voice, rng)
              + FX_GAIN * fxSample(fx, rng)) * bellGain;
      }
      if (fading) {   // OFF pressed: fade everything out over ~30 ms, then silence every source
        s *= fade;
        fade -= 1.0f / (0.03f * AUDIO_SAMPLE_RATE);
        if (fade <= 0.0f) {
          fade = 1.0f; fading = false;
          horn = HornState(); loco = LocoBell(); voice = Voice(); fx = Fx(); scene.on = false;
          locoManualLeft = 0; whistleIn = 0;
          for (int p = 0; p < 6; p++) env[p] = 0.0f;
          clickEnv = 0.0f; bounceIn = 0; samplesToStrike = 0; contEnv = 0.0f; strikeRequest = false;
        }
      }
      float as = fabsf(s) * limGain;
      if (as > OUTPUT_CEILING) limGain = OUTPUT_CEILING / fabsf(s);
      s *= limGain;
      limGain += (1.0f - limGain) * limRelease;
      if (s > OUTPUT_CEILING) s = OUTPUT_CEILING;      // belt and braces
      if (s < -OUTPUT_CEILING) s = -OUTPUT_CEILING;
      float a = fabsf(s);
      if (a > peak) peak = a;
      int16_t v = (int16_t)(s * 32767.0f);
      buf[2 * i] = v;
      buf[2 * i + 1] = v;
    }

    // Amp power management: wake on sound, shut down after sustained silence.
    if (peak > 0.0005f) {
      silentSamples = 0;
      if (!ampOn) { ampEnable(true); ampOn = true; }
    } else {
      silentSamples += FRAMES;
      if (ampOn && silentSamples > ampOffAfter) { ampEnable(false); ampOn = false; }
    }

    size_t written;
    i2s_write(I2S_NUM_0, buf, sizeof(buf), &written, portMAX_DELAY);
  }
}

// ---------------------------------------------------------------------------
// Lights
// ---------------------------------------------------------------------------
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

  // LED style is instant (except the sweep, which needs a short tail); incandescent
  // models a filament: faster warm-up than cool-down.
  const float tauRise = cfg.style ? 0.045f : (perLed ? 0.010f : 0.0f);
  const float tauFall = cfg.style ? 0.110f : (perLed ? 0.060f : 0.0f);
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
    float warm = cfg.style ? (0.55f + 0.45f * ledLevel[i]) : 1.0f;
    if (whiteAspect && isWhiteLed(i)) {
      const float wr = (MOON_WHITE >> 16) & 0xFF, wg = (MOON_WHITE >> 8) & 0xFF, wb = MOON_WHITE & 0xFF;
      pr[i] = wr * lv; pg[i] = wg * lv; pb[i] = wb * lv;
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

  for (int i = 0; i < LED_COUNT; i++)
    strip.setPixelColor(i, (uint8_t)lroundf(pr[i] * scale), (uint8_t)lroundf(pg[i] * scale),
                        (uint8_t)lroundf(pb[i] * scale));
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

static uint32_t nextDemoMs = 0;   // auto demo: when the next train comes (0 = re-arm)

// OFF: the crossing clears and every sound stops (train, horns, whistles, bells, voice).
// It also restarts the auto-demo wait, so a demo train doesn't arrive right after OFF.
static void stopCrossing() {
  if (sceneActive) sceneCancel = true;
  silenceAll = true;
  setMode(MODE_OFF, SRC_NONE);
  nextDemoMs = 0;
}

static void updateButtons(uint32_t now) {
  switch (buttonEvent(btnPower, now)) {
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
  switch (buttonEvent(btnPattern, now)) {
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
  // Sync: one strike per lamp flash; the wig-wag sweep strikes at each end of its swing.
  uint16_t rate = cfg.bellSync ? (cfg.pattern == PAT_SWEEP ? cfg.fpm * 2 : cfg.fpm)
                               : (cfg.bellRate ? cfg.bellRate : 120);
  bellIntervalSamples = (uint32_t)AUDIO_SAMPLE_RATE * 60UL / rate;
  float v = cfg.volume / 100.0f;
  bellGain = v * v * 0.6f;  // squared for a perceptual taper; headroom for summed partials
  bellTune = cfg.tune / 100.0f;
  bellVoice = cfg.bellType;
}

// ---------------------------------------------------------------------------
// Web server
// ---------------------------------------------------------------------------
static const char *srcName(Source s) {
  return s == SRC_WEB ? "web" : s == SRC_TRIGGER ? "trigger" : s == SRC_BUTTON ? "button" :
         s == SRC_TRAIN ? "train" : "none";
}

static void sendState() {
  uint32_t now = millis();
  String staIp = WiFi.status() == WL_CONNECTED ? WiFi.localIP().toString() : "";
  char json[1024];
  snprintf(json, sizeof(json),
    "{\"mode\":%u,\"src\":\"%s\",\"elapsed_ms\":%lu,\"ringing\":%s,"
    "\"fpm\":%u,\"bri\":%u,\"style\":%u,\"pat\":%u,\"col\":\"#%06lX\","
    "\"bell\":%u,\"btype\":%u,\"vol\":%u,\"brate\":%u,\"tune\":%u,"
    "\"bstop\":%u,\"auto\":%u,\"tclr\":%u,\"amber\":%u,\"led_ma\":%u,\"plim\":%s,"
    "\"idle\":%u,\"sync\":%u,\"preset\":%u,\"demo\":%u,\"train\":%s,\"ttype\":%d,\"tphase\":%u,"
    "\"ap\":\"%s\",\"apip\":\"%s\",\"staip\":\"%s\"}",
    (unsigned)mode, srcName(source),
    (unsigned long)(mode ? now - activeSinceMs : 0), bellRinging ? "true" : "false",
    cfg.fpm, cfg.brightness, cfg.style, cfg.pattern, (unsigned long)(cfg.color & 0xFFFFFF),
    cfg.bell ? 1 : 0, cfg.bellType, cfg.volume, cfg.bellRate, cfg.tune,
    cfg.bellStopS, cfg.autoOffS, cfg.trigClearS, cfg.amberS,
    (unsigned)ledEstMa, ledPowerLimited ? "true" : "false",
    cfg.idleWhite, cfg.bellSync ? 1 : 0, cfg.preset, cfg.demoMin, sceneActive ? "true" : "false", (int)sceneType, (unsigned)scenePhase,
    apSsid.c_str(), WiFi.softAPIP().toString().c_str(), staIp.c_str());
  server.sendHeader("Cache-Control", "no-store");
  server.send(200, "application/json", json);
}

static void sendBellList() {
  String j = "[";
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
  String j = "[";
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
  server.on("/api/reset", HTTP_POST, [] {
    cfg = Settings();
    applyPreset(1);
    saveSettings();
    setMode(MODE_OFF, SRC_NONE);
    Serial.println("[xing] settings reset to defaults");
    updateControl();
    sendState();
  });
  // A train comes by (stop=1 ends it early and clears the crossing).
  server.on("/api/scene", HTTP_POST, [] {
    if (server.hasArg("stop")) stopCrossing(); else startTrainScene((int)argClamp("type", 0, NUM_TRAINS - 1, 0));
    sendState();
  });
  server.on("/api/locobell", HTTP_POST, [] { locoBellReq = true; sendState(); });
  // One-shot sounds: type = index into FX_NAMES (extra_fx.h)
  server.on("/api/fx", HTTP_POST, [] { fxReq = (int8_t)argClamp("type", 0, NUM_FX - 1, 0); sendState(); });
  server.on("/api/allaboard", HTTP_POST, [] { allAboardReq = true; sendState(); });
  server.on("/api/trains", HTTP_GET, [] {
    String j = "[";
    for (int i = 0; i < NUM_TRAINS; i++) { if (i) j += ","; j += "\""; j += TRAINS[i].name; j += "\""; }
    server.send(200, "application/json", j + "]");
  });
  server.on("/api/horncalls", HTTP_GET, [] {
    String j = "[";
    for (int i = 0; i < NUM_HORN_CALLS; i++) { if (i) j += ","; j += "\""; j += HORN_CALLS[i].name; j += "\""; }
    server.send(200, "application/json", j + "]");
  });
  // Train horn (type=0, diesel) or steam whistle (type=1) playing horn signal `call`.
  server.on("/api/horn", HTTP_POST, [] {
    hornCallReq = (uint8_t)argClamp("call", 0, NUM_HORN_CALLS - 1, 0);
    hornKindReq = (uint8_t)(argClamp("type", 0, 3, 0) + 1);   // 0 diesel, 1 steam, 2 P3, 3 EU
    sendState();
  });
  server.onNotFound([] { server.send(404, "text/plain", "not found"); });
  server.begin();
}

static void setupWifi() {
  uint8_t mac[6];
  WiFi.macAddress(mac);
  char suffix[8];
  snprintf(suffix, sizeof(suffix), "%02X%02X", mac[4], mac[5]);
  apSsid = String(AP_SSID_PREFIX) + suffix;

  bool useSta = strlen(STA_SSID) > 0;
  WiFi.mode(useSta ? WIFI_AP_STA : WIFI_AP);
  WiFi.softAP(apSsid.c_str(), AP_PASSWORD);
  Serial.printf("[wifi] AP %s  http://%s/\n", apSsid.c_str(), WiFi.softAPIP().toString().c_str());

  if (useSta) {
    WiFi.begin(STA_SSID, STA_PASSWORD);
    uint32_t t = millis();
    while (WiFi.status() != WL_CONNECTED && millis() - t < 10000) delay(200);
    if (WiFi.status() == WL_CONNECTED)
      Serial.printf("[wifi] STA %s  http://%s/\n", STA_SSID, WiFi.localIP().toString().c_str());
    else
      Serial.println("[wifi] STA connect timed out; AP still available");
  }
  if (MDNS.begin(MDNS_NAME)) MDNS.addService("http", "tcp", 80);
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
#if BUTTON_POWER_PIN >= 0
  pinMode(BUTTON_POWER_PIN, INPUT_PULLUP);
#endif
#if BUTTON_PATTERN_PIN >= 0
  pinMode(BUTTON_PATTERN_PIN, INPUT_PULLUP);
#endif

  for (int i = 0; i < SINE_SIZE; i++) sineLut[i] = sinf(2.0f * (float)M_PI * i / SINE_SIZE);

  loadSettings();

  strip.begin();
  strip.clear();
  strip.show();

  i2sInit();
  updateControl();
  {  // how much of the CPU the busiest one-shot sound needs, for the boot log
    static Fx test; uint32_t rng = 1, worst = 0; volatile float sink = 0;
    for (int k = FX_GRIND; k <= FX_DIESEL; k++) {
      fxStart(test, (int8_t)k);
      const uint32_t t0 = micros();
      for (int i = 0; i < 1024; i++) sink = sink + fxSample(test, rng);
      worst = max(worst, (uint32_t)(micros() - t0));
    }
    Serial.printf("[audio] busiest effect uses %.1f%% of one core\n",
                  100.0f * worst / (1024.0f * 1e6f / AUDIO_SAMPLE_RATE));
  }
  xTaskCreatePinnedToCore(audioTask, "bell", 8192, nullptr, 5, nullptr, 0);

  setupWifi();
  setupWeb();
}

void loop() {
  static uint32_t lastFrameUs = micros();
  server.handleClient();
  updateControl();

  uint32_t nowUs = micros();
  if (nowUs - lastFrameUs >= 10000) {  // 100 Hz render
    float dt = (nowUs - lastFrameUs) / 1e6f;
    lastFrameUs = nowUs;
    renderLights(dt);
  }
  delay(1);
}
