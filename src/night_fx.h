#pragma once
// Night soundscape: a calm, randomised bed of night sounds with a sleep timer, all synthesised.
// Included from audio_engine.h after extra_fx.h (uses Bq, lutSin, noise1, rand01).
//
// Layers, and where their numbers come from:
// - Insects. Field crickets (Gryllus) sing a nearly pure tone near 5 kHz in chirps of a few
//   pulses, under two chirps a second (pmc.ncbi.nlm.nih.gov/articles/PMC3971149; a Gryllus
//   bimaculatus playback song of 4.9 kHz with four pulses per chirp: PMC3436750). Three crickets
//   at 4.6-5.2 kHz, plus a katydid
//   as three-pulse bursts of band-limited noise ("ka-ty-did"). The katydid band and timing are
//   estimates by ear.
// - Frogs: spring-peeper-like rising peeps near 3 kHz and an occasional low bullfrog. Estimates.
// - Wind, rain, distant thunder: shaped noise. Thunder is kept above 150 Hz because the small
//   speaker cannot play a real rumble.
// - Animals, one call at a time from far off: a great horned owl (territorial hoot 300-400 Hz:
//   "Great Horned Owl Vocalizations and Associated Behaviours", Ardea 97(4); the five-hoot rhythm
//   is the familiar one, by ear), wolves (howls of about 1-13 s whose fundamental glides between
//   150 and 780 Hz, with up to 12 harmonics: Palacios et al. 2007, uv.es/fon/Palacios_etal2007.pdf,
//   and academic.oup.com/cz/article/63/3/341), coyotes (rising yips, then a
//   short howl) and crows (harsh caws). Coyote and crow figures are estimates by ear.
// - Far-away trains: the engine plays its own horn, whistle, bell or clickety-clack softly and
//   dulled, as if a mile off (see AudioEngine).
//
// Sounding alive, not like a chip tune (2026-12-23): nothing in nature holds a perfectly steady
// pure tone. So every voice here wobbles a little in pitch and loudness, the animals are a buzzy
// source through two throat resonances with some breath in it (a source-filter voice, as for the
// spoken phrases in train_fx.h), each cricket pulse slides down in pitch and differs in strength,
// a faint band of "many more, further off" sits behind the near crickets and peepers, and a short
// echo puts everything outdoors. Rain and wind are weather: they build, ease and stop by themselves.

enum NightLayer : uint8_t {
  NL_INSECTS = 1, NL_FROGS = 2, NL_WIND = 4, NL_RAIN = 8, NL_THUNDER = 16, NL_ANIMALS = 32, NL_TRAINS = 64,
  NL_ALL = 127
};
static volatile bool    nightOn = false;       // the control loop runs the sleep timer
static volatile uint8_t nightLayers = NL_ALL;
static volatile float   nightLevel = 0.0f;       // how loud the night sounds are right now (the night-light follows it)
#define NIGHT_GAIN 1.0f
// Layer levels, set from PC renders so the bed sits well under the bell and the calls stand out a little
#define NG_INSECTS 2.5f
#define NG_FROGS   2.0f
#define NG_WIND    2.6f
#define NG_RAIN    4.0f
#define NG_THUNDER 1.0f
#define NG_ANIMALS 1.3f
#define NIGHT_FADE_IN_S  3.0f
#define NIGHT_FADE_OUT_S 20.0f   // the sleep timer ends with a slow fade

#define N_INC(hz) ((uint32_t)((hz) * (4294967296.0 / AUDIO_SAMPLE_RATE)))
static inline uint32_t nSamples(float s) { return (uint32_t)(s * AUDIO_SAMPLE_RATE); }
static inline void bqBand(Bq &q, float hz, float Q) {
  const float w = 2.0f * 3.14159265f * hz / AUDIO_SAMPLE_RATE, al = sinf(w) / (2.0f * Q);
  q.b = al / (1.0f + al); q.a1 = -2.0f * cosf(w) / (1.0f + al); q.a2 = (1.0f - al) / (1.0f + al);
}

