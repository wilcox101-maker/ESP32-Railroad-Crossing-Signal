#pragma once
// The whole sound engine: crossing bell + horns + trains + voice + effects -> 16-bit samples.
// main.cpp runs it in the audio task; host_render.cpp runs the same code on a PC.
#include "audio_core.h"
#include "bells.h"
#include "train_fx.h"
#include "extra_fx.h"
#include "clip_player.h"
#include "night_fx.h"
#include "tune_fx.h"

// Controls, written by the control loop and web server, read by the audio task
static volatile bool     bellRinging = false;
static volatile uint32_t bellIntervalSamples = AUDIO_SAMPLE_RATE / 2;
static volatile float    masterVolume = 0.5f;    // 0..1, after the limiter
static volatile float    bellTune = 1.0f;
static volatile uint8_t  bellVoice = 0;
static volatile bool     strikeRequest = false;

// Level into the limiter: a typical bell strike just reaches the ceiling at full volume.
#define DRIVE 0.42f

// ---------------------------------------------------------------------------
// Crossing bell: struck voices (decaying partials + hammer click) and continuous alarms
// ---------------------------------------------------------------------------
namespace {   // internal linkage, see audio_core.h
struct CrossingBell {
  uint32_t phase[MAX_PARTIALS] = {}, inc[MAX_PARTIALS] = {};
  float    env[MAX_PARTIALS] = {}, mul[MAX_PARTIALS] = {}, amp[MAX_PARTIALS] = {};
  float    clickEnv = 0, clickMul = 0, bounceLevel = 0, contEnv = 0, base = 0;
  uint32_t toStrike = 0, bounceIn = 0, lfoPhase = 0, lfoInc = 0, interval = 1;
  uint8_t  voice = 0xFF;
  bool     ringing = false;

