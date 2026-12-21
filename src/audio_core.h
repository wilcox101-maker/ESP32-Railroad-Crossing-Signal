#pragma once
// Shared audio building blocks: sine table, noise, rate scaling and the output stage.
// Compiled into the firmware and into tools/bell-analysis/host_render.cpp.
#include <math.h>
#include <stdint.h>

// The per-sample code runs from internal RAM: from flash it kept missing the cache and ran
// about three times slower whenever several sounds played together.
#ifdef ARDUINO
#include <esp_attr.h>
#define HOT IRAM_ATTR
#else
#define HOT
#endif

// ---------------------------------------------------------------------------
// Sine: 2048-point table with linear interpolation. phase = full 32-bit turn.
// ---------------------------------------------------------------------------
#define SINE_BITS 11
#define SINE_SIZE (1 << SINE_BITS)
static float sineLut[SINE_SIZE + 1];
static void audioCoreInit() {
  for (int i = 0; i <= SINE_SIZE; i++) sineLut[i] = sinf(2.0f * 3.14159265f * i / SINE_SIZE);
}
static inline float lutSin(uint32_t ph) {
  const uint32_t i = ph >> (32 - SINE_BITS);
  const float f = (float)(ph & ((1u << (32 - SINE_BITS)) - 1)) * (1.0f / (1u << (32 - SINE_BITS)));
  return sineLut[i] + (sineLut[i + 1] - sineLut[i]) * f;
}

// The per-sample constants in the effects were tuned at 22.05 kHz. These keep the same
// time constants and cut-offs at any sample rate (folded at compile time for literals).
#define RATE_SCALE (AUDIO_SAMPLE_RATE / 22050.0f)
#define K_LP(c) ((float)(1.0 - __builtin_pow(1.0 - (double)(c), 22050.0 / AUDIO_SAMPLE_RATE)))
#define K_DK(m) ((float)__builtin_pow((double)(m), 22050.0 / AUDIO_SAMPLE_RATE))

static inline uint32_t lcg(uint32_t &s) { s = s * 1664525u + 1013904223u; return s; }
static inline float rand01(uint32_t &s) { return ((lcg(s) >> 8) & 0xFFFF) / 65535.0f; }
// White noise with the same loudness per hertz at any sample rate
static float noiseGain = 1.0f;
static inline float noise1(uint32_t &s) { return ((int32_t)(lcg(s) >> 16) - 32768) * noiseGain; }
static void noiseInit() { noiseGain = sqrtf(RATE_SCALE) / 32768.0f; }

static inline int16_t echoPack(float v, float scale) {
  v *= scale; return (int16_t)(v > 32767.0f ? 32767.0f : v < -32767.0f ? -32767.0f : v);
}

// ---------------------------------------------------------------------------
// Output stage: high-pass -> look-ahead limiter -> volume -> dither -> 16 bits.
//  * High-pass at 120 Hz: the small speaker cannot reproduce lower, it only wastes power.
//  * The limiter sees each peak 4 ms early and eases the gain down before it arrives, then
//    holds for 80 ms. The earlier design cut the gain instantly on every cycle of a loud
//    horn, which distorted it by about 10 %.
//  * Volume comes AFTER the limiter, so quality is the same at every volume setting.
//  * Dither with noise shaping keeps quiet sounds smooth.
// The output can never exceed OUTPUT_CEILING * volume (speaker protection).
// ---------------------------------------------------------------------------
#define LIM_L 128              // look-ahead in samples: 4 ms (a power of two; see >> 7)
#ifndef LIM_OVER               // chosen from a sweep of settings on the PC renders
#define LIM_OVER 1.1f
#define LIM_KNEE 0.9f
#define LIM_REL 0.5f           // s
#define LIM_HOLD 80            // ms
#endif
#define LIM_TOP (LIM_OVER * OUTPUT_CEILING)   // the limiter aims here; brief peaks above are rounded
static inline float softTop(float y) {     // straight up to 90 %, then a smooth shoulder below 100 %
  const float u = fabsf(y) * (1.0f / OUTPUT_CEILING);
  if (u <= LIM_KNEE) return y;
  const float t = (u - LIM_KNEE) * (1.0f / (1.0f - LIM_KNEE));
  const float r = OUTPUT_CEILING * (LIM_KNEE + (1.0f - LIM_KNEE) * t / (1.0f + t));
  return y < 0 ? -r : r;
}
namespace {   // internal linkage: HOT members need it to link into internal RAM
struct OutStage {
  float b0, b1, a1, a2, z1 = 0, z2 = 0;                 // high-pass
  float env = 1.0f, gain = 1.0f, rel, volK, vol = 0.0f;
  uint32_t hold = 0, holdN;
  float dqV[LIM_L]; uint32_t dqT[LIM_L]; int dqH = 0, dqC = 0;   // sliding minimum
  uint32_t box[LIM_L]; uint32_t sum;                             // moving average, exact
  float dly[LIM_L]; uint32_t n = 0;
  float e1 = 0.0f; uint32_t rng = 0xBEEF;