// A cricket, peeper or katydid: `pulses` pulses of a tone (or noise), repeated every `period`.
struct Chirper {
  uint32_t ph = 0, inc = 0, baseInc = 0, chirpInc = 0;
  int32_t  sweep = 0;                           // pitch change per sample inside a pulse
  uint32_t pos = 0, period = 1, basePeriod = 1, sub = 0, pulse = 1, gap = 1;
  uint8_t  pulses = 1, n = 0;
  float    amp = 0, invPulse = 0, pulseAmp = 1;
  void set(float hz, float sweepHz, float periodS, float pulseS, float gapS, uint8_t count, float a, uint32_t &rng) {
    baseInc = chirpInc = inc = N_INC(hz); pulse = nSamples(pulseS); gap = nSamples(gapS); pulses = count; amp = a;
    sweep = pulse ? (int32_t)(sweepHz * (4294967296.0 / AUDIO_SAMPLE_RATE)) / (int32_t)pulse : 0; invPulse = 1.0f / pulse;
    basePeriod = period = nSamples(periodS); pos = (uint32_t)(rand01(rng) * period); n = count;   // start out of step
  }
  inline float env(uint32_t &rng) {             // 0..1 pulse shape; advances time
    float e = 0.0f;
    if (n < pulses) {
      if (sub == 0) { pulseAmp = 0.62f + 0.38f * rand01(rng); inc = chirpInc; }      // no two pulses alike
      if (sub < pulse) { const float x = sub * invPulse; e = 4.0f * x * (1.0f - x) * pulseAmp; inc += sweep; }
      if (++sub >= pulse + gap) { sub = 0; n++; }
    }
    if (++pos >= period) {                       // next chirp: a little early or late, a touch sharp or flat
      pos = 0; n = 0; sub = 0;
      period = (uint32_t)(basePeriod * (0.8f + 0.4f * rand01(rng)));
      chirpInc = (uint32_t)(baseInc * (0.988f + 0.024f * rand01(rng)));
    }
    return e;
  }
};

// A short outdoor echo shared by the night sounds: two cross-fed delays (53 and 64 ms), dulled.
// The buffers come from the heap once (8 KB); without them the sounds simply stay dry.
#define NV_SIZE 2048
static int16_t *nightVerbBuf = nullptr;
static float nvLpA = 0, nvLpB = 0;
static uint32_t nvN = 0;
static inline float nightVerb(float x) {
  if (!nightVerbBuf) { nightVerbBuf = (int16_t *)calloc(2 * NV_SIZE, sizeof(int16_t)); if (!nightVerbBuf) return 0.0f; }
  int16_t *a = nightVerbBuf, *b = nightVerbBuf + NV_SIZE;
  const uint32_t i = nvN++;
  const float ya = a[(i - 1687) & (NV_SIZE - 1)] * (1.0f / 8192.0f), yb = b[(i - 2039) & (NV_SIZE - 1)] * (1.0f / 8192.0f);
  nvLpA += (ya - nvLpA) * 0.45f; nvLpB += (yb - nvLpB) * 0.45f;
  a[i & (NV_SIZE - 1)] = echoPack(x + 0.60f * nvLpB, 8192.0f);
  b[i & (NV_SIZE - 1)] = echoPack(x + 0.60f * nvLpA, 8192.0f);
  return 0.5f * (ya + yb);
}

// Animal calls: a short list of notes, each gliding from f0 to f1.
struct CallNote { uint16_t ms, gapMs, f0, f1; };
enum CallTimbre : uint8_t { CT_HOOT, CT_HOWL, CT_YIP, CT_CAW };
struct Call { const CallNote *notes; uint8_t count; CallTimbre timbre; };

