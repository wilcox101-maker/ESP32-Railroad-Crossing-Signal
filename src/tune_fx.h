#pragma once
// "Signal box tune": an original melody on a soft wooden bar instrument (marimba-like),
// in the manner of a phone ringtone. The melody was written for this project.
//
// Each note is a pair of decaying resonators: the bar's fundamental, and its first overtone,
// which marimba makers tune to the 4th harmonic (two octaves up) and which dies away much
// sooner (Rossing, "Science of Percussion Instruments", ch. 7; Fletcher & Rossing,
// "The Physics of Musical Instruments", 19.6). A resonator rings down on its own, so a note
// costs four multiplies a sample and no sine.
#include "audio_core.h"

static volatile bool tuneReq = false;

#define TUNE_GAIN   2.9f               // PC render: the loud middle peaks at 1.45, the limiter trims about 3 dB
#define TUNE_VOICES 12
#define TUNE_STEP   (AUDIO_SAMPLE_RATE / 5)        // an eighth note: 200 ms (6/8 at 100 beats a minute)

struct TuneNote { uint8_t step, midi, vel; };       // vel 1..10
// Sixteen bars of 6/8 with no repeat, then a rolled chord: a gentle opening in A major, a darker
// turn to F sharp minor that climbs, a loud high point in octaves over a low rolling E, and a
// quiet walk home. Sorted by step. (Written out by tools/tune/make_tune.py.)
static const TuneNote TUNE[] = {
  {0, 57, 4}, {0, 76, 6}, {2, 73, 5}, {3, 64, 2}, {3, 69, 6}, {5, 71, 5}, {6, 54, 4}, {6, 73, 6}, {7, 76, 5},
  {9, 61, 2}, {9, 78, 6}, {10, 76, 5}, {12, 50, 5}, {12, 81, 7}, {14, 78, 6}, {15, 57, 3}, {15, 76, 7},
  {17, 73, 6}, {18, 52, 4}, {18, 71, 6}, {21, 59, 2}, {21, 76, 6}, {24, 54, 5}, {24, 78, 7}, {26, 81, 6},
  {27, 61, 3}, {27, 80, 7}, {29, 78, 6}, {30, 50, 5}, {30, 76, 7}, {32, 73, 6}, {33, 57, 3}, {33, 74, 7},
  {35, 76, 6}, {36, 47, 6}, {36, 78, 8}, {37, 80, 7}, {38, 81, 7}, {39, 54, 4}, {39, 83, 8}, {41, 81, 7},
  {42, 52, 7}, {42, 80, 9}, {45, 59, 5}, {45, 76, 9}, {46, 78, 8}, {47, 80, 8}, {48, 45, 8}, {48, 57, 8},
  {48, 81, 10}, {48, 85, 9}, {50, 88, 9}, {51, 64, 6}, {51, 85, 10}, {53, 81, 9}, {54, 50, 8}, {54, 62, 8},
  {54, 83, 10}, {54, 86, 9}, {56, 90, 9}, {57, 57, 6}, {57, 86, 10}, {59, 83, 9}, {60, 54, 7}, {60, 85, 9},
  {62, 83, 8}, {63, 61, 5}, {63, 81, 9}, {65, 78, 8}, {66, 40, 4}, {66, 40, 7}, {66, 52, 7}, {66, 80, 9},
  {67, 52, 5}, {68, 40, 6}, {69, 52, 5}, {69, 52, 7}, {69, 83, 9}, {70, 40, 8}, {71, 52, 9}, {71, 76, 8},
  {72, 45, 5}, {72, 57, 5}, {72, 81, 7}, {74, 76, 6}, {75, 64, 3}, {75, 73, 7}, {77, 76, 6}, {78, 50, 4},
  {78, 78, 6}, {80, 74, 5}, {81, 57, 2}, {81, 69, 6}, {83, 74, 5}, {84, 52, 3}, {84, 76, 5}, {86, 73, 4},
  {87, 57, 1}, {87, 71, 5}, {89, 69, 4}, {90, 52, 2}, {90, 71, 4}, {92, 68, 3}, {93, 59, 1}, {93, 64, 4},
  {96, 45, 5}, {97, 52, 5}, {98, 57, 5}, {99, 61, 6}, {100, 64, 6}, {101, 69, 6}, {102, 73, 7}, {103, 76, 7},
  {104, 81, 7}, {108, 81, 4}, {108, 88, 4},
};
#define TUNE_NOTES   (sizeof(TUNE) / sizeof(TUNE[0]))
#define TUNE_RING_S  2.6f                           // how long the last chord rings

struct TuneVoice { float y1 = 0, y2 = 0, a1 = 0, a2 = 0, z1 = 0, z2 = 0, b1 = 0, b2 = 0; };
struct Tune {
  bool      on = false;
  uint32_t  t = 0, tail = 0;      // samples into the tune; samples left to ring after the last note
  uint16_t  at = 0;               // the next note in TUNE
  uint8_t   next = 0;
  TuneVoice v[TUNE_VOICES];
};

static void tuneStrike(Tune &T, uint8_t midi, float amp, uint32_t &rng) {
  TuneVoice &V = T.v[T.next]; T.next = (T.next + 1) % TUNE_VOICES;
  const float hz = 440.0f * powf(2.0f, (midi - 69) / 12.0f) * (1.0f + 0.0015f * (rand01(rng) - 0.5f));
  // low bars ring longer: about 0.55 s at A2 down to 0.22 s at A5 (time to fall to 37 %)
  const float tau = 0.55f * powf(0.5f, (midi - 45) / 27.0f);
  const float w = 6.2831853f * hz / AUDIO_SAMPLE_RATE;
  float r = expf(-1.0f / (tau * AUDIO_SAMPLE_RATE));
  V.a1 = 2.0f * r * cosf(w); V.a2 = r * r; V.y1 = amp * sinf(w); V.y2 = 0.0f;
  const float w4 = 4.0f * w;
  r = expf(-1.0f / (0.045f * AUDIO_SAMPLE_RATE));                 // the overtone: a quick woody "tock"
  if (w4 < 2.6f) { V.b1 = 2.0f * r * cosf(w4); V.b2 = r * r; V.z1 = 0.30f * amp * sinf(w4); V.z2 = 0.0f; }
  else { V.z1 = V.z2 = 0.0f; }
}

static void tuneStart(Tune &T) { T = Tune(); T.on = true; }

static HOT float tuneSample(Tune &T, uint32_t &rng) {
  if (!T.on) return 0.0f;
  if (T.t % TUNE_STEP == 0) {                                     // on each eighth: strike its notes
    const uint32_t step = T.t / TUNE_STEP;
    while (T.at < TUNE_NOTES && TUNE[T.at].step <= step) { tuneStrike(T, TUNE[T.at].midi, 0.1f * TUNE[T.at].vel, rng); T.at++; }
    if (T.at >= TUNE_NOTES && !T.tail) T.tail = (uint32_t)(TUNE_RING_S * AUDIO_SAMPLE_RATE);
  }
  T.t++;
  if (T.tail && --T.tail == 0) { T.on = false; return 0.0f; }
  float s = 0.0f;
  for (TuneVoice &V : T.v) {
    const float y = V.a1 * V.y1 - V.a2 * V.y2; V.y2 = V.y1; V.y1 = y;
    const float z = V.b1 * V.z1 - V.b2 * V.z2; V.z2 = V.z1; V.z1 = z;
    s += y + z;
  }
  return 0.33f * s;
}
