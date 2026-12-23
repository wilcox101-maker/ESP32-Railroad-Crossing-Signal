#pragma once
// "My sounds": up to NUM_CLIPS short recordings the family adds from the web page.
// Format: mono, 16 kHz, 8-bit mu-law (ITU-T G.711), 16,000 bytes per second, 5 s at most. Mu-law
// keeps about 13 bits of dynamic range in 8, so a voice sounds clean at half the size of 16-bit
// audio: 80 KB a clip, 800 KB for all ten, in the 1.4 MB file partition.
//
// The audio task must never wait for flash, so the file is read in loop() into this ring
// buffer (half a second of sound) and the audio task only takes bytes out of it. One writer, one
// reader. The buffer comes from the heap at start-up: the chip's fixed-data area is full.
// This file has no file-system code, so the PC tests can use it; main.cpp does the reading.
#include <stdint.h>
#include <stdlib.h>

#define NUM_CLIPS      10
#define CLIP_RATE      16000
#define CLIP_MAX_BYTES (5 * CLIP_RATE)
#define CLIP_RING      8192             // power of two
#define CLIP_GAIN      2.0f             // a full-scale clip is about as loud as the voice

enum ClipState : uint8_t {
  CLIP_IDLE = 0,
  CLIP_WANTED,     // the audio task asked for clipSlot; loop() opens the file and fills the ring
  CLIP_PLAYING,    // loop() keeps the ring topped up
  CLIP_DRAINING    // whole file is in the ring; the audio task plays what is left
};
static volatile uint8_t  clipState = CLIP_IDLE;
static volatile int8_t   clipSlot = -1;
static volatile int8_t   clipReq = -1;          // a button asked for this slot
static uint8_t          *clipRing = nullptr;    // CLIP_RING bytes, see clipInit()
static volatile uint16_t clipHead = 0, clipTail = 0;   // write / read positions

static inline bool clipInit() { if (!clipRing) clipRing = (uint8_t *)malloc(CLIP_RING); return clipRing != nullptr; }
static inline uint16_t clipQueued() { return (uint16_t)(clipHead - clipTail) & (CLIP_RING - 1); }
static inline uint16_t clipRoom() { return CLIP_RING - 1 - clipQueued(); }

// loop() side: add bytes (never more than clipRoom()).
static inline void clipFeed(const uint8_t *p, uint16_t n) {
  uint16_t h = clipHead;
  for (uint16_t i = 0; i < n; i++) { clipRing[h] = p[i]; h = (h + 1) & (CLIP_RING - 1); }
  clipHead = h;
}

// G.711 mu-law byte -> 16-bit sample
static inline int16_t ulawDecode(uint8_t u) {
  u = ~u;
  int t = (((u & 0x0F) << 3) + 0x84) << ((u & 0x70) >> 4);
  return (int16_t)((u & 0x80) ? (0x84 - t) : (t - 0x84));
}

// Audio task side: one output sample at AUDIO_SAMPLE_RATE (twice CLIP_RATE: each clip sample
// is used twice, with the in-between one interpolated). Silence if the ring runs dry.
struct ClipVoice { float prev = 0, cur = 0; bool half = false; };
static inline float clipSample(ClipVoice &V) {
  const uint8_t st = clipState;
  if (st < CLIP_PLAYING) { V = ClipVoice(); return 0.0f; }
  if (V.half) { V.half = false; V.prev = V.cur; return V.cur; }
  V.half = true;
  if (clipHead != clipTail) {
    const uint16_t t = clipTail;
    V.cur = ulawDecode(clipRing[t]) * (1.0f / 32768.0f);
    clipTail = (t + 1) & (CLIP_RING - 1);
  } else {
    V.cur = 0.0f;
    if (st == CLIP_DRAINING) { clipState = CLIP_IDLE; return 0.0f; }   // played to the end
  }
  return 0.5f * (V.prev + V.cur);
}
