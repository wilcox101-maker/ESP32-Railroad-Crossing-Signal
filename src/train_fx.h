#pragma once
// Train sound effects, all synthesised in the audio task (no samples):
//   - horns and whistles playing North American rule-book horn signals
//   - locomotive bell and trolley gong (struck voices from bells.h)
//   - "A train comes by" scenes for six train types: horn/bell approaching with Doppler shift
//     and 1/r distance fade, wheel clicks over a rail joint, rumble, and per-type extras
//     (steam chuffs, slack clanks, wheel squeal, motor hum, high-speed whoosh).
//   - the conductor's "All aboard!" whistle.
// Sources and the values that are choices rather than data: docs/bell-measurements.md.
// Included from main.cpp after sineLut, lcg() and BELL_VOICES are defined.

// ---------------------------------------------------------------------------
// Horn signals (CROR rule 14 / GCOR family; table in Wikipedia "Train horn"). The rules fix
// the order of long and short sounds, not their lengths. Pattern = on, off, on, ... ms; 0 ends.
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
// Scenes: the crossing call starts 16 s before the train reaches the crossing (49 CFR
// 222.21(b): 15-20 s) and the last long is held until the train occupies it.
static const uint16_t SCENE_HORN[] = {3000, 1000, 3000, 1000, 1000, 1000, 6500, 0};
// European two-tone: high, low, high, low (EN 15153-2 pair, below)
static const uint16_t SCENE_EURO[] = {800, 80, 800, 1500, 800, 80, 800, 1500, 800, 80, 1600, 0};

// Horn kinds (index + 1 is the "kind" number used everywhere):
//   1 Nathan K5LA chord, D#4 F#4 G#4 B4 D#5 (train-horn.com, from TrainWeb's bell list)
//   2 three-chime steam whistle, about 335/420/545 Hz (train-horn.com steam page)
//   3 Nathan P3 chord, C# E A = 277/330/440 Hz (train-horn.com old-train page, per TrainWeb)
//   4 European two-tone, 660 / 370 Hz alternating (EN 15153-2 nominal pair, per Zollner)
//   5 conductor's pea whistle, ~3.6 kHz (Acme Thunderer 660 blow tone per a retailer's listing);
//     the pea's warble rate is a choice
struct HornSpec { float hz[5]; uint8_t notes; uint8_t harmonics; float tilt; float breath; bool alternate; };
static const HornSpec HORNS[5] = {
  {{311.1f, 370.0f, 415.3f, 493.9f, 622.3f}, 5, 7, 1.1f, 0.00f, false},  // reed horn
  {{335.0f, 420.0f, 545.0f, 0, 0},           3, 3, 2.2f, 0.06f, false},  // steam whistle
  {{277.2f, 329.6f, 440.0f, 0, 0},           3, 7, 1.0f, 0.00f, false},  // P3 passenger horn
  {{660.0f, 370.0f, 0, 0, 0},                2, 6, 1.2f, 0.00f, true},   // EU two-tone
  {{3600.0f, 0, 0, 0, 0},                    1, 1, 1.0f, 0.10f, false},  // pea whistle
};
static const uint16_t ALL_ABOARD[] = {250, 120, 900, 0};   // "tweet ... tweeeet"

static volatile uint8_t hornKindReq = 0;   // 1..5, see above
static volatile uint8_t hornCallReq = 0;   // index into HORN_CALLS (kinds 1-3)
static volatile bool    allAboardReq = false;
static volatile bool    locoBellReq = false;   // ring the engine bell for a while
static volatile int8_t  sceneReq = -1;         // start scene of this train type
static volatile bool    sceneCancel = false;
static volatile bool    sceneActive = false;   // read by the control loop (lights)
static volatile bool    sceneDone = false;     // set once when a scene ends naturally
static volatile int8_t  sceneType = -1;        // train now playing, for the web page
static volatile uint8_t scenePhase = 0;        // 0 coming, 1 passing, 2 caboose, 3 leaving

