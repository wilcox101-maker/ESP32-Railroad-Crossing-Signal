#pragma once
// Original SNES or NES controller. Both are CD4021 shift registers: a latch pulse stores the
// buttons, then each clock pulse brings out the next one, low = pressed.
//   SNES: B Y Select Start Up Down Left Right A X L R, then four bits that are never pressed
//   NES:  A B Select Start Up Down Left Right, then an original pad reads "pressed" for ever
// (nesdev.org, "SNES controller" and "Standard controller".) Those last four bits tell the two
// apart, so either can be wired up.
// This file is only the button logic, so it can be tested on a PC (tools/tests/game_pad_test.cpp);
// main.cpp reads the pins and acts on the events.
#include <stdint.h>

enum PadButton : uint16_t {   // bit = position in the SNES report
  PAD_B = 1, PAD_Y = 2, PAD_SELECT = 4, PAD_START = 8, PAD_UP = 16, PAD_DOWN = 32, PAD_LEFT = 64, PAD_RIGHT = 128,
  PAD_A = 256, PAD_X = 512, PAD_L = 1024, PAD_R = 2048
};

enum PadAction : uint8_t {
  PADA_NONE = 0,
  PADA_HORN,          // A
  PADA_WHISTLE,       // B
  PADA_ALL_ABOARD,    // X          (NES: Select + A)
  PADA_ENGINE_BELL,   // Y          (NES: Select + B)
  PADA_LOOK_OUT,      // L: many short blasts, the warning signal (starts 0.15 s after the press,
  PADA_CHOO,          // R: choo-choo                              in case the other shoulder follows)
  PADA_ON_OFF,        // Start (off also stops every sound)
  PADA_CROSSING,      // Select, tapped on its own: next crossing style
  PADA_TRAIN_NEXT,    // Right
  PADA_TRAIN_PREV,    // Left
  PADA_VOL_UP,        // Up, repeats while held
  PADA_VOL_DOWN,      // Down, repeats while held
  PADA_DIESEL,        // Select + A (SNES)
  PADA_BRAKES,        // Select + B (SNES)
  PADA_COUPLE,        // Select + X
  PADA_CLACK,         // Select + Y
  PADA_CHIME,         // Select + L
  PADA_AIR,           // Select + R
  PADA_RESET,         // hold Select + Start for 5 s: everything back to the defaults
  PADA_NIGHT,         // Select + Down: night sounds on, with no time limit; again to stop
  // Hold L + R together ("My sounds"), then: A B X Y = sounds 1-4, Up Right Down Left = 5-8,
  // Select = 9, Start = 10.
  PADA_CLIP_1, PADA_CLIP_10 = PADA_CLIP_1 + 9
};

// 16 raw bits, first bit read = bit 0, set = pressed -> the buttons above. isNes reports the type.
static inline uint16_t padDecode(uint16_t raw, bool &isNes) {
  isNes = (raw & 0xF000) == 0xF000;
  if (!isNes) return (raw & 0xF000) ? 0 : (raw & 0x0FFF);   // anything else is not one of these pads
  uint16_t b = raw & 0x00FC;                                // Select ... Right sit in the same places
  if (raw & 1) b |= PAD_A;
  if (raw & 2) b |= PAD_B;
  return b;
}

struct GamePad {
  uint16_t last = 0, stable = 0;
  uint32_t changeMs = 0, repeatMs = 0;
  bool     combo = false;                 // Select was used with another button
  uint32_t resetMs = 0;                   // when Select + Start were first held together (0 = not)
  uint16_t shoulder = 0;                  // L or R pressed alone, waiting SHOULDER_MS to act
  uint32_t shoulderMs = 0;
  static const uint32_t SHOULDER_MS = 150;

