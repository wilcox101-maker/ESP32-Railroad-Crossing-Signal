#pragma once
// One-shot train sounds for the "Make a sound!" buttons, all synthesised (no samples).
// Which numbers are sourced and which are choices: docs/history-and-accuracy.md.
// Included from audio_engine.h after train_fx.h.

enum FxKind : int8_t { FX_CHOO = 0, FX_AIR, FX_GRIND, FX_CLACK, FX_COUPLE, FX_DIESEL, FX_CHIME, NUM_FX };
static const char *const FX_NAMES[NUM_FX] = {
  "Choo-choo", "Air brakes", "Grinding brakes", "Clickety-clack", "Coupling cars", "Diesel engine", "Station chime"};
static const float FX_SECONDS[NUM_FX] = {8.0f, 2.2f, 4.6f, 7.0f, 3.4f, 9.5f, 2.8f};
// Loudness trims, set from PC renders so every button is about equally loud.
static const float FX_LEVEL[NUM_FX] = {1.45f, 0.87f, 0.90f, 1.40f, 1.25f, 0.94f, 0.70f};
#define FX_GAIN 2.6f

static volatile int8_t fxReq = -1;

// Grinding brakes, clickety-clack, coupling and the diesel are shaped to field recordings:
// broadband excitation runs through a bank of seven octave filters whose levels reproduce the
// measured octave balance (docs/bell-measurements.md, tools/bell-analysis/analyze_fx.py).
#define FX_BANDS 7
#define FX_MODES 8
static const float FX_BAND_HZ[FX_BANDS] = {125, 250, 500, 1000, 2000, 4000, 7600};
// Filter drive per band in dB, tuned until the render's octave levels were close to the recording's.
static const float FX_BAND_DB[NUM_FX][FX_BANDS] = {
  {}, {},
  { -9,  -6, -14, -12,  -5,  -4, -28},   // grinding: freight train braking to a stop
  { -9, -10,  -4,  -8,  -6, -17, -31},   // clack: freight cars over a rail joint
  { -8, -10,  -9,  -9,  -8,  -7, -14},   // coupling: two coupling recordings averaged
  {-14, -10,  -3,  -7, -16, -30, -42},   // diesel: idling locomotives
  {}};
// Ringing steel, Hz: tones that stood out in the coupling recordings
static const float COUPLE_HZ[FX_MODES]  = {546, 801, 1136, 1592, 2204, 2484, 3771, 6636};
static const float COUPLE_TAU[FX_MODES] = {0.20f, 0.17f, 0.14f, 0.12f, 0.10f, 0.09f, 0.06f, 0.04f};
static const float COUPLE_AMP[FX_MODES] = {0.50f, 0.55f, 0.40f, 0.32f, 0.34f, 0.28f, 0.22f, 0.12f};

struct Bq { float b = 0, a1 = 0, a2 = 0, x1 = 0, x2 = 0, y1 = 0, y2 = 0; };
static inline float bqRun(Bq &q, float x) {        // band-pass, 0 dB at its centre
  float y = q.b * (x - q.x2) - q.a1 * q.y1 - q.a2 * q.y2;
  q.x2 = q.x1; q.x1 = x; q.y2 = q.y1; q.y1 = y; return y;
}
struct Ring { float b = 0, c = 0, g = 0, y1 = 0, y2 = 0; };
static inline float ringRun(Ring &m, float x) {    // damped mode, struck by an impulse x
  float y = m.g * x + m.b * m.y1 + m.c * m.y2; m.y2 = m.y1; m.y1 = y; return y;
}
static inline float fxDecay(float tau) { return expf(-1.0f / (tau * AUDIO_SAMPLE_RATE)); }

struct Fx {
  int8_t   kind = -1;
  uint32_t n = 0;
  int      event = 0;                       // next hit / puff
  float    phase = 0;                       // puffs so far (choo) or fractional counter
  float    e1 = 0, e2 = 0, l1 = 0, l2 = 0;  // envelopes and one-pole filters
  uint32_t p1 = 0, p2 = 0, p3 = 0;
  float    next = 0, rough = 0, d1 = 0, d2 = 0, d3 = 0, e3 = 0, hit = 0, lp = 0, lpK = 1.0f;
  float    gain[FX_BANDS] = {};
  Bq       bank[FX_BANDS];
  Ring     ring[FX_MODES];
};