struct HornState {
  uint8_t  kind = 0;        // 0 idle, else 1 + index into HORNS
  const uint16_t *pat = nullptr;
  uint8_t  step = 0;
  uint32_t left = 0;
  float    env = 0.0f, bend = 1.0f;
  uint32_t ph[5][7] = {};
  uint32_t vib = 0;
  float    hAmp[7] = {};
};

static void hornStart(HornState &H, uint8_t kind, const uint16_t *pat) {
  H.kind = kind; H.pat = pat; H.step = 0;
  H.left = pat[0] * (AUDIO_SAMPLE_RATE / 1000); H.bend = 0.96f;
  for (int k = 0; k < 7; k++) H.hAmp[k] = 1.0f / powf((float)(k + 1), HORNS[kind - 1].tilt);
}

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
    if ((H.step % 2) == 0 && H.pat[H.step - 1] > 200) H.bend = 0.96f;
  }
  if (H.env < 1e-4f) return 0.0f;
  float wobRate = H.kind == 5 ? 28.0f : 5.5f, wobDepth = H.kind == 5 ? 0.035f : 0.002f;  // pea trill
  H.vib += (uint32_t)(wobRate * 4294967296.0f / AUDIO_SAMPLE_RATE);
  const float wob = (1.0f + wobDepth * sineLut[H.vib >> (32 - SINE_BITS)]) * H.bend * pitch;
  float s = 0.0f;
  int n0 = 0, n1 = S.notes;
  if (S.alternate) { n0 = (H.step / 2) % 2; n1 = n0 + 1; }   // two-tone: one note per blast
  for (int n = n0; n < n1; n++) {
    float f0 = S.hz[n] * wob;
    for (int k = 1; k <= S.harmonics; k++) {
      float hz = f0 * k;
      if (hz > 0.45f * AUDIO_SAMPLE_RATE) break;
      s += H.hAmp[k - 1] * sineLut[H.ph[n][k - 1] >> (32 - SINE_BITS)];
      H.ph[n][k - 1] += (uint32_t)(hz * (4294967296.0f / AUDIO_SAMPLE_RATE));
    }
  }
  s /= (n1 - n0);
  if (S.breath > 0) s += S.breath * (((int32_t)(lcg(rng) >> 16) - 32768) / 32768.0f);
  return s * H.env;
}

// ---------------------------------------------------------------------------
// Engine bell / trolley gong: a struck voice independent of the crossing bell. A voice with
// bounceDelayS > 0 strikes twice ("clang-clang").
// ---------------------------------------------------------------------------
struct LocoBell {
  uint8_t  voice = 0xFF;
  float    env[6] = {}, mul[6] = {};
  uint32_t ph[6] = {};
  uint32_t toStrike = 0, bounceIn = 0;
};

