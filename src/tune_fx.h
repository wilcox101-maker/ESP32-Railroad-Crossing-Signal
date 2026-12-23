#pragma once
// "Signal box tune": a short original melody on a soft wooden bar instrument (marimba-like),
// in the manner of a phone ringtone. The melody was written for this project.
//
// Each note is a pair of decaying resonators: the bar's fundamental, and its first overtone,
// which marimba makers tune to the 4th harmonic (two octaves up) and which dies away much
// sooner (Rossing, "Science of Percussion Instruments", ch. 7; Fletcher & Rossing,
// "The Physics of Musical Instruments", 19.6). A resonator rings down on its own, so a note
// costs four multiplies a sample and no sine.
#include "audio_core.h"

static volatile bool tuneReq = false;

#define TUNE_GAIN   3.9f               // as loud as the other sound buttons (PC render: rms 0.29)
#define TUNE_VOICES 8
#define TUNE_STEP   (AUDIO_SAMPLE_RATE / 5)        // an eighth note: 200 ms (6/8 at 100 beats a minute)

struct TuneNote { uint8_t step, midi, vel; };       // vel 1..10
// A major pentatonic, 6/8, four bars. The bass moves A, F sharp, D, E under it.
static const TuneNote TUNE[] = {
  {0, 76, 9}, {0, 57, 6}, {2, 73, 7}, {3, 69, 8}, {3, 64, 4}, {5, 71, 6},
  {6, 73, 8}, {6, 54, 6}, {7, 76, 7}, {9, 78, 9}, {9, 61, 4}, {10, 76, 6},
  {12, 81, 10}, {12, 50, 6}, {14, 78, 7}, {15, 76, 8}, {15, 62, 4}, {17, 73, 6},
  {18, 71, 8}, {18, 52, 6}, {19, 73, 7}, {21, 69, 9}, {21, 64, 4},
};
#define TUNE_BAR_STEPS 24
#define TUNE_PASSES    2
// the last chord, rolled upward after the second pass
static const TuneNote TUNE_END[] = {{0, 45, 7}, {0, 57, 6}, {1, 64, 6}, {2, 69, 7}, {3, 73, 7}, {4, 81, 8}};

struct TuneVoice { float y1 = 0, y2 = 0, a1 = 0, a2 = 0, z1 = 0, z2 = 0, b1 = 0, b2 = 0; };
struct Tune {
  bool      on = false;
  uint32_t  t = 0, tail = 0;      // samples into the tune; samples left to ring after the last note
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
    const uint32_t step = T.t / TUNE_STEP, total = TUNE_BAR_STEPS * TUNE_PASSES;
    if (step < total) {
      const bool again = step >= TUNE_BAR_STEPS;
      for (const TuneNote &n : TUNE)
        if (n.step == step % TUNE_BAR_STEPS) {
          tuneStrike(T, n.midi, 0.1f * n.vel, rng);
          if (again && n.midi >= 69 && n.vel >= 8) tuneStrike(T, n.midi + 12, 0.035f * n.vel, rng);   // second time: a sparkle an octave up
        }
    } else {
      for (const TuneNote &n : TUNE_END) if (n.step == step - total) tuneStrike(T, n.midi, 0.1f * n.vel, rng);
      if (step - total == 5) T.tail = (uint32_t)(2.2f * AUDIO_SAMPLE_RATE);
    }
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
