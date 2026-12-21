#pragma once
// One-shot train sounds for the "Make a sound!" buttons, all synthesised (no samples).
// Which numbers are sourced and which are choices: docs/history-and-accuracy.md.
// Included from main.cpp after train_fx.h (uses sineLut, lcg(), rand01(), noise1()).

enum FxKind : int8_t { FX_CHOO = 0, FX_AIR, FX_SQUEAL, FX_CLACK, FX_COUPLE, FX_DIESEL, FX_CHIME, NUM_FX };
static const char *const FX_NAMES[NUM_FX] = {
  "Choo-choo", "Air brakes", "Squeaky brakes", "Clickety-clack", "Coupling cars", "Diesel engine", "Station chime"};
static const float FX_SECONDS[NUM_FX] = {8.0f, 2.2f, 3.0f, 6.0f, 1.6f, 7.0f, 2.8f};
// Loudness trims, set from PC renders so every button is about equally loud.
static const float FX_LEVEL[NUM_FX] = {1.45f, 0.87f, 0.50f, 1.04f, 1.30f, 0.57f, 0.70f};
#define FX_GAIN 4.0f

static volatile int8_t fxReq = -1;

struct Fx {
  int8_t   kind = -1;
  uint32_t n = 0;
  int      event = 0;                       // next hit / puff
  float    phase = 0;                       // puffs so far (choo) or fractional counter
  float    e1 = 0, e2 = 0, l1 = 0, l2 = 0;  // envelopes and one-pole filters
  uint32_t p1 = 0, p2 = 0, p3 = 0;
};

static inline float osc(uint32_t &ph, float hz) {
  ph += (uint32_t)(hz * (4294967296.0f / AUDIO_SAMPLE_RATE));
  return sineLut[ph >> (32 - SINE_BITS)];
}
static inline float clamp01(float v) { return v < 0 ? 0.0f : v > 1 ? 1.0f : v; }