static float locoBellSample(LocoBell &B, uint8_t voice, uint32_t &rng, float pitch, bool ringing) {
  const BellVoice &V = BELL_VOICES[voice];
  if (B.voice != voice) {
    B.voice = voice;
    for (int p = 0; p < V.n; p++) B.mul[p] = expf(-1.0f / (V.p[p].decay * AUDIO_SAMPLE_RATE));
  }
  bool strike = false;
  if (ringing) {
    if (B.toStrike == 0) {
      strike = true;
      B.toStrike = (uint32_t)(AUDIO_SAMPLE_RATE * 60.0f / V.defaultRate * (0.95f + 0.1f * rand01(rng)));
      if (V.bounceDelayS > 0) B.bounceIn = (uint32_t)(V.bounceDelayS * AUDIO_SAMPLE_RATE);
    }
    B.toStrike--;
  } else {
    B.toStrike = 0;
  }
  float lvl = 0.85f + 0.3f * rand01(rng);
  if (B.bounceIn && --B.bounceIn == 0) { strike = true; lvl *= V.bounceAmp; }
  if (strike) for (int p = 0; p < V.n; p++) B.env[p] = V.p[p].amp * lvl;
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
// Train types. Speeds: freight 40 mph (FRA Class 3 freight limit, 49 CFR 213.9); passenger
// 79 mph (top speed without cab signals or ATS, 49 CFR 236.0); steam 30 mph; European
// 120 km/h; Shinkansen 270 km/h (Tokaido line speeds 270-285 km/h; real Shinkansen lines have
// no level crossings, this one is for fun); trolley 15 mph. Steam: 4 exhaust beats per driving
// wheel turn (two double-acting cylinders, Trains magazine), 69 in drivers.
// Car and locomotive lengths and truck centres are typical values chosen for the sound.
// ---------------------------------------------------------------------------
struct Vehicle { float len, truckCentres, axleSpacing; uint8_t axlesPerTruck; };
struct TrainType {
  const char *name;
  float    speed;           // m/s
  float    tPass;           // s from start until the front reaches the crossing
  uint8_t  horn;            // horn kind 1-4, 0 = none
  const uint16_t *hornPat;  // scene pattern
  uint8_t  bellVoice;       // engine bell / gong voice, 0xFF = none
  Vehicle  loco; uint8_t locos;
  Vehicle  car;  uint8_t cars;
  bool     caboose;
  float    chuffPerM;       // steam exhaust beats per metre (0 = not steam)
  float    rumble, clicks, slack, squeal, hum, whoosh;  // effect levels 0..1
};
#define LOCO_BELL 11
#define TROLLEY_GONG 12
static const TrainType TRAINS[] = {
  // Freight: 2 six-axle diesels, 10 cars, caboose
  {"Freight train", 17.9f, 18.0f, 1, SCENE_HORN, LOCO_BELL,
   {21.0f, 14.0f, 2.0f, 3}, 2, {16.0f, 12.4f, 1.73f, 2}, 10, true, 0,
   1.0f, 1.0f, 1.0f, 0.15f, 0.0f, 0.0f},
  // Steam: 4 beats per turn of 69 in (1.753 m) drivers -> 4 / (pi * 1.753) beats per metre
  {"Steam train", 13.4f, 18.0f, 2, SCENE_HORN, LOCO_BELL,
   {25.0f, 15.0f, 1.9f, 3}, 1, {22.0f, 15.5f, 2.4f, 2}, 5, false, 0.7264f,
   0.7f, 0.9f, 0.3f, 0.1f, 0.0f, 0.0f},
  // Passenger / commuter: one diesel, 6 coaches, fast
  {"Passenger train", 35.3f, 18.0f, 3, SCENE_HORN, LOCO_BELL,
   {21.0f, 14.0f, 2.9f, 2}, 1, {26.0f, 18.3f, 2.6f, 2}, 6, false, 0,
   0.8f, 0.9f, 0.0f, 0.0f, 0.15f, 0.35f},
  // Bullet train: 16 cars, no horn, rising whine and a rush of air
  {"Bullet train", 75.0f, 9.0f, 0, nullptr, 0xFF,
   {25.0f, 17.5f, 2.5f, 2}, 1, {25.0f, 17.5f, 2.5f, 2}, 15, false, 0,
   0.5f, 0.6f, 0.0f, 0.0f, 0.6f, 1.0f},
  // European electric: one electric loco, 5 coaches, two-tone horn
  {"European electric", 33.3f, 14.0f, 4, SCENE_EURO, 0xFF,
   {19.0f, 10.0f, 3.0f, 2}, 1, {26.4f, 19.0f, 2.5f, 2}, 5, false, 0,
   0.7f, 0.9f, 0.0f, 0.0f, 0.8f, 0.3f},
  // Trolley / streetcar: one car, clang-clang gong, wheels squeal on the curve
  {"Trolley", 6.7f, 10.0f, 0, nullptr, TROLLEY_GONG,
   {14.0f, 8.0f, 1.8f, 2}, 1, {14.0f, 8.0f, 1.8f, 2}, 0, false, 0,
   0.4f, 0.7f, 0.0f, 1.0f, 0.3f, 0.0f},
};
static const int NUM_TRAINS = sizeof(TRAINS) / sizeof(TRAINS[0]);

#define SCENE_OFFSET_M     8.0f
#define SCENE_BELL_LEAD_S 14.0f    // engine bell starts this long before the train arrives
#define SCENE_END_PAD_S    4.0f    // crossing stays active this long after the last car
#define SOUND_SPEED_MPS  343.0f
#define MAX_AXLES 80

static float sceneAxles[MAX_AXLES];
static int   sceneAxleCount = 0;
static float sceneLengthM = 0.0f;

static void addVehicle(int &n, float &front, const Vehicle &v) {
  for (int t = -1; t <= 1; t += 2)
    for (int a = 0; a < v.axlesPerTruck && n < MAX_AXLES; a++) {
      float off = (a - (v.axlesPerTruck - 1) / 2.0f) * v.axleSpacing;
      sceneAxles[n++] = front + v.len / 2 + t * v.truckCentres / 2 + off;
    }
  front += v.len;
}

static void sceneBuildTrain(const TrainType &T) {
  int n = 0; float front = 0.0f;
  for (int i = 0; i < T.locos; i++) addVehicle(n, front, T.loco);
  if (T.chuffPerM > 0) addVehicle(n, front, Vehicle{15.0f, 9.0f, 1.6f, 2});   // steam tender
  for (int i = 0; i < T.cars; i++) addVehicle(n, front, T.car);
  if (T.caboose) addVehicle(n, front, Vehicle{11.0f, 7.0f, 1.6f, 2});
  sceneAxleCount = n; sceneLengthM = front;
  for (int i = 1; i < n; i++) {               // insertion sort, once per scene
    float v = sceneAxles[i]; int j = i - 1;
    while (j >= 0 && sceneAxles[j] > v) { sceneAxles[j + 1] = sceneAxles[j]; j--; }
    sceneAxles[j + 1] = v;
  }
}

struct Scene {
  bool     on = false;
  int8_t   type = -1;
  uint32_t n = 0;
  int      nextAxle = 0;
  float    chuffPos = 0;              // metres travelled, for exhaust beats
  uint8_t  chuffCount = 0;
  float    chuffEnv = 0, clickEnv = 0, thumpEnv = 0, clankEnv = 0;
  uint32_t thumpPh = 0, clankPh = 0, sqPh = 0, sqLfo = 0, humPh = 0, whinePh = 0;
  float    lp1 = 0, lp2 = 0, lp3 = 0, cp1 = 0, cp2 = 0, wp1 = 0, wp2 = 0;
  float    pitch = 1.0f, gain = 0.0f, rumble = 0.0f;
  bool     bellOn = false;
};

static inline float noise1(uint32_t &rng) { return ((int32_t)(lcg(rng) >> 16) - 32768) / 32768.0f; }

// Returns the scene's own sound and sets S.pitch / S.gain / S.bellOn for the horn and bell.
static float sceneSample(Scene &S, HornState &H, uint32_t &rng) {
  int8_t req = sceneReq;
  if (req >= 0) {
    sceneReq = -1; S = Scene(); S.on = true; S.type = req;
    sceneBuildTrain(TRAINS[req]);
    sceneActive = true; sceneDone = false; sceneType = req; scenePhase = 0;
  }
  if (sceneCancel) {
    sceneCancel = false;
    if (S.on) { S.on = false; sceneActive = false; sceneType = -1; H.kind = 0; }
  }
  if (!S.on) { S.bellOn = false; S.pitch = 1.0f; return 0.0f; }

  const TrainType &T = TRAINS[S.type];
  const float t = (float)S.n++ / AUDIO_SAMPLE_RATE;
  const float tLeave = T.tPass + sceneLengthM / T.speed;
  if (t > tLeave + SCENE_END_PAD_S) {
    S.on = false; sceneActive = false; sceneDone = true; sceneType = -1; return 0.0f;
  }
  const float hornAt = T.tPass - 16.0f;
  if (T.horn && S.n == (uint32_t)(fmaxf(0.5f, hornAt) * AUDIO_SAMPLE_RATE)) hornStart(H, T.horn, T.hornPat);

  // Front of the train: + = past the crossing
  const float x = T.speed * (t - T.tPass);
  const float r = sqrtf(x * x + SCENE_OFFSET_M * SCENE_OFFSET_M);
  const float vr = T.speed * x / r;
  S.pitch = SOUND_SPEED_MPS / (SOUND_SPEED_MPS + vr);
  S.gain = fmaxf(0.06f, SCENE_OFFSET_M / r);
  S.bellOn = T.bellVoice != 0xFF && t > T.tPass - SCENE_BELL_LEAD_S && t < T.tPass + 2.0f;
  scenePhase = x < 0 ? 0 : x < sceneLengthM - (T.caboose ? 14.0f : 0.0f) ? 1 : x < sceneLengthM ? 2 : 3;

  float near = x < 0 ? -x : (x < sceneLengthM ? 0 : x - sceneLengthM);
  const float target = SCENE_OFFSET_M / sqrtf(near * near + SCENE_OFFSET_M * SCENE_OFFSET_M);
  S.rumble += (target - S.rumble) * 0.0005f;
  const bool across = x >= 0 && x < sceneLengthM;

  float s = 0.0f;
  const float nz = noise1(rng);

  // Wheel clicks: each axle over the joint at x = 0
  while (S.nextAxle < sceneAxleCount && x >= sceneAxles[S.nextAxle]) {
    S.nextAxle++;
    float lv = T.clicks * (0.75f + 0.5f * rand01(rng));
    S.clickEnv = lv; S.thumpEnv = lv;
  }
  if (S.clickEnv > 1e-3f) { s += 0.9f * S.clickEnv * nz; S.clickEnv *= 0.9955f; }
  if (S.thumpEnv > 1e-3f) {
    s += 0.8f * S.thumpEnv * sineLut[S.thumpPh >> (32 - SINE_BITS)];
    S.thumpPh += (uint32_t)(180.0f * (4294967296.0f / AUDIO_SAMPLE_RATE));
    S.thumpEnv *= 0.9987f;
  }
  // Rolling rumble, roughly 150-450 Hz
  S.lp1 += (nz - S.lp1) * 0.12f; S.lp2 += (S.lp1 - S.lp2) * 0.12f; S.lp3 += (S.lp2 - S.lp3) * 0.04f;
  s += 2.2f * T.rumble * (S.lp2 - S.lp3) * S.rumble;

  // Steam exhaust: 4 beats per driver turn, the first of each four a little stronger
  if (T.chuffPerM > 0) {
    S.chuffPos += T.speed / AUDIO_SAMPLE_RATE;
    if (S.chuffPos * T.chuffPerM >= 1.0f) {
      S.chuffPos -= 1.0f / T.chuffPerM;
      S.chuffEnv = (S.chuffCount++ % 4 == 0) ? 1.0f : 0.75f;
    }
    S.cp1 += (nz - S.cp1) * 0.35f; S.cp2 += (S.cp1 - S.cp2) * 0.05f;   // ~300-1500 Hz "chuff"
    s += 1.6f * S.chuffEnv * (S.cp1 - S.cp2) * S.gain;
    S.chuffEnv *= 0.99975f;                                            // ~180 ms puff
  }
  // Freight slack action: an occasional clank between cars while the train is across
  if (T.slack > 0 && across && rand01(rng) < 0.6f / AUDIO_SAMPLE_RATE) S.clankEnv = T.slack;
  if (S.clankEnv > 1e-3f) {
    s += S.clankEnv * (0.6f * nz + 0.7f * sineLut[S.clankPh >> (32 - SINE_BITS)]);
    S.clankPh += (uint32_t)(910.0f * (4294967296.0f / AUDIO_SAMPLE_RATE));
    S.clankEnv *= 0.9992f;
  }
  // Wheel squeal on the curve: a narrow, wavering screech while wheels are across
  if (T.squeal > 0 && across) {
    S.sqLfo += (uint32_t)(3.0f * (4294967296.0f / AUDIO_SAMPLE_RATE));
    float f = 2600.0f * (1.0f + 0.03f * sineLut[S.sqLfo >> (32 - SINE_BITS)]);
    S.sqPh += (uint32_t)(f * (4294967296.0f / AUDIO_SAMPLE_RATE));
    float sw = 0.5f + 0.5f * sineLut[(S.sqLfo * 2) >> (32 - SINE_BITS)];
    s += 0.35f * T.squeal * sw * sineLut[S.sqPh >> (32 - SINE_BITS)];
  }
  // Electric traction hum (with Doppler): 400 Hz and its 2nd harmonic
  if (T.hum > 0) {
    S.humPh += (uint32_t)(400.0f * S.pitch * (4294967296.0f / AUDIO_SAMPLE_RATE));
    float h = sineLut[S.humPh >> (32 - SINE_BITS)] + 0.5f * sineLut[(S.humPh * 2) >> (32 - SINE_BITS)];
    s += 0.5f * T.hum * h * S.gain * S.gain;
  }
  // High-speed rush of air and a rising inverter whine
  if (T.whoosh > 0) {
    S.wp1 += (nz - S.wp1) * 0.5f; S.wp2 += (S.wp1 - S.wp2) * 0.08f;
    s += 1.4f * T.whoosh * (S.wp1 - S.wp2) * S.rumble * S.rumble;
    S.whinePh += (uint32_t)(1150.0f * S.pitch * (4294967296.0f / AUDIO_SAMPLE_RATE));
    s += 0.25f * T.whoosh * sineLut[S.whinePh >> (32 - SINE_BITS)] * S.gain * S.gain;
  }
  return s;
}

// ---------------------------------------------------------------------------
// Spoken "All aboard!" — a small formant (source-filter) speech synthesiser, so no recording
// is stored: a glottal pulse train (or noise for the stop bursts) through three resonators at
// the vowel formants. Vowel formants are the adult-male averages of Peterson & Barney (1952):
// "aw" F1 570 / F2 840 / F3 2410 Hz, "uh" 520 / 1190 / 2390 Hz. /l/ and /r/ use the textbook
// cues: /l/ low F1 and F2 near 1000 Hz; /r/ a deep F3 dip to about 1600 Hz. A conductor's shout:
// pitch rises on "-BOARD" and falls at the end. Each segment glides from the previous one.
// ---------------------------------------------------------------------------
struct Phone { uint16_t ms; uint16_t f1, f2, f3; uint8_t voice, noise; uint16_t f0; };  // levels 0-100
static const Phone ALL_ABOARD_SPEECH[] = {
  { 60, 570,  840, 2410,  40, 0, 150},   // "aa" onset
  {330, 570,  840, 2410, 100, 0, 165},   // "aaall"
  { 90, 360, 1000, 2400,  60, 0, 160},   // l
  { 80, 520, 1190, 2390,  80, 0, 150},   // "a-"
  { 70, 250,  800, 2300,   6, 0, 150},   // b closure (voice bar)
  { 12, 600,  900, 2400,  60, 35, 175},  // b release
  {420, 570,  840, 2410, 100, 0, 195},   // "-boooo"
  {130, 470, 1100, 1600,  85, 0, 150},   // r
  { 55, 300, 1600, 2600,   4, 0, 120},   // d closure
  { 25, 400, 1700, 2700,   0, 45, 120},  // d burst
  {  0, 0, 0, 0, 0, 0, 0},
};
static volatile bool voiceReq = false;
#define VOICE_GAIN 10.0f   // set so the voice is about as loud as the whistle after it

struct Resonator { float a = 0, b = 0, c = 0, y1 = 0, y2 = 0; };
static inline void resSet(Resonator &R, float f, float bw) {
  const float T = 1.0f / AUDIO_SAMPLE_RATE;
  R.c = -expf(-2.0f * 3.14159265f * bw * T);
  R.b = 2.0f * expf(-3.14159265f * bw * T) * cosf(2.0f * 3.14159265f * f * T);
  R.a = 1.0f - R.b - R.c;
}
static inline float resRun(Resonator &R, float x) {
  float y = R.a * x + R.b * R.y1 + R.c * R.y2; R.y2 = R.y1; R.y1 = y; return y;
}

// Voice v2 ("warmer"): a Klatt-style CASCADE of five resonators (F1-F3 from the table, plus
// fixed F4 3300 Hz / F5 3750 Hz, Klatt 1980 defaults) so the formant levels fall out naturally,
// wider bandwidths (90/110/170/250/200 Hz) so the formants ring less, and a smooth
// Rosenberg-style glottal pulse (open quotient 0.6) differentiated for lip radiation instead of
// a raw impulse. Breathy aspiration follows the glottal opening; small jitter, shimmer and
// vibrato, plus a second source 0.6 % flat, make it less buzzy. A 7 kHz low-pass removes fizz.
struct Voice {
  bool on = false;
  int seg = 0; uint32_t pos = 0, len = 0, n = 0;
  float ph1 = 0, ph2 = 0, prevFlow = 0, prevOut = 0, tilt = 0, lp = 0, amp = 0, nAmp = 0, shim = 1.0f;
  uint32_t vib = 0;
  Resonator r1, r2, r3, r4, r5;
};

static inline float rosenberg(float p) {        // glottal flow, 0..1, open quotient 0.6
  const float OQ = 0.6f;
  if (p >= OQ) return 0.0f;
  float x = p / OQ;
  return 6.75f * (x * x - x * x * x);           // peak 1 at x = 2/3
}

static float voiceSample(Voice &V, uint32_t &rng) {
  if (voiceReq) {
    voiceReq = false; V = Voice(); V.on = true;
    V.len = ALL_ABOARD_SPEECH[0].ms * (AUDIO_SAMPLE_RATE / 1000);
    resSet(V.r4, 3300, 250); resSet(V.r5, 3750, 200);
  }
  if (!V.on) return 0.0f;
  const Phone &P = ALL_ABOARD_SPEECH[V.seg];
  const Phone &Q = ALL_ABOARD_SPEECH[V.seg > 0 ? V.seg - 1 : 0];
  float k = fminf(1.0f, (float)V.pos / (0.4f * V.len + 1));   // glide over 40 % of the segment
  auto mix = [k](float a, float b) { return a + (b - a) * k; };
  if ((V.n & 31) == 0) {
    resSet(V.r1, mix(Q.f1, P.f1), 90); resSet(V.r2, mix(Q.f2, P.f2), 110); resSet(V.r3, mix(Q.f3, P.f3), 170);
  }
  V.amp += (P.voice / 100.0f - V.amp) * 0.004f;
  V.nAmp += (P.noise / 100.0f - V.nAmp) * 0.05f;

  V.vib += (uint32_t)(4.5f * 4294967296.0f / AUDIO_SAMPLE_RATE);
  const float f0 = mix(Q.f0, P.f0) * (1.0f + 0.008f * sineLut[V.vib >> (32 - SINE_BITS)]);
  V.ph1 += f0 * (1.0f + 0.006f * (rand01(rng) - 0.5f)) / AUDIO_SAMPLE_RATE;      // jitter
  if (V.ph1 >= 1.0f) { V.ph1 -= 1.0f; V.shim = 0.97f + 0.06f * rand01(rng); }  // shimmer
  V.ph2 += f0 * 0.994f / AUDIO_SAMPLE_RATE;
  if (V.ph2 >= 1.0f) V.ph2 -= 1.0f;
  const float flow = (rosenberg(V.ph1) * V.shim + 0.45f * rosenberg(V.ph2)) * V.amp;
  float src = (flow - V.prevFlow) * 40.0f;        // lip radiation: differentiate the flow
  V.prevFlow = flow;
  V.tilt += (src - V.tilt) * 1.0f;                // gentle spectral tilt
  src = V.tilt + noise1(rng) * (0.06f * flow + 0.6f * V.nAmp);   // breath + stop bursts

  float s = resRun(V.r5, resRun(V.r4, resRun(V.r3, resRun(V.r2, resRun(V.r1, src)))));
  const float pre = s + 2.5f * (s - V.prevOut);   // gentle high shelf: restores F3 clarity
  V.prevOut = s;
  V.lp += (pre - V.lp) * 0.9f;                    // ~7 kHz low-pass
  V.n++;
  if (++V.pos >= V.len) {
    V.seg++; V.pos = 0;
    if (ALL_ABOARD_SPEECH[V.seg].ms == 0) { V.on = false; return 0.0f; }
    V.len = ALL_ABOARD_SPEECH[V.seg].ms * (AUDIO_SAMPLE_RATE / 1000);
  }
  return V.lp * 0.18f;
}
// OFF: stop every sound (fades out over ~30 ms in the audio task)
static volatile bool silenceAll = false;
