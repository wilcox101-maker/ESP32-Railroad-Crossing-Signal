#pragma once
// Bell voice definitions. Every sound is synthesised in real time (no samples).
//   cmod == 0 : struck voice — sum of exponentially decaying partials + hammer click
//   cmod == 1 : continuous two-tone warble (yodel)
//   cmod == 2 : continuous pulsed electronic tone (on/off beeps)
//   cmod == 3 : continuous siren wail (slow sine sweep)
// For continuous voices "rate" is modulation cycles per minute.
// These are stylised impressions of each family of device, tuned by ear — not recordings.

struct Partial { float ratio, amp, decay; };  // freq ratio to base, relative amp, decay time (s)

struct BellVoice {
  const char *name;
  float    baseHz;       // fundamental at 100 % tune
  Partial  p[6];
  uint8_t  n;            // partials in use
  float    clickAmp;     // hammer/striker transient level
  float    clickDecayS;  // transient decay time
  float    jitter;       // strike timing randomisation (fraction of interval)
  float    bounceDelayS; // secondary hammer bounce (0 = none)
  float    bounceAmp;
  float    level;        // output normalisation
  uint16_t defaultRate;  // strikes (or modulation cycles) per minute
  uint8_t  cmod;         // 0 struck, 1 yodel, 2 pulsed, 3 wail
};

#define NP {0,0,1}
static const BellVoice BELL_VOICES[] = {
  // 0 — Electromechanical gong (North American classic): hammer on a steel dome, long ring.
  {"Mechanical gong (US classic)", 900.0f,
   {{1.00f,1.00f,0.90f},{2.00f,0.45f,0.55f},{2.92f,0.38f,0.38f},
    {4.16f,0.22f,0.24f},{5.43f,0.14f,0.16f},{6.80f,0.08f,0.10f}}, 6,
   0.35f, 0.003f, 0.02f, 0.0f, 0.0f, 1.00f, 120, 0},

  // 1 — Electronic bell (e-bell): speaker "ding", clean and short.
  {"Electronic bell (US e-bell)", 1250.0f,
   {{1.00f,1.00f,0.28f},{2.00f,0.32f,0.14f},{3.00f,0.16f,0.09f},{4.20f,0.08f,0.05f},NP,NP}, 4,
   0.08f, 0.0015f, 0.00f, 0.0f, 0.0f, 1.15f, 160, 0},

  // 2 — Pneumatic / heavy classic gong: lower, heavier, hammer bounce, uneven cadence.
  {"Pneumatic classic (heavy gong)", 620.0f,
   {{1.00f,1.00f,1.40f},{2.41f,0.60f,0.90f},{3.88f,0.45f,0.60f},
    {5.20f,0.30f,0.40f},{6.90f,0.20f,0.25f},{8.60f,0.10f,0.15f}}, 6,
   0.60f, 0.006f, 0.08f, 0.035f, 0.30f, 0.85f, 100, 0},

  // 3 — Electronic chime: soft, near-pure tone.
  {"Electronic chime (tone)", 1000.0f,
   {{1.00f,1.00f,0.35f},{3.00f,0.12f,0.10f},NP,NP,NP,NP}, 2,
   0.00f, 0.001f, 0.00f, 0.0f, 0.0f, 1.20f, 180, 0},

  // 4 — Two-tone yodel alarm (UK style).
  {"Two-tone yodel alarm (UK)", 700.0f,
   {{1.00f,1.00f,1},{3.00f,0.28f,1},{5.00f,0.12f,1},NP,NP,NP}, 3,
   0.0f, 0.001f, 0.0f, 0.0f, 0.0f, 1.60f, 200, 1},

  // 5 — Trembler bell (Russia / CIS style): electromechanical hammer buzzing on a small
  //     gong, a continuous rapid ring.
  {"Trembler bell (Russia / CIS)", 1450.0f,
   {{1.00f,1.00f,0.12f},{2.31f,0.50f,0.08f},{3.70f,0.30f,0.05f},{5.10f,0.15f,0.03f},NP,NP}, 4,
   0.20f, 0.0015f, 0.04f, 0.0f, 0.0f, 0.75f, 840, 0},

  // 6 — Japanese electronic crossing alarm ("kan-kan"): a bright two-tone struck sound.
  {"Japanese electronic (kan-kan)", 740.0f,
   {{1.00f,1.00f,0.30f},{1.19f,0.85f,0.30f},{2.00f,0.30f,0.15f},{2.38f,0.25f,0.12f},
    {3.00f,0.10f,0.08f},NP}, 5,
   0.10f, 0.0015f, 0.00f, 0.0f, 0.0f, 0.80f, 150, 0},

  // 7 — European electronic bell (Benelux / Nordic style): quick, bright electronic ding.
  {"European electronic bell", 1600.0f,
   {{1.00f,1.00f,0.16f},{2.00f,0.35f,0.09f},{2.76f,0.20f,0.06f},{4.00f,0.10f,0.04f},NP,NP}, 4,
   0.06f, 0.001f, 0.00f, 0.0f, 0.0f, 1.05f, 300, 0},

  // 8 — Pulsed electronic alarm tone (Poland / Central & Eastern Europe style).
  {"Pulsed alarm tone (Poland / E. Europe)", 950.0f,
   {{1.00f,1.00f,1},{3.00f,0.33f,1},{5.00f,0.20f,1},{7.00f,0.10f,1},NP,NP}, 4,
   0.0f, 0.001f, 0.0f, 0.0f, 0.0f, 1.50f, 240, 2},

  // 9 — Siren wail (Indonesia style).
  {"Siren wail (Indonesia)", 650.0f,
   {{1.00f,1.00f,1},{2.00f,0.20f,1},{3.00f,0.12f,1},NP,NP,NP}, 3,
   0.0f, 0.001f, 0.0f, 0.0f, 0.0f, 1.40f, 30, 3},

  // 10 — Slow-striking warning bell (German "Wecker"): a mid-pitched bell, usually set to
  //      strike in step with the flashing light.
  {"Slow Wecker bell (Germany)", 1100.0f,
   {{1.00f,1.00f,0.70f},{2.10f,0.40f,0.40f},{3.30f,0.25f,0.25f},{4.80f,0.12f,0.15f},NP,NP}, 4,
   0.30f, 0.003f, 0.01f, 0.0f, 0.0f, 1.00f, 60, 0},
};
#undef NP
static const int NUM_BELL_VOICES = sizeof(BELL_VOICES) / sizeof(BELL_VOICES[0]);
