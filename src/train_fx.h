#pragma once
// Train sound effects, all synthesised in the audio task (no samples):
//   - horns and whistles playing North American rule-book horn signals
//   - locomotive bell and trolley gong (struck voices from bells.h)
//   - "A train comes by" scenes for six train types: horn/bell approaching with Doppler shift
//     and 1/r distance fade, wheel clicks over a rail joint, rumble, and per-type extras
//     (steam chuffs, slack clanks, wheel squeal, motor hum, high-speed whoosh).
//   - the conductor's "All aboard!" whistle.
// Sources and the values that are choices rather than data: docs/bell-measurements.md.
// Included from audio_engine.h.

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
  {"Calling for signals: four shorts",       {500, 350, 500, 350, 500, 350, 500, 0}},
  {"Check train for brake leaks: short long", {550, 450, 2000, 0}},
  {"Answering flagman's stop: short short long", {500, 350, 500, 450, 2000, 0}},
  {"Brakes applied while standing: short",   {650, 0}},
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
  {{310.8f, 366.2f, 416.2f, 484.0f, 622.2f}, 5, 7, 1.1f, 0.02f, false},  // K5LA, pitches as measured
  {{335.0f, 420.0f, 545.0f, 0, 0},           3, 3, 2.2f, 0.06f, false},  // steam whistle
  {{277.2f, 329.6f, 440.0f, 0, 0},           3, 7, 1.0f, 0.00f, false},  // P3 passenger horn
  {{660.0f, 370.0f, 0, 0, 0},                2, 6, 1.2f, 0.00f, true},   // EU two-tone
  {{3600.0f, 0, 0, 0, 0},                    1, 1, 1.0f, 0.10f, false},  // pea whistle
};
// Level of harmonics 1-7 of each K5LA bell, measured from a real horn (Freesound 554502, CC0;
// docs/bell-measurements.md). The other horns use a simple harmonic roll-off.
static const float K5LA_HARM[5][7] = {
  {0.84f, 0.30f, 0.21f, 0.27f, 0.24f, 0.21f, 0.24f},
  {0.75f, 0.94f, 0.34f, 0.75f, 0.19f, 0.17f, 0.24f},
  {1.19f, 0.60f, 0.27f, 0.24f, 0.15f, 0.12f, 0.17f},
  {0.34f, 1.06f, 0.34f, 0.24f, 0.30f, 0.17f, 0.08f},
  {0.30f, 0.27f, 0.21f, 0.12f, 0.05f, 0.04f, 0.03f},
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
  uint32_t ph[5] = {}, inc[5] = {};
  uint32_t vib = 0, tick = 0;
  float    noteEnv[5] = {};      // each bell speaks at its own speed
  bool     human = false;        // vary blast lengths a little, like a hand on the valve
};

#define HORN_WAVE_BITS 10
#define HORN_WAVE (1 << HORN_WAVE_BITS)
#include <stdlib.h>
static float (*hornWave)[HORN_WAVE + 1] = nullptr;   // 5 tables, 20 KB, from the heap (see hornAlloc)
static inline bool hornAlloc() {
  if (!hornWave) hornWave = (float (*)[HORN_WAVE + 1])malloc(5 * sizeof *hornWave);
  return hornWave != nullptr;
}
#define CTRL 16        // slow controls (pitch, distance) update every 16 samples, 0.5 ms

