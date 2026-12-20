#pragma once
// Train sound effects, all synthesised in the audio task (no samples):
//   - horn / steam whistle playing North American rule-book horn signals
//   - locomotive bell (brass), fitted to a recording (docs/bell-measurements.md)
//   - "Train comes by" scene: horn and locomotive bell approaching with Doppler shift and
//     distance fade, wheel clicks over a rail joint, rolling rumble, then the train leaves.
// Included from main.cpp after sineLut, lcg() and BELL_VOICES are defined.

// ---------------------------------------------------------------------------
// Horn signals (CROR rule 14 / GCOR 5.8.2 family; table in Wikipedia "Train horn").
// The rules fix the order of long and short sounds, not their lengths; these lengths are a
// choice (long 1.8-3 s, short 0.5-0.9 s). Pattern = on, off, on, ... ms; 0 ends it.
// Chords from train-horn.com: Nathan K5LA D#4 F#4 G#4 B4 D#5 (311/370/415/494/622 Hz, per
// TrainWeb's bell list) and a three-chime steam whistle at about 335/420/545 Hz.
// ---------------------------------------------------------------------------
struct HornCall { const char *name; uint16_t ms[18]; };
static const HornCall HORN_CALLS[] = {
  {"Grade crossing: long long short long", {2000, 500, 2000, 500, 900, 500, 2600, 0}},
  {"Proceed, releasing brakes: long long",  {1800, 500, 1800, 0}},
  {"Backing up: short short short",          {500, 350, 500, 350, 500, 0}},
  {"Acknowledge: short short",               {500, 350, 500, 0}},
  {"Approaching station: short",             {600, 0}},
  {"Curve or station ahead: long short",     {1800, 500, 600, 0}},
  {"Warning, people or animals: shorts",     {350, 250, 350, 250, 350, 250, 350, 250, 350, 250, 350, 250, 350, 250, 350, 0}},
};
static const int NUM_HORN_CALLS = sizeof(HORN_CALLS) / sizeof(HORN_CALLS[0]);
// The scene's crossing call starts 16 s before the train reaches the crossing (49 CFR
// 222.21(b): at least 15 s, at most 20 s) and the last long is held until it occupies it.
static const uint16_t SCENE_HORN[] = {3000, 1000, 3000, 1000, 1000, 1000, 6500, 0};

struct HornSpec { float hz[5]; uint8_t notes; uint8_t harmonics; float tilt; float breath; };
static const HornSpec HORNS[2] = {
  {{311.1f, 370.0f, 415.3f, 493.9f, 622.3f}, 5, 7, 1.1f, 0.00f},  // reed horn: bright, buzzy
  {{335.0f, 420.0f, 545.0f, 0, 0},           3, 3, 2.2f, 0.06f},  // whistle: near-sine + breath
};

static volatile uint8_t hornKindReq = 0;   // 1 = diesel horn, 2 = steam whistle
static volatile uint8_t hornCallReq = 0;   // index into HORN_CALLS
static volatile bool    locoBellReq = false;   // ring the locomotive bell for a while
static volatile bool    sceneReq = false;      // start "train comes by"
static volatile bool    sceneCancel = false;
static volatile bool    sceneActive = false;   // read by the control loop (lights)
static volatile bool    sceneDone = false;     // set once when the scene ends naturally

struct HornState {
  uint8_t  kind = 0;        // 0 idle, else 1 + index into HORNS
  const uint16_t *pat = nullptr;
  uint8_t  step = 0;
  uint32_t left = 0;        // samples left in this step
  float    env = 0.0f;
  float    bend = 1.0f;     // pitch rise at each blast onset (valve opening)
  uint32_t ph[5][7] = {};
  uint32_t vib = 0;
  float    hAmp[7] = {};
};

static void hornStart(HornState &H, uint8_t kind, const uint16_t *pat) {
  H.kind = kind; H.pat = pat; H.step = 0;
  H.left = pat[0] * (AUDIO_SAMPLE_RATE / 1000); H.bend = 0.96f;
  for (int k = 0; k < 7; k++) H.hAmp[k] = 1.0f / powf((float)(k + 1), HORNS[kind - 1].tilt);
}