static const CallNote OWL_NOTES[]    = {{300, 90, 352, 342}, {120, 70, 362, 356}, {420, 330, 366, 346}, {360, 310, 352, 340}, {420, 0, 346, 330}};
static const CallNote OWL2_NOTES[]   = {{280, 90, 412, 402}, {110, 70, 422, 416}, {380, 300, 426, 408}, {340, 0, 410, 396}};   // a second, higher owl answers
static const CallNote WOLF_NOTES[]   = {{800, 0, 300, 470}, {2700, 0, 470, 455}, {1600, 0, 455, 350}};
static const CallNote WOLF2_NOTES[]  = {{1000, 0, 380, 565}, {2300, 0, 565, 545}, {1900, 0, 545, 400}};
static const CallNote COYOTE_NOTES[] = {{130, 90, 700, 1250}, {110, 80, 760, 1320}, {150, 100, 800, 1400}, {120, 70, 760, 1350},
                                        {140, 120, 830, 1450}, {160, 60, 800, 1300}, {1150, 0, 1120, 820}};
static const CallNote COYOTE2_NOTES[] = {{120, 110, 820, 1380}, {140, 70, 780, 1300}, {110, 90, 860, 1500}, {150, 80, 800, 1350}, {900, 0, 1250, 900}};
static const CallNote CROW_NOTES[]   = {{250, 170, 530, 440}, {260, 180, 520, 430}, {240, 160, 535, 445}, {280, 0, 515, 420}};
static const Call CALLS[] = {
  {OWL_NOTES, 5, CT_HOOT}, {WOLF_NOTES, 3, CT_HOWL}, {COYOTE_NOTES, 7, CT_YIP}, {CROW_NOTES, 4, CT_CAW},
  {OWL2_NOTES, 4, CT_HOOT}, {WOLF2_NOTES, 3, CT_HOWL}, {COYOTE2_NOTES, 5, CT_YIP},   // partners: index + 4
};
#define NUM_ANIMALS 4

// Per animal (hoot, howl, yip, caw): how much the pitch wanders, how unsteady each cycle is, how far
// a note scoops up into its pitch, how much breath is in it, and the two throat resonances.
static const float CV_DRIFT[4]  = {0.007f, 0.014f, 0.022f, 0.020f};
static const float CV_JITTER[4] = {0.003f, 0.006f, 0.012f, 0.070f};
static const float CV_SCOOP[4]  = {0.060f, 0.000f, 0.000f, 0.050f};
static const float CV_BREATH[4] = {0.050f, 0.050f, 0.060f, 0.160f};
static const float CV_F1[4] = {420, 650, 1150, 1500}, CV_Q1[4] = {1.6f, 3.0f, 3.0f, 2.5f};
static const float CV_F2[4] = {900, 1350, 2300, 2900}, CV_Q2[4] = {2.0f, 4.0f, 4.0f, 3.0f};
static const float CV_LEVEL[4] = {1.0f, 0.95f, 0.70f, 0.90f};   // loudness trim, from PC measurements
static const float CV_DIRECT[4] = {1.00f, 0.30f, 0.28f, 0.12f}, CV_G1[4] = {0.25f, 1.7f, 1.7f, 2.1f}, CV_G2[4] = {0.0f, 0.9f, 0.9f, 1.3f};

struct CallVoice {
  const Call *call = nullptr;
  uint8_t  note = 0;
  uint32_t pos = 0, len = 0, gap = 0, wait = 0, ph = 0, vib = 0, n = 0;
  float    env = 0, gain = 0, lp = 0, f = 0, df = 0;
  float    drift = 0, driftTo = 0, cyc = 1.0f, scoop = 0, shim = 1.0f, shimTo = 1.0f;
  Bq       r1, r2;
  void start(const Call *c, float g, float delayS) {
    *this = CallVoice(); call = c; gain = g; wait = nSamples(delayS);
    bqBand(r1, CV_F1[c->timbre], CV_Q1[c->timbre]); bqBand(r2, CV_F2[c->timbre], CV_Q2[c->timbre]);
    load();
  }
  void load() {
    const CallNote &N = call->notes[note];
    len = N.ms * (AUDIO_SAMPLE_RATE / 1000); gap = N.gapMs * (AUDIO_SAMPLE_RATE / 1000); pos = 0;
    f = N.f0; df = len ? (float)(N.f1 - N.f0) / len : 0.0f;
    if (N.gapMs || note == 0) scoop = CV_SCOOP[call->timbre];      // a new breath: slide up into the note
  }
};