  void silence() {
    for (int p = 0; p < MAX_PARTIALS; p++) env[p] = 0.0f;
    clickEnv = contEnv = 0.0f; bounceIn = toStrike = 0;
  }
  void block() {   // pick up the controls once per block
    const uint8_t vi = bellVoice < NUM_BELL_VOICES ? bellVoice : 0;
    const BellVoice &V = BELL_VOICES[vi];
    if (vi != voice) {
      voice = vi;
      for (int p = 0; p < V.n; p++) mul[p] = expf(-1.0f / (V.p[p].decay * AUDIO_SAMPLE_RATE));
      for (int p = V.n; p < MAX_PARTIALS; p++) env[p] = 0.0f;
      clickMul = expf(-1.0f / (V.clickDecayS * AUDIO_SAMPLE_RATE));
    }
    base = V.baseHz * bellTune; ringing = bellRinging;
    interval = bellIntervalSamples ? bellIntervalSamples : 1;
    lfoInc = (uint32_t)(4294967295.0 / interval);
    for (int p = 0; p < V.n; p++) {   // mute partials near the top so high tunings cannot alias
      const float hz = base * V.p[p].ratio;
      inc[p] = (uint32_t)((double)hz * 4294967296.0 / AUDIO_SAMPLE_RATE);
      amp[p] = hz < 0.45f * AUDIO_SAMPLE_RATE ? V.p[p].amp : 0.0f;
    }
  }
  HOT float step(uint32_t &rng) {
    const BellVoice &V = BELL_VOICES[voice];
    float s = 0.0f;
    if (V.cmod) {
      if (strikeRequest) { strikeRequest = false; toStrike = 2 * AUDIO_SAMPLE_RATE; }  // "test bell"
      if (toStrike) toStrike--;
      contEnv += (((ringing || toStrike) ? 1.0f : 0.0f) - contEnv) * K_LP(0.002);
      lfoPhase += lfoInc;
      if (contEnv < 1e-5f) return 0.0f;
      const float lfo = lutSin(lfoPhase);
      float f = base, gate = 1.0f;
      if (V.cmod == 1) {         // yodel: soft-square switch between two pitches
        float sw = lfo * 6.0f; if (sw > 1) sw = 1; if (sw < -1) sw = -1;
        f = base * (1.2f + 0.2f * sw);
      } else if (V.cmod == 2) {  // pulsed beeps: on for half of each cycle, soft edges
        gate = lfo * 8.0f; if (gate > 1) gate = 1; if (gate < 0) gate = 0;
      } else {                   // wail: slow sine sweep
        f = base * (1.3f + 0.3f * lfo);
      }
      for (int p = 0; p < V.n; p++) {
        s += amp[p] * lutSin(phase[p]);
        phase[p] += (uint32_t)(f * V.p[p].ratio * (4294967296.0f / AUDIO_SAMPLE_RATE));
      }
      return s * contEnv * gate * V.level;
    }
    bool strike = false; float strikeLevel = 1.0f;
    if (strikeRequest) { strikeRequest = false; strike = true; }
    if (ringing) {
      if (toStrike == 0) {
        strike = true;
        toStrike = (uint32_t)(interval * (1.0f + V.jitter * (2.0f * rand01(rng) - 1.0f)));
      }
      toStrike--;
    } else {
      toStrike = 0;              // the first strike lands immediately on activation
    }
    if (bounceIn && --bounceIn == 0) { strike = true; strikeLevel = bounceLevel; }
    if (strike) {
      const float vary = strikeLevel * (0.9f + 0.2f * rand01(rng));
      for (int p = 0; p < V.n; p++) {
        // a real hammer never excites every overtone equally; an electronic bell always does
        const float a = amp[p] * vary * (V.jitter > 0 ? 0.88f + 0.24f * rand01(rng) : 1.0f);
        env[p] = strikeLevel < 1.0f ? env[p] + a : a;
      }
      clickEnv = V.clickAmp * vary;
      if (strikeLevel >= 1.0f && V.bounceDelayS > 0) {
        bounceIn = (uint32_t)(V.bounceDelayS * AUDIO_SAMPLE_RATE * (0.85f + 0.3f * rand01(rng)));
        bounceLevel = V.bounceAmp;
      }
    }
    for (int p = 0; p < V.n; p++) {
      if (env[p] > 1e-4f) { s += env[p] * lutSin(phase[p]); env[p] *= mul[p]; }
      phase[p] += inc[p];
    }
    if (clickEnv > 1e-4f) { s += clickEnv * noise1(rng); clickEnv *= clickMul; }
    return s * V.level;
  }
};

struct AudioEngine {
  CrossingBell bell;
  HornState    horn;
  LocoBell     loco;
  Scene        scene;
  Voice        voice;
  Fx           fx;
  ClipVoice    clip;
  Night        night;
  Tune         tune;
  float        nightGain = 0.0f;  // fades the soundscape in (3 s) and out (20 s)
  float        nightEnv = 0.0f;
  bool         farSolo = false;   // the sound playing is a far-away night train
  float        farLp = 0.0f;
  OutStage     outStage;
  uint32_t     locoLeft = 0;      // samples left of a manual engine-bell ring
  uint32_t     whistleIn = 0;     // samples until the "All aboard!" whistle follows the voice
  float        fade = 1.0f;       // OFF: fade out, then reset every source
  bool         fading = false;
  uint32_t     rng = 0x12345678;

  // One sound at a time. The crossing bell is the signal itself and keeps ringing; every other
  // sound (horn, whistle, engine bell, voice, effect) takes turns: a new one fades the one that
  // is playing out over SWAP_S, then starts. A passing train is one sound with its own horn and
  // bell, so sound buttons are ignored until it has gone; a new train cuts any sound short.
  struct Pending {
    uint8_t hornKind = 0, hornCall = 0; int8_t fx = -1, clip = -1; bool loco = false, aboard = false, reset = false, tune = false;
    bool far = false;             // asked for by the night soundscape: play it as if a mile off
    bool any() const { return hornKind || fx >= 0 || clip >= 0 || loco || aboard || reset || tune; }
  };
  Pending      pend;              // the newest request, waiting for its turn
  float        soloGain = 1.0f;   // fade of the sound being replaced
  bool         swapping = false;
  #define SWAP_S 0.04f

