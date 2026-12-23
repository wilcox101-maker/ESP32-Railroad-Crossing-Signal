// Host-side renderer: compiles the firmware's own sound engine (src/audio_engine.h) on a PC and
// writes WAV files. The samples are exactly what the board sends to its amplifier.
// Build (any C++17 compiler, e.g. `python -m ziglang c++`):
//   c++ -O2 -std=c++17 -I../../src host_render.cpp -o host_render
// Run: host_render <outdir> [volume 0-1] [group: train call fx bell voice]
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <cmath>
#include <string>
#include <vector>
#include "config.h"
#include "audio_engine.h"

static std::string dir = ".";
static float volume_ = 1.0f;

static void writeWav(const std::string &name, const std::vector<int16_t> &x) {
  FILE *f = fopen((dir + "/" + name).c_str(), "wb");
  if (!f) return;
  const uint32_t bytes = (uint32_t)x.size() * 2, sr = AUDIO_SAMPLE_RATE;
  uint32_t h[11] = {0x46464952, 36 + bytes, 0x45564157, 0x20746d66, 16, 0x00010001, sr, sr * 2, 0x00100002, 0x61746164, bytes};
  fwrite(h, 4, 11, f); fwrite(x.data(), 2, x.size(), f); fclose(f);
}

// Runs a fresh engine until `seconds` pass and everything has gone quiet. start() presses the
// buttons. Prints the level before the limiter, and how hard the limiter works.
template <class F> static void render(const std::string &name, float seconds, F start) {
  static AudioEngine e; e = AudioEngine();
  static OutStage a, b; a = OutStage(); b = OutStage(); a.init(); b.init(); std::vector<float> ya, yb; std::vector<float> gg;
  hornEchoClear(); bellRinging = false;
  sceneActive = false; e.init(); masterVolume = volume_; e.outStage.vol = volume_;
  start(); std::vector<int16_t> out; float pk = 0, best = 0, acc = 0, gr = 1; int quiet = 0;
  const size_t W = AUDIO_SAMPLE_RATE * 4 / 10; std::vector<float> raw;
  for (size_t i = 0; i < (size_t)((seconds > 30 ? seconds + 30 : 60) * AUDIO_SAMPLE_RATE); i++) {
    if (i % 256 == 0) e.block();
    if (i == (size_t)(seconds * AUDIO_SAMPLE_RATE)) { bellRinging = false; nightOn = false; }
    const float m = e.mix(); raw.push_back(m);
    const int16_t v = e.outStage.out(m, masterVolume); out.push_back(v);
    ya.push_back(a.limit(m)); gg.push_back(a.gain); yb.push_back(100.0f * b.limit(0.01f * m));
    pk = fmaxf(pk, fabsf(m)); gr = fminf(gr, e.outStage.env);
    acc += m * m; if (i >= W) acc -= raw[i - W] * raw[i - W];
    best = fmaxf(best, acc / W);
    quiet = v == 0 ? quiet + 1 : 0;
    if (i > seconds * AUDIO_SAMPLE_RATE && !e.scene.on && quiet > AUDIO_SAMPLE_RATE / 5) break;
  }
  // distortion added by the limiter: what is left after matching levels, in the loudest 0.5 s
  size_t L = AUDIO_SAMPLE_RATE / 2, at = 0; double acc2 = 0, bst = 0;
  for (size_t i = 0; i < yb.size(); i++) { acc2 += yb[i] * yb[i]; if (i >= L) acc2 -= yb[i - L] * yb[i - L]; if (i >= L && acc2 > bst) { bst = acc2; at = i - L; } }
  // A slow gain change only alters loudness, so compare with the input times the smoothed gain.
  double rr = 0, ss = 1e-12, r2 = 0; const float k = 1.0f / (0.04f * AUDIO_SAMPLE_RATE); std::vector<float> sm(gg);
  for (size_t i = 1; i < sm.size(); i++) sm[i] = sm[i - 1] + (sm[i] - sm[i - 1]) * k;
  for (size_t i = sm.size() - 1; i-- > 0;) sm[i] = sm[i + 1] + (sm[i] - sm[i + 1]) * k;
  for (size_t i = at; i < at + L && i < ya.size(); i++) { double c = sm[i] * yb[i], d = ya[i] - c; rr += d * d; ss += c * c; r2 += ya[i] * ya[i]; }
  const double dist = 10 * log10(rr / ss + 1e-12);  int top = 0; for (int16_t v : out) top = abs(v) > top ? abs(v) : top;
  writeWav(name + ".wav", out);
  printf("%-10s %5.1f s  mix peak %5.2f  loudest rms %.3f  limiter max %4.1f dB  output peak %.3f  rms %.3f  distortion %.0f dB\n", name.c_str(),
         out.size() / (float)AUDIO_SAMPLE_RATE, pk, sqrtf(best), -20 * log10f(gr), top / 32767.0f, sqrt(r2 / L), dist);
}

int main(int argc, char **argv) {
  if (argc > 1) dir = argv[1];
  if (argc > 2) volume_ = (float)atof(argv[2]);
  auto want = [&](const char *g) { if (argc < 4) return true; for (int i = 3; i < argc; i++) if (!strcmp(argv[i], g)) return true; return false; };
  char n[32];
  auto ring = [](int v) { bellVoice = (uint8_t)v; bellIntervalSamples = AUDIO_SAMPLE_RATE * 60 / BELL_VOICES[v].defaultRate; bellRinging = true; };
  if (want("train")) for (int t = 0; t < NUM_TRAINS; t++) {
    snprintf(n, sizeof n, "train_%d", t); render(n, 1, [&] { ring(0); sceneReq = (int8_t)t; });
  }
  bellRinging = false;
  if (want("call")) for (int c = 0; c < NUM_HORN_CALLS; c++) {
    snprintf(n, sizeof n, "call_%02d", c); render(n, 1, [&] { hornCallReq = (uint8_t)c; hornKindReq = 1; });
  }
  if (want("call")) for (int k = 2; k <= 4; k++) {
    snprintf(n, sizeof n, "horn_%d", k); render(n, 1, [&] { hornCallReq = 0; hornKindReq = (uint8_t)k; });
  }
  if (want("fx")) for (int k = 0; k < NUM_FX; k++) {
    snprintf(n, sizeof n, "fx_%d", k); render(n, 1, [&] { fxReq = (int8_t)k; });
  }
  if (want("bell")) for (int v = 0; v < NUM_BELL_VOICES; v++) {
    snprintf(n, sizeof n, "bell_%02d", v); render(n, 5, [&] { ring(v); });
  }
  if (want("night")) {       // one file per layer, then everything for two minutes
    const char *names[] = {"insects", "frogs", "wind", "rain", "thunder", "animals"};
    for (int i = 0; i < 6; i++) {
      char n[40]; snprintf(n, sizeof n, "night_%s", names[i]);
      render(n, i >= 4 ? 75 : 20, [&] { nightLayers = (uint8_t)(1 << i); nightOn = true; });
    }
    render("night_all", 120, [&] { nightLayers = NL_ALL; nightOn = true; });
    nightOn = false;
  }
  if (want("tune")) render("tune", 1, [&] { tuneReq = true; });
  if (want("voice")) render("all_aboard", 1, [&] { allAboardReq = true; });
  if (want("voice")) render("six_seven_reset", 1, [&] { resetSayReq = true; });
  if (want("voice")) render("reset_after_stop", 1, [&] { silenceAll = true; resetSayReq = true; });   // as on the board
  return 0;
}