// Sound bouncing off the ground and nearby cars: three short, dulled echoes. Kept outside Fx
// so resetting Fx never puts this buffer on the audio task's stack.
#define FX_ECHO 4096
static int16_t fxEcho[FX_ECHO];           // samples x 2048
static float fxEchoLp = 0.0f;
static uint32_t fxEchoN = 0;
static inline float fxSpace(float x) {
  const uint32_t i = fxEchoN++;
  const float r = (0.30f * fxEcho[(i - ECHO_AT(0.0230f)) & (FX_ECHO - 1)] + 0.24f * fxEcho[(i - ECHO_AT(0.0509f)) & (FX_ECHO - 1)]
                + 0.17f * fxEcho[(i - ECHO_AT(0.0851f)) & (FX_ECHO - 1)]) * (1.0f / 2048.0f);
  fxEchoLp += (r - fxEchoLp) * K_LP(0.45);
  fxEcho[i & (FX_ECHO - 1)] = echoPack(x + 0.35f * fxEchoLp, 2048.0f);
  return x + fxEchoLp;
}

// Called once when a button is pressed (outside the per-sample path).
static void fxStart(Fx &F, int8_t kind) {
  F = Fx(); F.kind = kind;
  for (int i = 0; i < FX_ECHO; i++) fxEcho[i] = 0;
  fxEchoLp = 0.0f;
  for (int i = 0; i < FX_BANDS; i++) {
    const float w = 2.0f * 3.14159265f * FX_BAND_HZ[i] / AUDIO_SAMPLE_RATE, al = sinf(w) / (2.0f * 1.41f);
    F.bank[i].b = al / (1.0f + al);
    F.bank[i].a1 = -2.0f * cosf(w) / (1.0f + al);
    F.bank[i].a2 = (1.0f - al) / (1.0f + al);
    // white noise puts +3 dB more into each higher octave: take that back out
    F.gain[i] = powf(10.0f, (FX_BAND_DB[kind][i] - 3.01f * i) / 20.0f) * 6.0f;
  }
  F.lpK = kind == FX_DIESEL ? K_LP(0.42) : kind == FX_CLACK ? K_LP(0.60) : kind == FX_GRIND ? K_LP(0.78) : 1.0f;
  if (kind == FX_COUPLE) {
    for (int i = 0; i < FX_MODES; i++) {
      const float w = 2.0f * 3.14159265f * COUPLE_HZ[i] / AUDIO_SAMPLE_RATE, r = fxDecay(COUPLE_TAU[i]);
      F.ring[i].b = 2.0f * r * cosf(w); F.ring[i].c = -r * r; F.ring[i].g = COUPLE_AMP[i] * sinf(w);
    }
    F.d1 = fxDecay(0.012f); F.d2 = fxDecay(0.090f); F.d3 = fxDecay(0.16f);
  } else if (kind == FX_CLACK) {
    F.d1 = fxDecay(0.007f); F.d2 = fxDecay(0.045f); F.d3 = fxDecay(0.030f);
  } else if (kind == FX_GRIND) {
    F.d1 = fxDecay(0.010f); F.d2 = fxDecay(0.10f);
  }
}
static inline float fxShape(Fx &F, float x) {
  float s = 0.0f;
  for (int i = 0; i < FX_BANDS; i++) s += F.gain[i] * bqRun(F.bank[i], x);
  F.lp += (s - F.lp) * F.lpK;                      // trims the 4 kHz filter's upper skirt
  return F.lp;
}

static inline float osc(uint32_t &ph, float hz) {
  ph += (uint32_t)(hz * (4294967296.0f / AUDIO_SAMPLE_RATE));
  return lutSin(ph);
}
static inline float clamp01(float v) { return v < 0 ? 0.0f : v > 1 ? 1.0f : v; }