static void hornStart(HornState &H, uint8_t kind, const uint16_t *pat, bool human = false) {
  if (!hornAlloc()) { H.kind = 0; return; }      // no memory: stay silent
  H.kind = kind; H.pat = pat; H.step = 0;
  H.left = pat[0] * (AUDIO_SAMPLE_RATE / 1000); H.bend = 0.96f;
  H.human = human;
  // Build one cycle of each note, all its harmonics included, so playing it costs one table
  // read. Harmonic phases are spread (Schroeder): same sound, lower peaks.
  static uint8_t built = 0;
  if (built == kind) return;
  built = kind;
  const HornSpec &S = HORNS[kind - 1];
  float roll[7];
  for (int k = 0; k < 7; k++) roll[k] = 1.0f / powf((float)(k + 1), S.tilt);
  for (int n = 0; n < S.notes; n++)
    for (int i = 0; i <= HORN_WAVE; i++) {
      float s = 0.0f;
      for (int k = 0; k < S.harmonics; k++) {
        s += (kind == 1 ? K5LA_HARM[n][k] : roll[k]) * lutSin((uint32_t)(k + 1) * ((uint32_t)i << (32 - HORN_WAVE_BITS)) + (uint32_t)((14 - (k * (k + 1)) % 14) * 306783378u));
      }
      hornWave[n][i] = s;
    }
}
static HOT float hornDry(HornState &H, uint32_t &rng, float pitch) {
  if (!H.kind) return 0.0f;
  const HornSpec &S = HORNS[H.kind - 1];
  const bool on = (H.step % 2) == 0;
  H.env += ((on ? 1.0f : 0.0f) - H.env) * (on ? K_LP(0.0008) : K_LP(0.0004));  // ~60 ms on, ~120 ms off
  if (on) H.bend += (1.0f - H.bend) * K_LP(0.0006);
  if (H.left && --H.left == 0) {
    H.step++;
    if (H.pat[H.step] == 0) { H.kind = 0; return 0.0f; }
    H.left = H.pat[H.step] * (AUDIO_SAMPLE_RATE / 1000);
    if (H.human) H.left = (uint32_t)(H.left * (0.93f + 0.14f * rand01(rng)));
    if ((H.step % 2) == 0 && H.pat[H.step - 1] > 200) H.bend = 0.96f;
  }
  if (H.env < 1e-4f) return 0.0f;
  if (H.tick++ % CTRL == 0) {
    const float wobRate = H.kind == 5 ? 28.0f : 5.5f, wobDepth = H.kind == 5 ? 0.035f : 0.002f;  // pea trill
    H.vib += (uint32_t)(wobRate * CTRL * 4294967296.0f / AUDIO_SAMPLE_RATE);
    const float wob = (1.0f + wobDepth * lutSin(H.vib)) * H.bend * pitch * (4294967296.0f / AUDIO_SAMPLE_RATE);
    for (int n = 0; n < S.notes; n++) H.inc[n] = (uint32_t)(S.hz[n] * wob);
  }
  float s = 0.0f;
  int n0 = 0, n1 = S.notes;
  if (S.alternate) { n0 = (H.step / 2) % 2; n1 = n0 + 1; }   // two-tone: one note per blast
  const float to = on ? 1.0f : 0.0f;
  for (int n = n0; n < n1; n++) {
    static const float SPEAK[5] = {K_LP(0.0011), K_LP(0.0017), K_LP(0.0014), K_LP(0.0024), K_LP(0.0030)};
    H.noteEnv[n] += (to - H.noteEnv[n]) * SPEAK[n];
    const uint32_t i = H.ph[n] >> (32 - HORN_WAVE_BITS);
    const float f = (float)(H.ph[n] & ((1u << (32 - HORN_WAVE_BITS)) - 1)) * (1.0f / (1u << (32 - HORN_WAVE_BITS)));
    const float b = hornWave[n][i] + (hornWave[n][i + 1] - hornWave[n][i]) * f;
    s += S.notes == 5 ? b * H.noteEnv[n] : b;
    H.ph[n] += H.inc[n];
  }  static const float PER[6] = {0, 1.0f, 1.0f / 2, 1.0f / 3, 1.0f / 4, 1.0f / 5};
  s *= PER[n1 - n0];
  if (S.breath > 0) s += S.breath * noise1(rng);
  return s * H.env;
}

// Open-air echo for the horns: three soft reflections, 0.12-0.35 s late. (A choice.)
#define HORN_ECHO 16384
#define ECHO_AT(s) ((uint32_t)((s) * AUDIO_SAMPLE_RATE))
static int16_t hornEcho[HORN_ECHO];      // samples x 8192
static uint32_t hornEchoN = 0;
static float hornEchoLp = 0.0f;
static void hornEchoClear() { for (int i = 0; i < HORN_ECHO; i++) hornEcho[i] = 0; hornEchoLp = 0.0f; }
static HOT float hornSample(HornState &H, uint32_t &rng, float pitch) {
  // Trims that make the horns about equally loud (K5LA, steam, P3, EU, pea whistle)
  static const float TRIM[6] = {1.0f, 1.0f, 0.95f, 0.63f, 0.43f, 0.45f};
  const float trim = TRIM[H.kind];
  const float x = hornDry(H, rng, pitch) * trim;
  const uint32_t i = hornEchoN++;
  const float r = (0.22f * hornEcho[(i - ECHO_AT(0.1183f)) & (HORN_ECHO - 1)] + 0.16f * hornEcho[(i - ECHO_AT(0.2313f)) & (HORN_ECHO - 1)]
                + 0.11f * hornEcho[(i - ECHO_AT(0.3493f)) & (HORN_ECHO - 1)]) * (1.0f / 8192.0f);
  hornEchoLp += (r - hornEchoLp) * K_LP(0.35);
  hornEcho[i & (HORN_ECHO - 1)] = echoPack(x + 0.30f * hornEchoLp, 8192.0f);
  return x + hornEchoLp;
}