  bool hornIsSolo() const { return !(scene.on && scene.horned); }   // not the train's own horn
  bool soloBusy() const {
    return (horn.kind && hornIsSolo()) || locoLeft || voice.on || voiceReq || whistleIn || fx.kind >= 0 ||
           clipState != CLIP_IDLE || tune.on;
  }
  void soloClear() {
    if (hornIsSolo()) { horn = HornState(); hornEchoClear(); }
    if (!scene.on) loco = LocoBell();
    locoLeft = 0; voice = Voice(); voiceReq = false; whistleIn = 0; fx = Fx(); clipState = CLIP_IDLE; tune = Tune();
  }
  void soloStart(const Pending &p) {
    farSolo = p.far; farLp = 0.0f;
    if (p.hornKind) hornStart(horn, p.hornKind, HORN_CALLS[p.hornCall].ms, true);
    if (p.loco) locoLeft = 8 * AUDIO_SAMPLE_RATE;
    if (p.aboard) { voiceText = ALL_ABOARD_SPEECH; voiceReq = true; whistleIn = (uint32_t)(1.35f * AUDIO_SAMPLE_RATE); }
    if (p.reset) { voiceText = SIX_SEVEN_RESET_SPEECH; voiceReq = true; }
    if (p.fx >= 0) fxStart(fx, p.fx);
    if (p.tune) tuneStart(tune);
    if (p.clip >= 0) { clipSlot = p.clip; clipState = CLIP_WANTED; }   // loop() opens the file
  }

  void init() { audioCoreInit(); noiseInit(); hornAlloc(); outStage.init(); bell.block(); }

  void block() {                  // once per block: button and web requests
    bell.block();
    // Take the requests; when several arrive together, the last one below wins.
    if (hornKindReq) {
      pend = Pending(); pend.hornKind = hornKindReq <= sizeof(HORNS) / sizeof(HORNS[0]) ? hornKindReq : 1;
      pend.hornCall = hornCallReq < NUM_HORN_CALLS ? hornCallReq : 0;
      hornKindReq = 0;
    }
    if (locoBellReq) { locoBellReq = false; pend = Pending(); pend.loco = true; }
    if (allAboardReq) { allAboardReq = false; pend = Pending(); pend.aboard = true; }
    if (fxReq >= 0) { const int8_t k = fxReq; fxReq = -1; if (k < NUM_FX) { pend = Pending(); pend.fx = k; } }
    if (clipReq >= 0) { const int8_t k = clipReq; clipReq = -1; if (k < NUM_CLIPS) { pend = Pending(); pend.clip = k; } }
    if (tuneReq) { tuneReq = false; pend = Pending(); pend.tune = true; }
    if (silenceAll) { silenceAll = false; fading = true; pend = Pending(); }   // OFF drops what waits
    if (resetSayReq && !fading) { resetSayReq = false; pend = Pending(); pend.reset = true; }
    if (fading) return;                                  // the rest waits for OFF's fade-out
    if (scene.on || sceneReq >= 0) {                     // a train: it is the sound now
      pend = Pending();
      if (sceneReq >= 0 && soloBusy()) swapping = true;
      return;
    }
    // Night soundscape: now and then a far-away train, when nothing else is asking to play.
    if (night.trainEvent && !pend.any()) {
      const uint8_t ev = night.trainEvent; night.trainEvent = 0;
      if (nightOn && !soloBusy()) {
        pend.far = true;
        switch (ev) {
          case 1: pend.hornKind = 1; pend.hornCall = 0; break;    // diesel horn, crossing call
          case 2: pend.hornKind = 2; pend.hornCall = 0; break;    // steam whistle
          case 3: pend.hornKind = 4; pend.hornCall = 1; break;    // European two-tone, two longs
          case 4: pend.fx = FX_CLACK; break;
          default: pend.loco = true; break;                       // engine bell
        }
      }
    }
    if (!pend.any()) return;    if (soloBusy()) { swapping = true; return; }         // starts once the old sound has faded
    soloStart(pend); pend = Pending();
  }