static HOT float callSample(CallVoice &V, uint32_t &rng) {
  if (!V.call) return 0.0f;
  if (V.wait) { V.wait--; return 0.0f; }
  const CallTimbre t = V.call->timbre;
  const bool on = V.pos < V.len;
  // how fast each animal's sound starts and dies away
  static const float ATT[4] = {K_LP(0.0012), K_LP(0.00022), K_LP(0.004), K_LP(0.003)};
  static const float REL[4] = {K_LP(0.0006), K_LP(0.00018), K_LP(0.0012), K_LP(0.0011)};
  V.env += ((on ? 1.0f : 0.0f) - V.env) * (on ? ATT[t] : REL[t]);
  if (on) V.f += V.df;
  if ((V.n++ & 511) == 0) {                       // every 16 ms: a new place to wander to
    V.driftTo = (rand01(rng) - 0.5f) * 2.0f * CV_DRIFT[t];
    V.shimTo = 0.86f + 0.28f * rand01(rng);
  }
  V.drift += (V.driftTo - V.drift) * K_LP(0.0009);
  V.shim += (V.shimTo - V.shim) * K_LP(0.002);
  V.scoop *= K_DK(0.9988f);
  float f = V.f * (1.0f + V.drift - V.scoop) * V.cyc;
  if (t == CT_HOWL) { V.vib += N_INC(5.2f); f *= 1.0f + 0.010f * lutSin(V.vib); }
  const uint32_t before = V.ph;
  V.ph += (uint32_t)(f * (4294967296.0f / AUDIO_SAMPLE_RATE));
  if (V.ph < before) V.cyc = 1.0f + CV_JITTER[t] * 2.0f * (rand01(rng) - 0.5f);    // no two cycles the same length
  float src;
  if (t == CT_HOOT) src = lutSin(V.ph) + 0.14f * lutSin(2 * V.ph) + 0.05f * lutSin(3 * V.ph);
  else {                                          // a buzzy source, rich in overtones, for the throat to shape
    src = lutSin(V.ph) + 0.5f * lutSin(2 * V.ph) + 0.333f * lutSin(3 * V.ph) + 0.25f * lutSin(4 * V.ph)
        + 0.2f * lutSin(5 * V.ph) + 0.167f * lutSin(6 * V.ph);
    if (t != CT_YIP) src += 0.143f * lutSin(7 * V.ph) + 0.125f * lutSin(8 * V.ph);
  }
  src += CV_BREATH[t] * noise1(rng);
  float y = CV_DIRECT[t] * src + CV_G1[t] * bqRun(V.r1, src) + CV_G2[t] * bqRun(V.r2, src);
  V.lp += (y * V.env * V.shim * V.gain * CV_LEVEL[t] - V.lp) * K_LP(0.45);          // distance: the top end is dulled
  if (++V.pos >= V.len + V.gap) {
    if (++V.note >= V.call->count) { if (V.env < 0.002f) { V.call = nullptr; return 0.0f; } V.note--; V.pos = V.len + V.gap; }
    else V.load();
  }
  return V.lp;
}

