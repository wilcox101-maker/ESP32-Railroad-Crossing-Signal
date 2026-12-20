#pragma once
// Bell voice definitions. Every sound is synthesised in real time (no samples).
//   cmod == 0 : struck voice — sum of exponentially decaying partials + hammer click
//   cmod == 1 : continuous two-tone warble (yodel)
//   cmod == 2 : continuous pulsed electronic tone (on/off beeps)
//   cmod == 3 : continuous siren wail (slow sine sweep)
// For continuous voices "rate" is modulation cycles per minute.
//
// Voices marked MEASURED were fitted to free-licensed field recordings: partial frequencies
// and levels from the averaged spectrum of the first 250 ms after each strike, decay time
// constants from each partial's band envelope, and rate from the median strike interval
// (analysis notes and sources: docs/bell-measurements.md). Others are stylised: no clean
// recording of that device type was found yet.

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
  //     MEASURED: Freesound 263395 (US crossing, CC0). 151 strikes/min; strongest partial
  //     2435 Hz, long-ringing 1906 Hz; 2.1 kHz hammer transient modelled by the click.
  {"Mechanical gong (US classic)", 953.0f,
   {{1.000f,0.42f,0.85f},{1.484f,0.21f,1.75f},{2.000f,0.69f,2.00f},
    {2.555f,1.00f,1.70f},{3.146f,0.17f,1.06f},{0.910f,0.09f,0.75f}}, 6,
   0.30f, 0.004f, 0.02f, 0.0f, 0.0f, 0.95f, 150, 0},

  // 1 — Electronic bell (e-bell): speaker "ding", clean and short.
  //     MEASURED: Freesound 737301 (Safetran/Siemens e-bell, CC BY 4.0, WeenyBeany).
  //     160 strikes/min, exactly regular; partials 600/1069/1587/2145/2743 Hz.
  {"Electronic bell (US e-bell)", 600.0f,
   {{1.000f,0.43f,0.43f},{1.781f,0.30f,0.48f},{2.645f,1.00f,0.22f},
    {3.575f,0.76f,0.22f},{4.571f,0.39f,0.16f},NP}, 5,
   0.06f, 0.0015f, 0.00f, 0.0f, 0.0f, 0.75f, 160, 0},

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

  // 6 — Japanese electronic crossing alarm ("kan-kan"): two tones struck together.
  //     MEASURED: Commons "Level crossing in Japan - Tokyo - near Ebaramachi Station"
  //     (CC BY 4.0). 125 strikes/min; tones 553 + 654 Hz, each with its 2nd and 3rd harmonics.
  {"Japanese electronic (kan-kan)", 553.0f,
   {{1.000f,0.60f,0.39f},{1.183f,0.43f,0.39f},{2.000f,0.73f,0.20f},{2.367f,1.00f,0.22f},
    {3.000f,0.38f,0.22f},{3.548f,0.12f,0.23f}}, 6,
   0.05f, 0.0015f, 0.00f, 0.0f, 0.0f, 0.60f, 125, 0},

  // 7 — European electronic bell (France style): bright, inharmonic ring.
  //     MEASURED: Freesound 753073 (Albi, France, CC0). 168 strikes/min; partials
  //     1135/1946/2925/4165/5504/6926 Hz.
  {"European electronic bell", 1134.5f,
   {{1.000f,0.84f,0.94f},{1.715f,1.00f,0.63f},{2.578f,1.16f,0.49f},{3.672f,0.71f,0.90f},
    {4.852f,0.42f,0.90f},{6.105f,1.00f,0.90f}}, 6,
   0.08f, 0.0015f, 0.02f, 0.0f, 0.0f, 0.50f, 168, 0},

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
  //      MEASURED: Commons "BÜ TSB Waldkrankenhaus.ogg" (Taunusbahn crossing bell,
  //      CC BY-SA 3.0). 131 strikes/min there; partials 878/1502/2246/3108/4068 Hz.
  {"Slow Wecker bell (Germany)", 877.5f,
   {{1.000f,0.12f,1.07f},{1.712f,0.33f,0.43f},{2.560f,0.31f,0.26f},{3.541f,1.00f,0.08f},
    {4.636f,0.43f,0.09f},NP}, 5,
   0.25f, 0.003f, 0.01f, 0.0f, 0.0f, 0.60f, 131, 0},

  // 11 — Locomotive bell (cast brass, swinging): the engine's own bell, not a crossing bell.
  //      MEASURED partials: Freesound 591938 (train passing with bell, CC0, FunWithSound):
  //      650/1234/1541/2655/4086 Hz. That recording's strike timing is masked by the train,
  //      so the rate (60/min, about one swing a second) is a choice, not a measurement.
  {"Locomotive bell (brass)", 650.0f,
   {{1.000f,0.43f,0.82f},{1.899f,0.88f,0.72f},{2.371f,0.79f,0.42f},{4.085f,1.00f,0.42f},
    {6.286f,0.93f,0.26f},NP}, 5,
   0.12f, 0.003f, 0.05f, 0.0f, 0.0f, 0.55f, 60, 0},

  // 12 — Trolley gong: the streetcar's foot-pedal gong, "clang-clang" (two strikes, then a
  //      pause). Stylised: no recording measured. Partials reuse the mechanical-gong ratios,
  //      pitched up for a smaller brass dome.
  {"Trolley gong (clang-clang)", 1250.0f,
   {{1.000f,0.42f,0.70f},{1.484f,0.21f,1.00f},{2.000f,0.69f,1.00f},{2.555f,1.00f,0.90f},
    {3.146f,0.17f,0.60f},NP}, 5,
   0.35f, 0.004f, 0.03f, 0.18f, 0.95f, 0.85f, 40, 0},
};
#undef NP
static const int NUM_BELL_VOICES = sizeof(BELL_VOICES) / sizeof(BELL_VOICES[0]);
