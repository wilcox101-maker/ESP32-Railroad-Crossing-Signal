// PC test: sounds take turns (src/audio_engine.h). Build from the project folder:
//   c++ -O2 -std=c++17 -Isrc tools/tests/turns_test.cpp -o turns_test
#include <cstdio>
#include "config.h"
#include "audio_engine.h"

static int fails = 0;
static AudioEngine e;
static void run(float s) { for (int i = 0; i < (int)(s * AUDIO_SAMPLE_RATE); i++) { if (i % 256 == 0) e.block(); e.mix(); } }
static void check(const char *name, bool ok) { if (!ok) fails++; printf("%s  %s\n", ok ? "ok  " : "FAIL", name); }
static void fresh() { e = AudioEngine(); hornEchoClear(); sceneActive = false; bellRinging = false; e.init(); }

int main() {
  fresh(); hornKindReq = 1; run(0.3f);
  check("horn starts", e.horn.kind == 1);
  fxReq = FX_CHOO; run(0.02f);
  check("a new sound waits while the horn fades", e.fx.kind < 0 && e.swapping);
  run(0.1f);
  check("then the horn has stopped", e.horn.kind == 0);
  check("and the new sound plays", e.fx.kind == FX_CHOO);

  fresh(); tuneReq = true; run(0.5f);
  check("the tune plays", e.tune.on);
  hornKindReq = 1; run(0.3f);
  check("a horn takes over from the tune", !e.tune.on && e.horn.kind == 1);
  fresh(); allAboardReq = true; run(0.5f);
  check("All aboard! speaks", e.voice.on && e.whistleIn > 0);
  locoBellReq = true; run(0.2f);
  check("engine bell replaces it, whistle cancelled", !e.voice.on && e.whistleIn == 0 && e.locoLeft > 0);

  fresh(); sceneReq = 0; run(0.2f);
  check("a train plays", e.scene.on);
  fxReq = FX_AIR; hornKindReq = 2; allAboardReq = true; run(0.3f);
  check("sound buttons wait out the train (ignored)", e.fx.kind < 0 && !e.voice.on && e.horn.kind == 0);

  fresh(); fxReq = FX_DIESEL; run(0.3f); sceneReq = 1; run(0.2f);
  check("a new train cuts the effect short", e.scene.on && e.fx.kind < 0);

  fresh(); hornKindReq = 1; run(0.3f); silenceAll = true; resetSayReq = true; run(0.2f);
  check("Reset! plays after OFF's fade", e.voice.on && e.horn.kind == 0);

  fresh(); hornKindReq = 1; run(0.05f); hornKindReq = 1; run(0.1f);
  check("pressing the horn again restarts it", e.horn.kind == 1 && !e.swapping);

  fresh(); fxReq = 99; hornKindReq = 200; run(0.1f);
  check("bad requests are made safe", e.fx.kind < 0 && e.horn.kind == 1);

  // My sounds: the test plays the part of loop(), which feeds the ring from the file.
  clipInit();
  auto serve = [](int bytes) { if (clipState == CLIP_WANTED) { clipHead = clipTail = 0; static uint8_t z[4096]; for (auto &b : z) b = 0x55; clipFeed(z, (uint16_t)bytes); clipState = CLIP_DRAINING; } };
  fresh(); clipState = CLIP_IDLE; clipReq = 3; run(0.02f);
  check("a clip is asked for", clipState == CLIP_WANTED && clipSlot == 3);
  serve(4000); run(0.1f);
  check("it plays from the ring", clipState == CLIP_DRAINING && clipQueued() < 4000);
  run(0.3f);
  check("and stops at the end (4000 bytes = 0.25 s)", clipState == CLIP_IDLE);
  fresh(); clipReq = 1; run(0.02f); serve(4000); run(0.05f); hornKindReq = 1; run(0.2f);
  check("a horn replaces a clip", clipState == CLIP_IDLE && e.horn.kind == 1);
  fresh(); hornKindReq = 1; run(0.2f); clipReq = 0; run(0.2f);
  check("a clip replaces a horn", e.horn.kind == 0 && clipState == CLIP_WANTED);
  fresh(); clipState = CLIP_IDLE; sceneReq = 0; run(0.2f); clipReq = 2; run(0.1f);
  check("clips wait out a train (ignored)", clipState == CLIP_IDLE);
  fresh(); clipReq = 99; run(0.05f);
  check("a bad clip number is ignored", clipState == CLIP_IDLE);
  check("mu-law decodes silence and full scale", ulawDecode(0xFF) == 0 && ulawDecode(0x00) == -32124 && ulawDecode(0x80) == 32124);
  // Night soundscape
  fresh(); nightLayers = NL_ALL; nightOn = true; run(4.0f);
  check("night sounds fade in", e.nightGain > 0.99f);
  e.night.trainEvent = 1; run(0.3f);
  check("a far-away train horn plays, dulled", e.horn.kind == 1 && e.farSolo);
  hornKindReq = 2; run(0.3f);
  check("a pressed horn replaces it at full strength", e.horn.kind == 2 && !e.farSolo);
  fresh(); nightOn = true; run(4.0f); hornKindReq = 1; run(0.2f); e.night.trainEvent = 2; run(0.3f);
  check("a far train never interrupts a sound", e.horn.kind == 1 && !e.farSolo);
  nightOn = false; run(10.0f);
  check("the sleep timer fades out slowly", e.nightGain > 0.3f && e.nightGain < 0.7f);
  run(11.0f);
  check("and then it is silent", e.nightGain == 0.0f);
  fresh(); nightOn = true; run(4.0f); nightOn = false; silenceAll = true; run(0.2f);
  check("OFF stops night sounds at once", e.nightGain == 0.0f);
  { float pk = 0; fresh(); nightLayers = NL_ALL; nightOn = true; for (int i = 0; i < 90 * AUDIO_SAMPLE_RATE; i++) { if (i % 256 == 0) e.block(); const float m = fabsf(e.mix()); if (m > pk) pk = m; }
    nightOn = false; check("90 s of every layer stays under the limiter (peak < 1.0)", pk > 0.1f && pk < 1.0f); }
  if (fails) printf("%d FAILED\n", fails); else printf("all passed\n");
  return fails != 0;
}