// pitch: Doppler factor applied to every partial (1 = none)
static float hornSample(HornState &H, uint32_t &rng, float pitch) {
  if (!H.kind) return 0.0f;
  const HornSpec &S = HORNS[H.kind - 1];
  const bool on = (H.step % 2) == 0;
  H.env += ((on ? 1.0f : 0.0f) - H.env) * (on ? 0.0008f : 0.0004f);  // ~60 ms on, ~120 ms off
  if (on) H.bend += (1.0f - H.bend) * 0.0006f;
  if (H.left && --H.left == 0) {
    H.step++;
    if (H.pat[H.step] == 0) { H.kind = 0; return 0.0f; }
    H.left = H.pat[H.step] * (AUDIO_SAMPLE_RATE / 1000);
    if ((H.step % 2) == 0) H.bend = 0.96f;
  }
  if (H.env < 1e-4f) return 0.0f;
  H.vib += (uint32_t)(5.5f * 4294967296.0f / AUDIO_SAMPLE_RATE);
  const float wob = (1.0f + 0.002f * sineLut[H.vib >> (32 - SINE_BITS)]) * H.bend * pitch;
  float s = 0.0f;
  for (int n = 0; n < S.notes; n++) {
    float f0 = S.hz[n] * wob;
    for (int k = 1; k <= S.harmonics; k++) {
      float hz = f0 * k;
      if (hz > 0.45f * AUDIO_SAMPLE_RATE) break;
      s += H.hAmp[k - 1] * sineLut[H.ph[n][k - 1] >> (32 - SINE_BITS)];
      H.ph[n][k - 1] += (uint32_t)(hz * (4294967296.0f / AUDIO_SAMPLE_RATE));
    }
  }
  s /= S.notes;
  if (S.breath > 0) s += S.breath * (((int32_t)(lcg(rng) >> 16) - 32768) / 32768.0f);
  return s * H.env;
}

// ---------------------------------------------------------------------------
// Locomotive bell: a second struck voice (BELL_VOICES[LOCO_BELL_VOICE]), independent of the
// crossing bell so both can sound together.
// ---------------------------------------------------------------------------
struct LocoBell {
  float    env[6] = {}, mul[6] = {};
  uint32_t ph[6] = {}, inc[6] = {};
  uint32_t toStrike = 0, ringLeft = 0;  // samples
  bool     ready = false;
};

static float locoBellSample(LocoBell &B, uint32_t &rng, float pitch, bool ringing) {
  const BellVoice &V = BELL_VOICES[LOCO_BELL_VOICE];
  if (!B.ready) {
    for (int p = 0; p < V.n; p++) B.mul[p] = expf(-1.0f / (V.p[p].decay * AUDIO_SAMPLE_RATE));
    B.ready = true;
  }
  if (ringing) {
    if (B.toStrike == 0) {
      float vary = 0.85f + 0.3f * rand01(rng);
      for (int p = 0; p < V.n; p++) B.env[p] = V.p[p].amp * vary;
      B.toStrike = (uint32_t)(AUDIO_SAMPLE_RATE * 60.0f / V.defaultRate * (0.95f + 0.1f * rand01(rng)));
    }
    B.toStrike--;
  } else {
    B.toStrike = 0;
  }
  float s = 0.0f;
  for (int p = 0; p < V.n; p++) {
    if (B.env[p] > 1e-4f) {
      s += B.env[p] * sineLut[B.ph[p] >> (32 - SINE_BITS)];
      B.env[p] *= B.mul[p];
    }
    B.ph[p] += (uint32_t)(V.baseHz * V.p[p].ratio * pitch * (4294967296.0f / AUDIO_SAMPLE_RATE));
  }
  return s * V.level;
}

// ---------------------------------------------------------------------------
// "Train comes by" scene. Geometry: the listener stands SCENE_OFFSET_M from the track at the
// crossing; the train runs at SCENE_SPEED_MPS (40 mph, the FRA Class 3 freight limit,
// 49 CFR 213.9). Doppler: f' = f * c / (c + v_r), v_r = radial speed (+ = receding).
// Wheel clicks: every axle crosses the rail joint at the crossing once. US rails are 39 ft
// (Wikipedia "Rail profile"); axle spacing in a 70-ton freight truck is 5 ft 8 in. Car length
// and truck centres below are typical values chosen for the sound, not sourced figures.
// ---------------------------------------------------------------------------
#define SCENE_SPEED_MPS   17.9f    // 40 mph
#define SCENE_OFFSET_M     8.0f
#define SCENE_TPASS_S     18.0f    // front of train reaches the crossing
#define SCENE_HORN_S       2.0f    // horn starts (16 s before)
#define SCENE_BELL_S       4.0f    // locomotive bell starts
#define SCENE_END_PAD_S    4.0f    // crossing stays active this long after the last car
#define SOUND_SPEED_MPS  343.0f

// Axle positions, metres behind the front of the train: 2 six-axle locomotives (~21 m),
// then 10 freight cars (~16 m, truck centres 12.4 m, axles 1.73 m apart).
static float sceneAxles[2 * 6 + 10 * 4];
static int   sceneAxleCount = 0;
static float sceneLengthM = 0.0f;