// ---------------------------------------------------------------------------
// Engine bell / trolley gong: a struck voice independent of the crossing bell. A voice with
// bounceDelayS > 0 strikes twice ("clang-clang").
// ---------------------------------------------------------------------------
struct LocoBell {
  uint8_t  voice = 0xFF;
  float    env[6] = {}, mul[6] = {};
  uint32_t ph[6] = {}, inc[6] = {};
  uint32_t toStrike = 0, bounceIn = 0, tick = 0;
};

static HOT float locoBellSample(LocoBell &B, uint8_t voice, uint32_t &rng, float pitch, bool ringing) {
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
  float lvl = 1.0f;
  if (B.bounceIn && --B.bounceIn == 0) { strike = true; lvl = V.bounceAmp; }
  if (strike) {
    lvl *= 0.85f + 0.3f * rand01(rng);
    for (int p = 0; p < V.n; p++) B.env[p] = V.p[p].amp * lvl;
  }
  if (B.tick++ % CTRL == 0)
    for (int p = 0; p < V.n; p++)
      B.inc[p] = (uint32_t)(V.baseHz * V.p[p].ratio * pitch * (4294967296.0f / AUDIO_SAMPLE_RATE));
  float s = 0.0f;
  for (int p = 0; p < V.n; p++) {
    if (B.env[p] > 1e-4f) {
      s += B.env[p] * lutSin(B.ph[p]);
      B.env[p] *= B.mul[p];
    }
    B.ph[p] += B.inc[p];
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
  float    chuffPos = 0;              // fraction of an exhaust beat
  uint8_t  chuffCount = 0;
  float    chuffEnv = 0, clickEnv = 0, thumpEnv = 0, clankEnv = 0;
  uint32_t thumpPh = 0, clankPh = 0, sqPh = 0, sqLfo = 0, humPh = 0, whinePh = 0;
  float    lp1 = 0, lp2 = 0, lp3 = 0, cp1 = 0, cp2 = 0, wp1 = 0, wp2 = 0;
  float    pitch = 1.0f, gain = 0.0f, rumble = 0.0f;
  bool     bellOn = false, horned = false, across = false;
  float    target = 0.0f, gain2 = 0.0f, chuffStep = 0.0f;
  uint32_t humInc = 0, whineInc = 0;
};


// Returns the scene's own sound and sets S.pitch / S.gain / S.bellOn for the horn and bell.
static HOT float sceneSample(Scene &S, HornState &H, uint32_t &rng) {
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
  if (S.n % CTRL == 0) {   // where the train is: every 0.5 ms is plenty
    const float t = (float)S.n / AUDIO_SAMPLE_RATE;
    if (t > T.tPass + sceneLengthM / T.speed + SCENE_END_PAD_S) {
      S.on = false; sceneActive = false; sceneDone = true; sceneType = -1; return 0.0f;
    }
    if (T.horn && !S.horned && t >= fmaxf(0.5f, T.tPass - 16.0f)) { S.horned = true; hornStart(H, T.horn, T.hornPat); }
    // Front of the train: + = past the crossing
    const float x = T.speed * (t - T.tPass);
    const float r = sqrtf(x * x + SCENE_OFFSET_M * SCENE_OFFSET_M);
    S.pitch = SOUND_SPEED_MPS / (SOUND_SPEED_MPS + T.speed * x / r);
    S.gain = fmaxf(0.06f, SCENE_OFFSET_M / r); S.gain2 = S.gain * S.gain;
    S.bellOn = T.bellVoice != 0xFF && t > T.tPass - SCENE_BELL_LEAD_S && t < T.tPass + 2.0f;
    scenePhase = x < 0 ? 0 : x < sceneLengthM - (T.caboose ? 14.0f : 0.0f) ? 1 : x < sceneLengthM ? 2 : 3;
    const float near = x < 0 ? -x : (x < sceneLengthM ? 0 : x - sceneLengthM);
    S.target = SCENE_OFFSET_M / sqrtf(near * near + SCENE_OFFSET_M * SCENE_OFFSET_M);
    S.across = x >= 0 && x < sceneLengthM;
    S.chuffStep = T.speed * T.chuffPerM / AUDIO_SAMPLE_RATE;
    S.humInc = (uint32_t)(400.0f * S.pitch * (4294967296.0f / AUDIO_SAMPLE_RATE));
    S.whineInc = (uint32_t)(1150.0f * S.pitch * (4294967296.0f / AUDIO_SAMPLE_RATE));
    while (S.nextAxle < sceneAxleCount && x >= sceneAxles[S.nextAxle]) {   // an axle over the joint
      S.nextAxle++;
      S.clickEnv = S.thumpEnv = T.clicks * (0.75f + 0.5f * rand01(rng));
    }
    // Freight slack action: an occasional clank between cars while the train is across
    if (T.slack > 0 && S.across && rand01(rng) < 0.9f * CTRL / AUDIO_SAMPLE_RATE) S.clankEnv = T.slack;
  }
  S.n++;
  S.rumble += (S.target - S.rumble) * K_LP(0.0005);
  const bool across = S.across;
  float s = 0.0f;
  const float nz = noise1(rng);  if (S.clickEnv > 1e-3f) { s += 0.9f * S.clickEnv * nz; S.clickEnv *= K_DK(0.9955); }
  if (S.thumpEnv > 1e-3f) {
    s += 0.8f * S.thumpEnv * lutSin(S.thumpPh);
    S.thumpPh += (uint32_t)(180.0f * (4294967296.0f / AUDIO_SAMPLE_RATE));
    S.thumpEnv *= K_DK(0.9987);
  }
  // Rolling rumble, roughly 150-450 Hz
  S.lp1 += (nz - S.lp1) * K_LP(0.12); S.lp2 += (S.lp1 - S.lp2) * K_LP(0.12); S.lp3 += (S.lp2 - S.lp3) * K_LP(0.04);
  s += 2.2f * T.rumble * (S.lp2 - S.lp3) * S.rumble;

  // Steam exhaust: 4 beats per driver turn, the first of each four a little stronger
  if (T.chuffPerM > 0) {
    S.chuffPos += S.chuffStep;
    if (S.chuffPos >= 1.0f) {
      S.chuffPos -= 1.0f;
      S.chuffEnv = (S.chuffCount++ % 4 == 0) ? 1.0f : 0.75f;
    }
    S.cp1 += (nz - S.cp1) * K_LP(0.35); S.cp2 += (S.cp1 - S.cp2) * K_LP(0.05);   // ~300-1500 Hz "chuff"
    s += 1.6f * S.chuffEnv * (S.cp1 - S.cp2) * S.gain;
    S.chuffEnv *= K_DK(0.99975);                                            // ~180 ms puff
  }
  if (S.clankEnv > 1e-3f) {
    s += S.clankEnv * (0.6f * nz + 0.7f * lutSin(S.clankPh));
    S.clankPh += (uint32_t)(910.0f * (4294967296.0f / AUDIO_SAMPLE_RATE));
    S.clankEnv *= K_DK(0.9992);
  }
  // Wheel squeal on the curve: a narrow, wavering screech while wheels are across
  if (T.squeal > 0 && across) {
    S.sqLfo += (uint32_t)(3.0f * (4294967296.0f / AUDIO_SAMPLE_RATE));
    float f = 2600.0f * (1.0f + 0.03f * lutSin(S.sqLfo));
    S.sqPh += (uint32_t)(f * (4294967296.0f / AUDIO_SAMPLE_RATE));
    float sw = 0.5f + 0.5f * lutSin((S.sqLfo * 2));
    s += 0.35f * T.squeal * sw * lutSin(S.sqPh);
  }
  // Electric traction hum (with Doppler): 400 Hz and its 2nd harmonic
  if (T.hum > 0) {
    S.humPh += S.humInc;
    float h = lutSin(S.humPh) + 0.5f * lutSin((S.humPh * 2));
    s += 0.5f * T.hum * h * S.gain2;
  }
  // High-speed rush of air and a rising inverter whine
  if (T.whoosh > 0) {
    S.wp1 += (nz - S.wp1) * K_LP(0.5); S.wp2 += (S.wp1 - S.wp2) * K_LP(0.08);
    s += 1.4f * T.whoosh * (S.wp1 - S.wp2) * S.rumble * S.rumble;
    S.whinePh += S.whineInc;
    s += 0.25f * T.whoosh * lutSin(S.whinePh) * S.gain2;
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
// "Reset!" (ree-SET), said after a reset (Select + Start held 5 s). Vowels from the same source: Peterson & Barney
// (1952) "ih" 390 / 1990 / 2550 Hz, "eh" 530 / 1840 / 2480 Hz; /r/ the F3 dip as above. /s/ and
// the /t/ burst are frication (f1 = 0 below): high-passed noise added beside the vocal tract, as in
// Klatt's (1980) parallel branch, since the sibilant band (about 4-8 kHz) is far above the vowel
// formants. The stress, and the pitch peak, are on "-SET".
static const Phone RESET_SPEECH[] = {
  { 50, 350, 1100, 1600,  50, 0, 135},   // r onset
  { 70, 360, 1250, 1700,  90, 0, 140},   // r
  {130, 390, 1990, 2550,  90, 0, 145},   // "ree"
  {150,   0,    0,    0,   0, 80, 170},  // s (frication)
  { 40, 500, 1800, 2450,  70, 0, 200},   // "eh" onset
  {230, 530, 1840, 2480, 100, 0, 185},   // "-SEH"
  { 70, 450, 1800, 2600,   0, 0, 150},   // t closure
  { 35,   0,    0,    0,   0, 70, 150},  // t burst (frication)
  {  0, 0, 0, 0, 0, 0, 0},
};
// "Six, seven, reset!" (Dale, 2026-12-21), said after a reset. Same voice and sources as above:
// "ih" and "eh" from Peterson & Barney; the schwa in "-ven" is the neutral tract, about
// 500 / 1500 / 2500 Hz; /n/ a nasal murmur with F1 near 250 Hz; /v/ voicing plus a little noise;
// /k/ a closure then a burst. The /n/ and /v/ values are textbook approximations, tuned by ear.
static const Phone SIX_SEVEN_RESET_SPEECH[] = {
  {140,   0,    0,    0,   0, 75, 150},  // s
  { 20, 390, 1990, 2550,  60, 0, 150},   // "ih" onset
  {150, 390, 1990, 2550,  95, 0, 150},   // "SIH"
  { 60, 300, 2100, 2700,   0, 0, 140},   // k closure
  { 30,   0,    0,    0,   0, 55, 140},  // k burst
  {150,   0,    0,    0,   0, 70, 140},  // s
  {170, 390, 1990, 2550,   0, 0, 150},   // pause
  {130,   0,    0,    0,   0, 75, 160},  // s
  { 30, 500, 1800, 2450,  70, 0, 185},   // "eh" onset
  {170, 530, 1840, 2480, 100, 0, 175},   // "SEH"
  { 70, 300, 1500, 2400,  45, 25, 150},  // v
  { 90, 500, 1500, 2500,  80, 0, 140},   // "uh"
  {110, 250, 1100, 2500,  55, 0, 125},   // n
  {190, 250, 1100, 2500,   0, 0, 130},   // pause
  { 50, 350, 1100, 1600,  50, 0, 135},   // then "Reset!" as above
  { 70, 360, 1250, 1700,  90, 0, 140},
  {130, 390, 1990, 2550,  90, 0, 145},
  {150,   0,    0,    0,   0, 80, 170},
  { 40, 500, 1800, 2450,  70, 0, 200},
  {230, 530, 1840, 2480, 100, 0, 185},
  { 70, 450, 1800, 2600,   0, 0, 150},
  { 35,   0,    0,    0,   0, 70, 150},
  {  0, 0, 0, 0, 0, 0, 0},
};
static volatile bool voiceReq = false;
static volatile bool resetSayReq = false;          // say "Reset!" once any fade-out has finished
static const Phone *voiceText = ALL_ABOARD_SPEECH;  // what the next voiceReq says
#define FRIC_GAIN  0.5f   // frication level beside the voice; see tools/bell-analysis (estimate)
#define FRIC_K (1.0f - expf(-2.0f * 3.14159265f * 3000.0f / AUDIO_SAMPLE_RATE))   // 3 kHz one-pole
#define VOICE_GAIN 2.2f   // set so the voice is about as loud as the whistle after it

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
  const Phone *ph = ALL_ABOARD_SPEECH;
  int seg = 0; uint32_t pos = 0, len = 0, n = 0;
  float fric = 0, fl1 = 0, fl2 = 0, fh = 0;          // frication branch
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

static HOT float voiceSample(Voice &V, uint32_t &rng) {
  if (voiceReq) {
    voiceReq = false; V = Voice(); V.ph = voiceText; V.on = true;
    V.len = V.ph[0].ms * (AUDIO_SAMPLE_RATE / 1000);
    resSet(V.r4, 3300, 250); resSet(V.r5, 3750, 200);
  }
  if (!V.on) return 0.0f;
  const Phone &P = V.ph[V.seg];
  const Phone &Q0 = V.ph[V.seg > 0 ? V.seg - 1 : 0];
  const bool fricOnly = P.f1 == 0;                 // frication: keep the tract where it was
  const Phone &Q = Q0.f1 == 0 ? P : Q0;            // no glide out of a frication segment
  float k = fminf(1.0f, (float)V.pos / (0.4f * V.len + 1));   // glide over 40 % of the segment
  auto mix = [k](float a, float b) { return a + (b - a) * k; };
  if ((V.n & 31) == 0 && !fricOnly) {
    resSet(V.r1, mix(Q.f1, P.f1), 90); resSet(V.r2, mix(Q.f2, P.f2), 110); resSet(V.r3, mix(Q.f3, P.f3), 170);
  }
  V.amp += (P.voice / 100.0f - V.amp) * K_LP(0.004);
  V.nAmp += ((fricOnly ? 0 : P.noise) / 100.0f - V.nAmp) * K_LP(0.05);
  V.fric += ((fricOnly ? P.noise : 0) / 100.0f - V.fric) * K_LP(0.05);

  V.vib += (uint32_t)(4.5f * 4294967296.0f / AUDIO_SAMPLE_RATE);
  const float f0 = mix(Q0.f0, P.f0) * (1.0f + 0.008f * lutSin(V.vib));
  V.ph1 += f0 * (1.0f + 0.006f * (rand01(rng) - 0.5f)) / AUDIO_SAMPLE_RATE;      // jitter
  if (V.ph1 >= 1.0f) { V.ph1 -= 1.0f; V.shim = 0.97f + 0.06f * rand01(rng); }  // shimmer
  V.ph2 += f0 * 0.994f / AUDIO_SAMPLE_RATE;
  if (V.ph2 >= 1.0f) V.ph2 -= 1.0f;
  const float flow = (rosenberg(V.ph1) * V.shim + 0.45f * rosenberg(V.ph2)) * V.amp;
  float src = (flow - V.prevFlow) * 40.0f * RATE_SCALE;        // lip radiation: differentiate the flow
  V.prevFlow = flow;
  V.tilt += (src - V.tilt) * 1.0f;                // gentle spectral tilt
  src = V.tilt + noise1(rng) * (0.06f * flow + 0.6f * V.nAmp);   // breath + stop bursts

  float s = resRun(V.r5, resRun(V.r4, resRun(V.r3, resRun(V.r2, resRun(V.r1, src)))));
  const float pre = s + 2.5f * RATE_SCALE * (s - V.prevOut);   // gentle high shelf: restores F3 clarity
  V.prevOut = s;
  V.lp += (pre - V.lp) * K_LP(0.9);                    // ~7 kHz low-pass
  float fr = 0.0f;
  if (V.fric > 1e-3f) {                                // frication: noise high-passed twice at ~3 kHz
    const float nz = noise1(rng);
    V.fl1 += (nz - V.fl1) * FRIC_K; const float h1 = nz - V.fl1;
    V.fl2 += (h1 - V.fl2) * FRIC_K; fr = (h1 - V.fl2) * V.fric * FRIC_GAIN;
  }  V.n++;
  if (++V.pos >= V.len) {
    V.seg++; V.pos = 0;
    if (V.ph[V.seg].ms == 0) { V.on = false; return 0.0f; }
    V.len = V.ph[V.seg].ms * (AUDIO_SAMPLE_RATE / 1000);
  }
  return V.lp * 0.18f + fr;
}
// OFF: stop every sound (fades out over ~30 ms in the audio task)
static volatile bool silenceAll = false;