  HOT float mix() {                   // one sample, before the output stage
    float s = bell.step(rng);
    if (whistleIn && --whistleIn == 0) hornStart(horn, 5, ALL_ABOARD);
    const float sc = sceneSample(scene, horn, rng);
    const float hp = scene.on ? scene.pitch : 1.0f, hg = scene.on ? scene.gain : 1.0f;
    const float h = hornSample(horn, rng, hp) * hg;
    if (locoLeft) locoLeft--;
    const uint8_t bv = scene.on ? TRAINS[scene.type].bellVoice : (uint8_t)LOCO_BELL;
    const float lb = bv == 0xFF ? 0.0f : locoBellSample(loco, bv, rng, hp, scene.bellOn || locoLeft) * hg;
    // While a train passes, the crossing bell is ducked up to ~6 dB under it.
    // Every scene source is scaled together, which keeps their balance and spares the limiter.
    if (scene.on) s *= 0.62f * (1.0f - 0.5f * fminf(1.0f, scene.rumble));
    float solo = VOICE_GAIN * voiceSample(voice, rng) + FX_GAIN * fxSample(fx, rng) + CLIP_GAIN * clipSample(clip) +
                 TUNE_GAIN * tuneSample(tune, rng),
          train = 3.1f * sc;
    (hornIsSolo() ? solo : train) += 5.0f * h;
    (scene.bellOn ? train : solo) += 1.9f * lb;
    if (swapping) {                                      // the old sound fades out, then goes
      solo *= soloGain; soloGain -= 1.0f / (SWAP_S * AUDIO_SAMPLE_RATE);
      if (soloGain <= 0.0f) { soloClear(); soloGain = 1.0f; swapping = false; }
    }
    if (farSolo) { farLp += (0.2f * solo - farLp) * K_LP(0.11); solo = farLp; }   // a mile off: soft and dull
    // Night soundscape, under everything else
    if (nightOn || nightGain > 0.0f) {
      if (nightOn) nightGain = fminf(1.0f, nightGain + 1.0f / (NIGHT_FADE_IN_S * AUDIO_SAMPLE_RATE));
      else if ((nightGain -= 1.0f / (NIGHT_FADE_OUT_S * AUDIO_SAMPLE_RATE)) <= 0.0f) { nightGain = 0.0f; night = Night(); }
      const float n = NIGHT_GAIN * nightGain * nightGain * nightSample(night, rng);     // squared: an even fade to the ear
      solo += n;
      // Loudness follower for the night-light: up within a few ms, down over about a quarter second
      const float a = fabsf(n);
      nightEnv += (a - nightEnv) * (a > nightEnv ? K_LP(0.012) : K_LP(0.00025));
      nightLevel = nightEnv;
    }
    s = DRIVE * (s + train + solo);
    if (fading) {
      s *= fade; fade -= 1.0f / (0.03f * AUDIO_SAMPLE_RATE);
      if (fade <= 0.0f) {
        fade = 1.0f; fading = false; swapping = false; soloGain = 1.0f;
        horn = HornState(); hornEchoClear(); loco = LocoBell(); voice = Voice(); fx = Fx(); tune = Tune();
        scene.on = false; locoLeft = 0; whistleIn = 0; bell.silence(); strikeRequest = false;
        clipState = CLIP_IDLE; farSolo = false; if (!nightOn) { nightGain = 0.0f; night = Night(); }
      }
    }
    return s;
  }
  HOT int16_t step() { return outStage.out(mix(), masterVolume); }
};
}  // namespace
