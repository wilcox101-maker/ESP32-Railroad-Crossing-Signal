// Host-side renderer: compiles the firmware's own src/bells.h and src/train_fx.h on a PC and
// writes WAV previews, so what you hear is the same code the board runs.
// Build (any C++17 compiler, e.g. `python -m ziglang c++`):
//   c++ -O2 -std=c++17 -I../../src host_render.cpp -o host_render
// Run: host_render <outdir>   -> train_<n>.wav for every train type, plus all_aboard.wav
#include <cstdint>
#include <cstdio>
#include <cmath>
#include <string>
#include <vector>

#define AUDIO_SAMPLE_RATE 22050
#define SINE_BITS 11
#define SINE_SIZE (1 << SINE_BITS)
static float sineLut[SINE_SIZE];
static inline uint32_t lcg(uint32_t &s) { s = s * 1664525u + 1013904223u; return s; }
static inline float rand01(uint32_t &s) { return ((lcg(s) >> 8) & 0xFFFF) / 65535.0f; }

#include "bells.h"
#include "train_fx.h"
#include "extra_fx.h"

static void writeWav(const std::string &path, const std::vector<float> &x) {
  FILE *f = fopen(path.c_str(), "wb");
  if (!f) return;
  uint32_t n = (uint32_t)x.size(), bytes = n * 2, sr = AUDIO_SAMPLE_RATE, br = sr * 2, v32;
  uint16_t v16;
  fwrite("RIFF", 1, 4, f); v32 = 36 + bytes; fwrite(&v32, 4, 1, f); fwrite("WAVEfmt ", 1, 8, f);
  v32 = 16; fwrite(&v32, 4, 1, f); v16 = 1; fwrite(&v16, 2, 1, f); fwrite(&v16, 2, 1, f);
  fwrite(&sr, 4, 1, f); fwrite(&br, 4, 1, f); v16 = 2; fwrite(&v16, 2, 1, f); v16 = 16; fwrite(&v16, 2, 1, f);
  fwrite("data", 1, 4, f); fwrite(&bytes, 4, 1, f);
  float peak = 1e-6f; for (float s : x) peak = fmaxf(peak, fabsf(s));
  for (float s : x) { int16_t q = (int16_t)(s / peak * 0.85f * 32767.0f); fwrite(&q, 2, 1, f); }
  fclose(f);
}

// Same mix as main.cpp's audio task (crossing bell = US mechanical gong at 150/min, ducked
// under the passing train), followed by its peak limiter.
static std::vector<float> renderScene(int type) {
  static HornState horn; static LocoBell loco; static Scene scene;
  horn = HornState(); loco = LocoBell(); scene = Scene();
  uint32_t rng = 0x12345678;
  sceneReq = (int8_t)type;
  const BellVoice &V = BELL_VOICES[0];
  float env[6] = {}, mul[6]; uint32_t ph[6] = {};
  for (int p = 0; p < V.n; p++) mul[p] = expf(-1.0f / (V.p[p].decay * AUDIO_SAMPLE_RATE));
  const uint32_t strikeEvery = AUDIO_SAMPLE_RATE * 60 / 150;
  std::vector<float> out;
  float limGain = 1.0f; const float ceil = 0.89f, rel = 1.0f - expf(-1.0f / (0.15f * AUDIO_SAMPLE_RATE));
  for (uint32_t i = 0; i < 90u * AUDIO_SAMPLE_RATE; i++) {
    float s = 0.0f;
    if (i % strikeEvery == 0 && (i == 0 || scene.on)) for (int p = 0; p < V.n; p++) env[p] = V.p[p].amp;
    for (int p = 0; p < V.n; p++) {
      s += env[p] * sineLut[ph[p] >> (32 - SINE_BITS)]; env[p] *= mul[p];
      ph[p] += (uint32_t)(V.baseHz * V.p[p].ratio * (4294967296.0f / AUDIO_SAMPLE_RATE));
    }
    s *= V.level;
    const float sc = sceneSample(scene, horn, rng);
    if (!scene.on && i > AUDIO_SAMPLE_RATE) { if (i > out.size() + 0) {} break; }
    const float hp = scene.pitch, hg = scene.gain;
    const float h = hornSample(horn, rng, hp) * hg;
    const uint8_t bv = TRAINS[scene.type].bellVoice;
    const float lb = bv == 0xFF ? 0.0f : locoBellSample(loco, bv, rng, hp, scene.bellOn) * hg;
    s *= 1.0f - 0.5f * fminf(1.0f, scene.rumble);
    s += 8.0f * h + 3.0f * lb + 5.0f * sc;
    float a = fabsf(s) * limGain; if (a > ceil) limGain = ceil / fabsf(s);
    s *= limGain; limGain += (1.0f - limGain) * rel;
    out.push_back(s);
  }
  return out;
}

int main(int argc, char **argv) {
  std::string dir = argc > 1 ? argv[1] : ".";
  for (int i = 0; i < SINE_SIZE; i++) sineLut[i] = sinf(2.0f * 3.14159265f * i / SINE_SIZE);
  for (int t = 0; t < NUM_TRAINS; t++) {
    auto x = renderScene(t);
    char name[64]; snprintf(name, sizeof name, "/train_%d.wav", t);
    writeWav(dir + name, x);
    printf("%s: %s, %.1f s, train %.0f m, %d axles\n", name + 1, TRAINS[t].name,
           x.size() / (float)AUDIO_SAMPLE_RATE, sceneLengthM, sceneAxleCount);
  }
  // "All aboard!": the spoken phrase, then the conductor's whistle (as in main.cpp)
  HornState h; Voice v; uint32_t rng = 1; std::vector<float> x;
  voiceReq = true;
  for (int i = 0; i < 3 * AUDIO_SAMPLE_RATE; i++) {
    if (i == (int)(1.35f * AUDIO_SAMPLE_RATE)) hornStart(h, 5, ALL_ABOARD);
    x.push_back(VOICE_GAIN * voiceSample(v, rng) + 8.0f * hornSample(h, rng, 1.0f));
  }
  writeWav(dir + "/all_aboard.wav", x);
  printf("all_aboard.wav\n");
  for (int k = 0; k < NUM_FX; k++) {      // one-shot sounds; prints level so trims can be set
    Fx f; fxStart(f, (int8_t)k); uint32_t r = 7; std::vector<float> y;
    while (f.kind >= 0) y.push_back(FX_GAIN * fxSample(f, r));
    float pk = 0, best = 0, acc = 0; const size_t W = AUDIO_SAMPLE_RATE * 4 / 10;
    for (size_t i = 0; i < y.size(); i++) {   // loudest 0.4 s RMS
      pk = fmaxf(pk, fabsf(y[i])); acc += y[i] * y[i]; if (i >= W) acc -= y[i - W] * y[i - W];
      best = fmaxf(best, acc / W);
    }
    char name[64]; snprintf(name, sizeof name, "/fx_%d.wav", k); writeWav(dir + name, y);
    printf("fx_%d %-16s peak %.2f  loudest rms %.3f\n", k, FX_NAMES[k], pk, sqrtf(best));
  }
  return 0;
}