static float fxSample(Fx &F, uint32_t &rng) {
  if (F.kind < 0) return 0.0f;
  const float t = (float)F.n++ / AUDIO_SAMPLE_RATE, T = FX_SECONDS[F.kind];
  if (t >= T) { F.kind = -1; return 0.0f; }
  const float nz = noise1(rng);
  float s = 0.0f;

  switch (F.kind) {
    case FX_CHOO: {   // steam engine pulling away: 1.3 puffs a second speeding up to 8
      const float rate = 1.3f + 6.7f * (t / T) * (t / T);
      F.phase += rate / AUDIO_SAMPLE_RATE;
      if (F.phase >= F.event) { F.e1 = (F.event % 4 == 0) ? 1.0f : 0.78f; F.event++; }  // 4 beats a turn
      F.l1 += (nz - F.l1) * 0.35f; F.l2 += (F.l1 - F.l2) * 0.05f;
      s = 2.0f * F.e1 * (F.l1 - F.l2);
      F.e1 *= 1.0f - (6.0f + 1.6f * rate) / AUDIO_SAMPLE_RATE;   // long puffs when slow
      break;
    }
    case FX_AIR: {    // "psssh": air let out of the brakes, then a short second puff
      const float a = t < 1.5f ? fminf(1.0f, t * 60.0f) * expf(-2.2f * t)
                               : 0.45f * fminf(1.0f, (t - 1.5f) * 80.0f) * expf(-9.0f * (t - 1.5f));
      F.l1 += (nz - F.l1) * 0.7f; F.l2 += (F.l1 - F.l2) * 0.25f;
      s = 1.6f * a * (F.l1 - F.l2);
      break;
    }
    case FX_SQUEAL: { // brakes squealing down to a stop
      const float k = t / T, a = fminf(1.0f, t * 6.0f) * clamp01((T - t) * 5.0f);
      const float hz = 2500.0f - 700.0f * k + 40.0f * sineLut[(F.p3 += 1200000u) >> (32 - SINE_BITS)];
      const float grit = 0.75f + 0.25f * nz;
      s = 0.55f * a * grit * (osc(F.p1, hz) + 0.45f * osc(F.p2, hz * 1.51f));
      F.l1 += (nz - F.l1) * 0.08f;
      s += 0.9f * (1.0f - k) * a * F.l1;
      break;
    }
    case FX_CLACK: {  // the four wheelsets at a car joint crossing 39 ft rail joints at 40 mph
      static const float HIT[4] = {0.0f, 0.097f, 0.201f, 0.298f};
      const float at = (F.event / 4) * 0.664f + HIT[F.event % 4];
      if (t >= at) { F.e1 = F.e2 = (F.event % 2) ? 1.0f : 0.8f; F.event++; }
      s = 0.7f * F.e1 * nz + 1.0f * F.e2 * osc(F.p1, 190.0f) + 0.4f * F.e2 * osc(F.p2, 420.0f);
      F.e1 *= 0.9950f; F.e2 *= 0.9985f;
      F.l1 += (nz - F.l1) * 0.05f; s += 0.5f * F.l1;
      s *= clamp01((T - t) * 2.0f) * clamp01(t * 8.0f + 0.4f);
      break;
    }
    case FX_COUPLE: { // knuckles meet, then the slack runs down the train
      static const float HIT[7] = {0.0f, 0.22f, 0.33f, 0.44f, 0.55f, 0.66f, 0.77f};
      if (F.event < 7 && t >= HIT[F.event]) {
        F.e1 = F.event == 0 ? 1.0f : 0.5f * powf(0.78f, F.event - 1); F.e2 = F.e1; F.event++;
      }
      s = 0.8f * F.e1 * nz + F.e2 * (0.6f * osc(F.p1, 640.0f) + 0.5f * osc(F.p2, 1130.0f) + 0.7f * osc(F.p3, 210.0f));
      F.e1 *= 0.9965f; F.e2 *= 0.9991f;
      break;
    }
    case FX_DIESEL: { // EMD 16-645: 315 rpm idle, 900 rpm full throttle, 16 firings a turn
      const float up = clamp01((t - 1.0f) / 2.0f) * clamp01((T - 0.8f - t) / 1.8f);
      const float rpm = 315.0f + 585.0f * up, fire = rpm * 16.0f / 60.0f;      // 84 -> 240 Hz
      const float throb = 0.7f + 0.3f * osc(F.p3, rpm / 60.0f);
      osc(F.p1, fire);
      const float a = sineLut[F.p1 >> (32 - SINE_BITS)], b = sineLut[(F.p1 * 2) >> (32 - SINE_BITS)],
                  c = sineLut[(F.p1 * 3) >> (32 - SINE_BITS)], d = sineLut[(F.p1 * 5) >> (32 - SINE_BITS)];
      F.l1 += (nz - F.l1) * 0.12f;
      s = (0.5f + 0.5f * up) * throb * (0.6f * a + 0.6f * b + 0.45f * c + 0.2f * d + 1.1f * F.l1);
      s += 0.05f * up * osc(F.p2, 900.0f + 1300.0f * up);                      // turbocharger
      s *= clamp01(t * 3.0f) * clamp01((T - t) * 2.0f);
      break;
    }
    case FX_CHIME: {  // a plain two-note "ding-dong" (E5, C5), not any railway's own jingle
      if (F.event == 0) { F.e1 = 1.0f; F.event = 1; }
      if (F.event == 1 && t >= 0.75f) { F.e2 = 1.0f; F.event = 2; }
      const float x = osc(F.p1, 659.3f), y = osc(F.p2, 523.3f);
      s = 0.7f * F.e1 * (x + 0.25f * sineLut[(F.p1 * 3) >> (32 - SINE_BITS)])
        + 0.7f * F.e2 * (y + 0.25f * sineLut[(F.p2 * 3) >> (32 - SINE_BITS)]);
      F.e1 *= 0.99991f; F.e2 *= 0.99991f;
      s *= clamp01((T - t) * 4.0f) * clamp01(t * 300.0f);
      break;
    }
  }
  return s * FX_LEVEL[F.kind];
}