  // Call every few ms; returns at most one action per call.
  PadAction update(uint16_t raw, uint32_t now) {
    bool nes;
    uint16_t b = padDecode(raw, nes);
    // Left+Right or Up+Down cannot be pressed together on a real pad: that is a loose wire.
    if ((b & (PAD_LEFT | PAD_RIGHT)) == (PAD_LEFT | PAD_RIGHT) || (b & (PAD_UP | PAD_DOWN)) == (PAD_UP | PAD_DOWN)) b = 0;
    if (b != last) { last = b; changeMs = now; }
    if (b == stable || now - changeMs < 12) return repeat(now);       // 12 ms debounce
    const uint16_t down = b & ~stable, up = stable & ~b;
    stable = b;
    if (down & PAD_SELECT) combo = false;
    if ((b & PAD_L) && (b & PAD_R)) {     // "My sounds" shift: L + R held
      shoulder = 0; resetMs = 0;
      if (b & PAD_SELECT) combo = true;   // so letting Select go does not change the crossing
      static const uint16_t ORDER[10] = {PAD_A, PAD_B, PAD_X, PAD_Y, PAD_UP, PAD_RIGHT, PAD_DOWN, PAD_LEFT, PAD_SELECT, PAD_START};
      for (int i = 0; i < 10; i++) if (down & ORDER[i]) return (PadAction)(PADA_CLIP_1 + i);
      return PADA_NONE;
    }    const uint16_t both = PAD_SELECT | PAD_START;
    if ((b & both) == both && (down & both)) { combo = true; resetMs = now | 1; return PADA_NONE; }   // the reset hold
    if ((b & PAD_SELECT) && (down & PAD_DOWN)) { combo = true; return PADA_NIGHT; }      // not volume down
    const uint16_t extra = PAD_A | PAD_B | PAD_X | PAD_Y | PAD_L | PAD_R;
    if ((b & PAD_SELECT) && (down & extra)) {
      combo = true;
      if (down & PAD_A) return nes ? PADA_ALL_ABOARD : PADA_DIESEL;
      if (down & PAD_B) return nes ? PADA_ENGINE_BELL : PADA_BRAKES;
      if (down & PAD_X) return PADA_COUPLE;
      if (down & PAD_Y) return PADA_CLACK;
      return (down & PAD_L) ? PADA_CHIME : PADA_AIR;
    }
    if (down & PAD_START) return PADA_ON_OFF;
    if (down & PAD_A)     return PADA_HORN;
    if (down & PAD_B)     return PADA_WHISTLE;
    if (down & PAD_X)     return PADA_ALL_ABOARD;
    if (down & PAD_Y)     return PADA_ENGINE_BELL;
    if (down & (PAD_L | PAD_R)) { shoulder = (down & PAD_L) ? PAD_L : PAD_R; shoulderMs = now; return PADA_NONE; }
    if (down & PAD_RIGHT) return PADA_TRAIN_NEXT;
    if (down & PAD_LEFT)  return PADA_TRAIN_PREV;
    if (down & (PAD_UP | PAD_DOWN)) { repeatMs = now + 450; return (down & PAD_UP) ? PADA_VOL_UP : PADA_VOL_DOWN; }
    if ((up & PAD_SELECT) && !combo) return PADA_CROSSING;            // on release, so combos work
    return PADA_NONE;
  }

 private:
  PadAction repeat(uint32_t now) {
    if (shoulder && now - shoulderMs >= SHOULDER_MS) {     // the other shoulder did not follow
      const uint16_t s = shoulder; shoulder = 0;
      return s == PAD_L ? PADA_LOOK_OUT : PADA_CHOO;
    }
    if ((stable & PAD_L) && (stable & PAD_R)) return PADA_NONE;   // no volume repeat in the shift
    if (resetMs && (stable & (PAD_SELECT | PAD_START)) == (PAD_SELECT | PAD_START) && last == stable) {
      if (now - resetMs >= 5000) { resetMs = 0; return PADA_RESET; }
      return PADA_NONE;
    }
    resetMs = 0;
    if (stable & PAD_SELECT) return PADA_NONE;                      // Select + Down is night sounds: no volume repeat
    if (!(stable & (PAD_UP | PAD_DOWN)) || last != stable || (int32_t)(now - repeatMs) < 0) return PADA_NONE;
    repeatMs = now + 180;
    return (stable & PAD_UP) ? PADA_VOL_UP : PADA_VOL_DOWN;
  }
};