struct Night {
  bool     ready = false;
  Chirper  cricket[3], katydid, peeper[3];
  Bq       katBand, rainBand, farCricket, farPeeper;
  uint32_t tick = 0, farPh = 0;
  float    farLvl = 0.5f, farTo = 0.5f;
  // frogs
  uint32_t bullIn = 0, bullPh = 0; float bullEnv = 0; uint8_t bullLeft = 0; uint32_t bullPos = 0;
  // wind: `windFront` is the weather (calm to blowy, over minutes), `gust` the moment
  float w1 = 0, w2 = 0, gust = 0.3f, gustTo = 0.3f, wk = 0.05f, windFront = 0.5f, windTo = 0.5f; uint32_t gustIn = 0, windIn = 0;
  // rain: `rainLvl` 0 = dry. Showers come and go.
  float r1 = 0, rainLvl = 0.0f, rainTo = 0.6f; uint32_t rainIn = 0;
  float dropEnv[3] = {}; uint32_t dropPh[3] = {}, dropInc[3] = {}; uint8_t dropNext = 0;
  // thunder
  uint32_t thunderIn = 0, clapIn = 0; float t1 = 0, t2 = 0, tEnv = 0, tPeak = 0, tMod = 0.6f, tModTo = 0.6f; bool tRise = false;
  // animals and far trains
  CallVoice voice[2]; uint32_t animalIn = 0; uint8_t lastAnimal = 255;
  uint32_t trainIn = 0; uint8_t trainEvent = 0;     // 1-5: the engine plays it far away, then clears it

  void init(uint32_t &rng) {
    *this = Night(); ready = true;
    // near crickets: each pulse slides down about 250 Hz, as the wings close
    cricket[0].set(4700, -260, 0.62f, 0.017f, 0.014f, 4, 0.085f, rng);
    cricket[1].set(4960, -230, 0.71f, 0.016f, 0.015f, 3, 0.050f, rng);
    cricket[2].set(5230, -280, 0.55f, 0.018f, 0.013f, 4, 0.032f, rng);
    katydid.set(0, 0, 1.25f, 0.045f, 0.035f, 3, 0.085f, rng);
    peeper[0].set(2750, 340, 0.95f, 0.115f, 0.0f, 1, 0.055f, rng);
    peeper[1].set(2920, 300, 1.12f, 0.105f, 0.0f, 1, 0.036f, rng);
    peeper[2].set(3080, 280, 1.31f, 0.110f, 0.0f, 1, 0.026f, rng);
    bqBand(katBand, 5600, 1.6f); bqBand(rainBand, 3800, 0.55f);
    bqBand(farCricket, 4900, 4.0f); bqBand(farPeeper, 2950, 5.0f);
    bullIn = nSamples(6 + 10 * rand01(rng));
    thunderIn = nSamples(20 + 40 * rand01(rng));
    animalIn = nSamples(8 + 14 * rand01(rng));
    trainIn = nSamples(60 + 90 * rand01(rng));
    rainTo = rand01(rng) < 0.6f ? 0.35f + 0.65f * rand01(rng) : 0.0f;     // the night may start dry
    rainLvl = rainTo; rainIn = nSamples(40 + 80 * rand01(rng)) / 16;
    windTo = windFront = 0.2f + 0.8f * rand01(rng); windIn = nSamples(30 + 70 * rand01(rng)) / 16;
  }
};