static HOT float fxSample(Fx &F, uint32_t &rng) {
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
      F.l1 += (nz - F.l1) * K_LP(0.35); F.l2 += (F.l1 - F.l2) * K_LP(0.05);
      s = 2.0f * F.e1 * (F.l1 - F.l2);
      F.e1 *= 1.0f - (6.0f + 1.6f * rate) / AUDIO_SAMPLE_RATE;   // long puffs when slow
      break;
    }
    case FX_AIR: {    // "psssh": air let out of the brakes, then a short second puff
      const float a = t < 1.5f ? fminf(1.0f, t * 60.0f) * expf(-2.2f * t)
                               : 0.45f * fminf(1.0f, (t - 1.5f) * 80.0f) * expf(-9.0f * (t - 1.5f));
      F.l1 += (nz - F.l1) * K_LP(0.7); F.l2 += (F.l1 - F.l2) * K_LP(0.25);
      s = 1.6f * a * (F.l1 - F.l2);
      break;
    }
    case FX_GRIND: {  // brake shoes grinding a heavy train to a stop: rough, no squeal
      const float stop = 3.7f, v = clamp01(1.0f - t / stop);          // speed, 1 -> 0
      // Stick-slip grains, coarser and further apart as the wheels slow
      if (t >= F.next && t < stop) {
        F.e1 = 0.55f + 0.75f * rand01(rng);
        F.next = t + (0.011f + 0.040f * (1.0f - v) * (1.0f - v)) * (0.55f + 0.9f * rand01(rng));
      }
      F.rough += (fabsf(nz) / (32768.0f * noiseGain) - F.rough) * K_LP(0.004);                      // slow random swell
      const float wheel = 0.80f + 0.20f * osc(F.p1, 1.4f + 3.8f * v); // once a wheel turn
      const float body = clamp01(t * 5.0f) * clamp01((stop - t) * 6.0f) * (0.75f + 0.45f * (1.0f - v));
      const float x = nz * body * wheel * (0.28f + 1.6f * (F.rough - 0.42f) + 0.95f * F.e1);
      F.e1 *= F.d1;
      if (F.event == 0 && t >= stop) { F.event = 1; F.e2 = 1.0f; }     // the last lurch
      s = fxShape(F, x + 0.55f * F.e2 * nz) + 0.8f * F.e2 * osc(F.p2, 105.0f);
      F.e2 *= F.d2;
      break;
    }
    case FX_CLACK: {  // freight cars over a rail joint: da-dum da-dum ... da-dum da-dum
      // Spacing measured from the recording (0.07 0.10 0.07 0.25 s), slowed 1.35 x
      static const float HIT[4] = {0.0f, 0.095f, 0.230f, 0.325f};
      const int car = F.event / 4, w = F.event % 4;
      if (t >= 0.10f + car * 0.662f + HIT[w] + F.next) {
        if (w == 0) F.rough = 0.80f + 0.35f * rand01(rng);            // heavy and light cars
        F.hit = F.rough * ((w & 1) ? 1.0f : 0.78f) * (0.88f + 0.24f * rand01(rng));
        F.e1 = F.e2 = F.e3 = F.hit; F.p1 = 0; F.event++;
        F.next = 0.008f * (rand01(rng) - 0.5f);
      }
      const float x = nz * (0.75f * F.e1 + 0.32f * F.e2 + 0.035f * (0.8f + 0.2f * osc(F.p3, 5.3f)));
      s = fxShape(F, x) + F.e3 * (0.20f * osc(F.p1, 165.0f) + 0.16f * osc(F.p2, 520.0f));
      F.e1 *= F.d1; F.e2 *= F.d2; F.e3 *= F.d3;
      s *= clamp01(t * 5.0f + 0.3f) * clamp01((T - t) * 1.5f);
      break;
    }
    case FX_COUPLE: { // a car rolls up, the knuckles slam and lock, the slack runs out
      static const float AT[9]  = {0.70f, 0.765f, 0.87f, 1.25f, 1.42f, 1.57f, 1.70f, 1.82f, 1.93f};
      static const float AMP[9] = {1.00f, 0.38f, 0.22f, 0.50f, 0.40f, 0.31f, 0.24f, 0.18f, 0.13f};
      float strike = 0.0f;
      if (F.event < 9 && t >= AT[F.event]) {
        strike = AMP[F.event] * (0.9f + 0.2f * rand01(rng));
        F.e1 = strike; F.e2 = fmaxf(F.e2, strike);
        if (F.event == 0 || F.event >= 3) { F.e3 = strike; F.p1 = 0; }
        F.event++;
      }
      const float roll = 0.05f * clamp01(t * 3.0f) * clamp01((0.72f - t) * 20.0f);
      s = fxShape(F, nz * (1.15f * F.e1 + 0.70f * F.e2 + roll));
      const float hit = strike + 0.02f * F.e1 * nz;                    // the plates chatter a little
      for (int m = 0; m < FX_MODES; m++) s += 0.28f * ringRun(F.ring[m], hit);
      s += 0.40f * F.e3 * osc(F.p1, 92.0f + 70.0f * F.e3);              // the car body booms
      F.e1 *= F.d1; F.e2 *= F.d2; F.e3 *= F.d3;
      s *= clamp01((T - t) * 3.0f);
      break;
    }
    case FX_DIESEL: { // EMD 16-645: V16 two-stroke, 315 rpm idle, 900 rpm full throttle
      // The driver opens the throttle a notch at a time; the engine follows with a lag.
      const float notch = t < 1.6f ? 0.0f : t < 6.6f ? ceilf((t - 1.6f) / 0.55f) : 0.0f;
      const float want = 315.0f + 585.0f * fminf(notch, 8.0f) / 8.0f;
      if (F.n == 1) F.next = 315.0f;
      F.next += (want - F.next) * (want > F.next ? 1.9f : 1.3f) / AUDIO_SAMPLE_RATE;
      const float rpm = F.next, up = clamp01((rpm - 315.0f) / 585.0f);
      // 16 firings a turn, each cylinder a little different: that unevenness is the "chug"
      static const float CYL[16] = {1.00f, .55f, .72f, .48f, .90f, .60f, .66f, .42f,
                                    .95f, .50f, .78f, .52f, .82f, .46f, .70f, .58f};
      F.phase += rpm * 16.0f / 60.0f / AUDIO_SAMPLE_RATE;
      if (F.phase >= 1.0f) {
        F.phase -= 1.0f + 0.22f * (rand01(rng) - 0.5f); F.hit = (0.45f + 0.55f * CYL[F.event & 15]) * (0.85f + 0.3f * rand01(rng)); F.event++;
        F.e1 = F.hit; F.d1 = fxDecay(0.0050f - 0.0025f * up);
      }
      const float turn = 0.78f + 0.22f * osc(F.p1, rpm / 30.0f);       // twice a turn, as measured
      const float x = turn * (F.e1 * (0.95f * nz + 0.35f) + (0.20f + 0.16f * up) * nz);
      F.e1 *= F.d1;
      s = (0.62f + 0.48f * up) * fxShape(F, x);
      s += 0.030f * up * up * (osc(F.p2, 1500.0f + 1900.0f * up) + 0.5f * nz);   // turbocharger
      s *= clamp01(t * 3.0f) * clamp01((T - t) * 1.2f);
      break;
    }
    case FX_CHIME: {  // a plain two-note "ding-dong" (E5, C5), not any railway's own jingle
      if (F.event == 0) { F.e1 = 1.0f; F.event = 1; }
      if (F.event == 1 && t >= 0.75f) { F.e2 = 1.0f; F.event = 2; }
      const float x = osc(F.p1, 659.3f), y = osc(F.p2, 523.3f);
      s = 0.7f * F.e1 * (x + 0.25f * lutSin((F.p1 * 3)))
        + 0.7f * F.e2 * (y + 0.25f * lutSin((F.p2 * 3)));
      F.e1 *= K_DK(0.99991); F.e2 *= K_DK(0.99991);
      s *= clamp01((T - t) * 4.0f) * clamp01(t * 300.0f);
      break;
    }
  }
  if (F.kind >= FX_GRIND && F.kind <= FX_DIESEL) s = fxSpace(s) * clamp01((T - t) * 6.0f);
  return s * FX_LEVEL[F.kind];
}