  void init() {
    const float w = 2.0f * 3.14159265f * 120.0f / AUDIO_SAMPLE_RATE, al = sinf(w) * 0.70710678f, a0 = 1.0f + al;
    b0 = (1.0f + cosf(w)) * 0.5f / a0; b1 = -2.0f * b0; a1 = -2.0f * cosf(w) / a0; a2 = (1.0f - al) / a0;
    rel = 1.0f - expf(-1.0f / (LIM_REL * AUDIO_SAMPLE_RATE));
    volK = 1.0f - expf(-1.0f / (0.015f * AUDIO_SAMPLE_RATE));
    holdN = AUDIO_SAMPLE_RATE * LIM_HOLD / 1000;
    for (int i = 0; i < LIM_L; i++) { box[i] = 16777215u; dly[i] = 0.0f; }
    sum = 16777215u * LIM_L;
  }
  HOT float limit(float x) {
    float y = b0 * x + z1; z1 = b1 * x - a1 * y + z2; z2 = b0 * x - a2 * y; x = y;
    const float a = fabsf(x);
    if (a * env > LIM_TOP) { env = LIM_TOP / a; hold = holdN; }    // divide only on a new peak
    else if (hold) hold--;
    else { env += (1.0f - env) * rel; if (a * env > LIM_TOP) env = LIM_TOP / a; }
    // minimum of the last LIM_L gains, then their average: reaches the target exactly in time
    if (dqC && n - dqT[dqH] >= LIM_L) { dqH = (dqH + 1) & (LIM_L - 1); dqC--; }
    while (dqC && dqV[(dqH + dqC - 1) & (LIM_L - 1)] >= env) dqC--;
    dqV[(dqH + dqC) & (LIM_L - 1)] = env; dqT[(dqH + dqC) & (LIM_L - 1)] = n; dqC++;
    const uint32_t i = n++ & (LIM_L - 1);
    const uint32_t q = (uint32_t)(dqV[dqH] * 16777215.0f);
    sum += q - box[i]; box[i] = q;
    dly[i] = x;
    gain = (float)(sum >> 7) * (1.0f / 16777215.0f);
    return softTop(dly[(i + 1) & (LIM_L - 1)] * gain);     // LIM_L - 1 samples ago
  }  HOT int16_t out(float x, float volume) {
    vol += (volume - vol) * volK;
    float s = limit(x) * vol * 32767.0f;
    if (fabsf(s) < 0.02f) { e1 = 0.0f; return 0; }       // true silence, so the amp can sleep
    const float want = s - e1;                            // push rounding noise up in pitch
    const float tpdf = ((float)(lcg(rng) >> 16) - (float)(lcg(rng) >> 16)) * (1.0f / 65536.0f);
    const float r = (float)((int32_t)(want + tpdf + 32768.5f) - 32768);   // fast floor
    e1 = r - want; if (e1 > 1.5f) e1 = 1.5f; if (e1 < -1.5f) e1 = -1.5f;
    return (int16_t)(r > 32767.0f ? 32767.0f : r < -32767.0f ? -32767.0f : r);
  }
};
}  // namespace