static HOT float nightSample(Night &N, uint32_t &rng) {
  if (!N.ready) N.init(rng);
  const uint8_t L = nightLayers;
  const float nz = noise1(rng);
  float s = 0.0f, wet = 0.0f;                     // wet: what goes to the outdoor echo
  const bool ctl = (N.tick++ & 15) == 0;          // slow changes: every 0.5 ms
  if (ctl) {
    if (((N.tick - 1) & 0x3FFF) == 0) N.farTo = 0.35f + 0.65f * rand01(rng);      // the far chorus swells and thins
    N.farLvl += (N.farTo - N.farLvl) * 0.0004f;
  }

  if (L & NL_INSECTS) {
    float x = 0.0f;
    for (int i = 0; i < 3; i++) {
      Chirper &C = N.cricket[i]; C.ph += C.inc;
      const float e = C.env(rng); if (e > 0.0f) x += e * C.amp * lutSin(C.ph);
    }
    const float ke = N.katydid.env(rng);
    x += bqRun(N.katBand, ke > 0.0f ? nz * ke : 0.0f) * N.katydid.amp * 3.0f;
    // a field of crickets further off: a band of noise that pulses at their rate, never quite evenly
    N.farPh += N_INC(27.0f);
    x += bqRun(N.farCricket, nz) * (0.55f + 0.45f * lutSin(N.farPh)) * 0.10f * N.farLvl;
    s += NG_INSECTS * x; wet += 0.30f * NG_INSECTS * x;
  }

  if (L & NL_FROGS) {
    float x = 0.0f;
    for (int i = 0; i < 3; i++) {
      Chirper &C = N.peeper[i]; C.ph += C.inc;
      const float e = C.env(rng); if (e > 0.0f) x += e * C.amp * (lutSin(C.ph) + 0.18f * lutSin(2 * C.ph));
    }
    x += bqRun(N.farPeeper, nz) * 0.11f * N.farLvl;          // the rest of the pond, far off
    // bullfrog: now and then, two to four low "rumm"s
    if (N.bullLeft) {
      const uint32_t on = nSamples(0.42f), cyc = nSamples(0.78f);
      const bool sing = N.bullPos < on;
      N.bullEnv += ((sing ? 1.0f : 0.0f) - N.bullEnv) * K_LP(0.0009);
      N.bullPh += N_INC(118.0f) + (uint32_t)(N_INC(4.0f) * nz);           // a rough, croaky pitch
      x += 0.11f * N.bullEnv * (lutSin(N.bullPh) + 0.7f * lutSin(2 * N.bullPh) + 0.5f * lutSin(3 * N.bullPh) + 0.25f * lutSin(5 * N.bullPh));
      if (++N.bullPos >= cyc) { N.bullPos = 0; if (--N.bullLeft == 0) N.bullIn = nSamples(9 + 22 * rand01(rng)); }
    } else if (N.bullIn && --N.bullIn == 0) { N.bullLeft = 2 + (lcg(rng) >> 30); N.bullPos = 0; }
    else if (N.bullEnv > 1e-4f) { N.bullEnv *= 0.9995f; }
    s += NG_FROGS * x; wet += 0.35f * NG_FROGS * x;
  }

  if (L & NL_WIND) {
    if (ctl) {
      if (N.windIn == 0) { N.windTo = rand01(rng) < 0.25f ? 0.05f : 0.2f + 0.8f * rand01(rng); N.windIn = nSamples(40 + 110 * rand01(rng)) / 16; } else N.windIn--;
      N.windFront += (N.windTo - N.windFront) * 0.00004f;          // the weather turns over about 15 s
      if (N.gustIn == 0) { N.gustTo = 0.12f + 0.88f * rand01(rng) * rand01(rng); N.gustIn = nSamples(1.5f + 4.5f * rand01(rng)) / 16; } else N.gustIn--;
      N.gust += (N.gustTo * N.windFront - N.gust) * 0.0006f;
      N.wk = 0.035f + 0.11f * N.gust;              // the gust also opens the tone up
    }
    N.w1 += (nz - N.w1) * N.wk; N.w2 += (N.w1 - N.w2) * N.wk;
    s += NG_WIND * N.w2 * (0.12f + 2.1f * N.gust);
  }

  if (L & NL_RAIN) {
    if (ctl) {
      // showers: dry spells, light rain and downpours, each lasting a minute or two
      if (N.rainIn == 0) { N.rainTo = rand01(rng) < 0.35f ? 0.0f : 0.25f + 0.75f * rand01(rng); N.rainIn = nSamples(45 + 110 * rand01(rng)) / 16; } else N.rainIn--;
      N.rainLvl += (N.rainTo - N.rainLvl) * 0.00005f;              // comes on and eases over about 10 s
    }
    if (N.rainLvl > 0.004f) {
      N.r1 += (nz - N.r1) * 0.22f;                    // hiss: the top of the noise, softened
      s += (bqRun(N.rainBand, nz - N.r1) * 0.5f + (nz - N.r1) * 0.06f) * 0.16f * NG_RAIN * N.rainLvl;
      if ((lcg(rng) >> 8) < (uint32_t)(16777216.0f * 26.0f * N.rainLvl / AUDIO_SAMPLE_RATE)) {   // a drop on something
        const int d = N.dropNext; N.dropNext = (d + 1) % 3;
        N.dropEnv[d] = 0.03f + 0.07f * rand01(rng); N.dropInc[d] = N_INC(1400.0f + 3200.0f * rand01(rng));
      }
    }
    for (int d = 0; d < 3; d++) if (N.dropEnv[d] > 1e-4f) { N.dropPh[d] += N.dropInc[d]; s += NG_RAIN * 0.5f * N.dropEnv[d] * lutSin(N.dropPh[d]); N.dropEnv[d] *= K_DK(0.9965f); }
  }

  if (L & NL_THUNDER) {
    if (N.thunderIn && --N.thunderIn == 0) { N.tRise = true; N.tPeak = 0.45f + 0.55f * rand01(rng); N.clapIn = nSamples(0.5f + 0.9f * rand01(rng)); }
    if (N.clapIn && --N.clapIn == 0) { N.tRise = true; N.tPeak *= 0.7f; }         // it rolls on
    // more often in a downpour
    const float often = (L & NL_RAIN) ? 1.25f - 0.6f * N.rainLvl : 1.0f;
    if (N.tRise) { N.tEnv += (N.tPeak - N.tEnv) * K_LP(0.0006); if (N.tEnv > 0.93f * N.tPeak) N.tRise = false; }
    else if (N.tEnv > 1e-4f) { N.tEnv *= K_DK(0.99996f); if (N.tEnv <= 1e-4f) N.thunderIn = nSamples((35 + 75 * rand01(rng)) * often); }
    else if (!N.thunderIn && !N.clapIn) N.thunderIn = nSamples((35 + 75 * rand01(rng)) * often);
    if (N.tEnv > 1e-4f) {
      if (ctl) { if (((N.tick - 1) & 0x7FF) == 0) N.tModTo = 0.35f + 0.65f * rand01(rng); N.tMod += (N.tModTo - N.tMod) * 0.004f; }
      N.t1 += (nz - N.t1) * 0.055f; N.t2 += (N.t1 - N.t2) * 0.055f;              // about 290 Hz, two poles
      s += NG_THUNDER * N.t2 * N.tEnv * N.tMod * 9.0f;
    }
  }

  if (L & NL_ANIMALS) {
    if (!N.voice[0].call && !N.voice[1].call) {
      if (N.animalIn) N.animalIn--;
      else {
        uint8_t a; do { a = (uint8_t)(lcg(rng) >> 30); } while (a == N.lastAnimal);
        N.lastAnimal = a;
        const float g = 0.14f + 0.2f * rand01(rng);                                // how far away
        N.voice[0].start(&CALLS[a], g, 0.0f);
        // owls answer each other; wolves and coyotes join in. Crows call alone.
        if (a < 3 && rand01(rng) < 0.6f)
          N.voice[1].start(&CALLS[a + 4], g * (0.5f + 0.4f * rand01(rng)), a == 0 ? 3.4f : a == 1 ? 1.4f : 0.3f);
        N.animalIn = nSamples(22 + 40 * rand01(rng));
      }
    }
  }
  if (N.voice[0].call || N.voice[1].call) {       // a call in progress finishes even if switched off
    const float x = NG_ANIMALS * (callSample(N.voice[0], rng) + callSample(N.voice[1], rng));
    s += x; wet += x;
  }
  s += 0.42f * nightVerb(wet);

  if (L & NL_TRAINS) {
    if (N.trainIn && --N.trainIn == 0) { N.trainEvent = 1 + (uint8_t)(rand01(rng) * 4.99f); N.trainIn = nSamples(110 + 220 * rand01(rng)); }
  }
  return s;
}