static void sceneBuildTrain() {
  int n = 0; float front = 0.0f;
  for (int l = 0; l < 2; l++) {                       // C-C locomotives
    const float len = 21.0f, tc = 14.0f, ax = 2.0f;
    for (int t = -1; t <= 1; t += 2)
      for (int a = -1; a <= 1; a++) sceneAxles[n++] = front + len / 2 + t * tc / 2 + a * ax;
    front += len;
  }
  for (int c = 0; c < 10; c++) {                      // freight cars
    const float len = 16.0f, tc = 12.4f, ax = 1.73f;
    for (int t = -1; t <= 1; t += 2)
      for (int a = -1; a <= 1; a += 2) sceneAxles[n++] = front + len / 2 + t * tc / 2 + a * ax / 2;
    front += len;
  }
  sceneAxleCount = n; sceneLengthM = front;
  // sort ascending (insertion sort, 52 items, once)
  for (int i = 1; i < n; i++) {
    float v = sceneAxles[i]; int j = i - 1;
    while (j >= 0 && sceneAxles[j] > v) { sceneAxles[j + 1] = sceneAxles[j]; j--; }
    sceneAxles[j + 1] = v;
  }
}

struct Scene {
  bool     on = false;
  uint32_t n = 0;          // samples since start
  int      nextAxle = 0;
  float    clickEnv = 0, thumpEnv = 0, clickLevel = 1;
  uint32_t thumpPh = 0;
  float    lp1 = 0, lp2 = 0, lp3 = 0;   // rumble filters
  float    pitch = 1.0f, gain = 0.0f, rumble = 0.0f;
};

// Returns the scene's own sound (rumble + clicks) and sets S.pitch / S.gain for the horn and
// locomotive bell. Starts the horn itself.
static float sceneSample(Scene &S, HornState &H, uint32_t &rng, bool &locoRinging) {
  if (sceneReq) {
    sceneReq = false; S = Scene(); S.on = true; sceneActive = true; sceneDone = false;
    if (!sceneAxleCount) sceneBuildTrain();
  }
  if (sceneCancel) { sceneCancel = false; if (S.on) { S.on = false; sceneActive = false; H.kind = 0; } }
  if (!S.on) { locoRinging = false; S.pitch = 1.0f; return 0.0f; }

  const float t = (float)S.n++ / AUDIO_SAMPLE_RATE;
  const float tLeave = SCENE_TPASS_S + sceneLengthM / SCENE_SPEED_MPS;
  if (t > tLeave + SCENE_END_PAD_S) { S.on = false; sceneActive = false; sceneDone = true; return 0.0f; }
  if (S.n == (uint32_t)(SCENE_HORN_S * AUDIO_SAMPLE_RATE)) hornStart(H, 1, SCENE_HORN);

  // Locomotive (sound source) position: + = past the crossing
  const float x = SCENE_SPEED_MPS * (t - SCENE_TPASS_S);
  const float r = sqrtf(x * x + SCENE_OFFSET_M * SCENE_OFFSET_M);
  const float vr = SCENE_SPEED_MPS * x / r;
  S.pitch = SOUND_SPEED_MPS / (SOUND_SPEED_MPS + vr);
  S.gain = fmaxf(0.06f, SCENE_OFFSET_M / r);           // 1/r spreading, floor for audibility
  locoRinging = t > SCENE_BELL_S && t < SCENE_TPASS_S + 2.0f;

  // Rumble follows the nearest part of the train
  float near;
  if (x < 0) near = -x;                                    // front still approaching
  else if (x < sceneLengthM) near = 0;                     // train across the crossing
  else near = x - sceneLengthM;                            // rear leaving
  const float rr = sqrtf(near * near + SCENE_OFFSET_M * SCENE_OFFSET_M);
  const float target = SCENE_OFFSET_M / rr;
  S.rumble += (target - S.rumble) * 0.0005f;

  // Wheel clicks: each axle passing the joint at x = 0
  while (S.nextAxle < sceneAxleCount && x >= sceneAxles[S.nextAxle]) {
    S.nextAxle++;
    S.clickLevel = 0.75f + 0.5f * rand01(rng);
    S.clickEnv = S.clickLevel; S.thumpEnv = S.clickLevel;
  }
  float s = 0.0f;
  const float noise = ((int32_t)(lcg(rng) >> 16) - 32768) / 32768.0f;
  if (S.clickEnv > 1e-3f) {                       // "clack": short bright burst, ~10 ms
    s += 0.9f * S.clickEnv * noise; S.clickEnv *= 0.9955f;
  }
  if (S.thumpEnv > 1e-3f) {                       // wheel thump, ~180 Hz, ~35 ms
    s += 0.8f * S.thumpEnv * sineLut[S.thumpPh >> (32 - SINE_BITS)];
    S.thumpPh += (uint32_t)(180.0f * (4294967296.0f / AUDIO_SAMPLE_RATE));
    S.thumpEnv *= 0.9987f;
  }
  // Rolling rumble: noise band-limited to roughly 150-450 Hz (the speaker's low end)
  S.lp1 += (noise - S.lp1) * 0.12f;
  S.lp2 += (S.lp1 - S.lp2) * 0.12f;
  S.lp3 += (S.lp2 - S.lp3) * 0.04f;
  s += 2.2f * (S.lp2 - S.lp3) * S.rumble;
  return s;
}
