#pragma once
// Original NES controller: a CD4021 shift register with eight buttons. A latch pulse stores the
// buttons, then each clock pulse brings out the next one, low = pressed, in the order
// A, B, Select, Start, Up, Down, Left, Right (Digi-Key "Make an NES Controller Interface"; order as in github gist Fortyseven/b74b618955400950a692).
// This file is only the button logic, so it can be tested on a PC (tools/tests/nes_pad_test.cpp);
// main.cpp reads the pins and acts on the events.
#include <stdint.h>

enum NesButton : uint8_t {
  NES_A = 1, NES_B = 2, NES_SELECT = 4, NES_START = 8, NES_UP = 16, NES_DOWN = 32, NES_LEFT = 64, NES_RIGHT = 128
};

enum NesAction : uint8_t {
  NES_NONE = 0,
  NES_HORN,          // A
  NES_WHISTLE,       // B
  NES_ON_OFF,        // Start (off also stops every sound)
  NES_CROSSING,      // Select, tapped on its own: next crossing style
  NES_TRAIN_NEXT,    // Right: the next train comes by
  NES_TRAIN_PREV,    // Left: the previous train comes by
  NES_VOL_UP,        // Up, repeats while held
  NES_VOL_DOWN,      // Down, repeats while held
  NES_ALL_ABOARD,    // Select + A
  NES_ENGINE_BELL    // Select + B
};

struct NesPad {
  uint8_t  last = 0, stable = 0;
  uint32_t changeMs = 0, repeatMs = 0;
  bool     combo = false;                 // Select was used with another button

  // raw: bit set = pressed. Call every few ms; returns at most one action per call.
  NesAction update(uint8_t raw, uint32_t now) {
    // Left+Right or Up+Down cannot be pressed together on a real pad: that is a loose wire.
    if ((raw & (NES_LEFT | NES_RIGHT)) == (NES_LEFT | NES_RIGHT) || (raw & (NES_UP | NES_DOWN)) == (NES_UP | NES_DOWN)) raw = 0;
    if (raw != last) { last = raw; changeMs = now; }
    if (raw == stable || now - changeMs < 12) return repeat(now);     // 12 ms debounce
    const uint8_t down = raw & ~stable, up = stable & ~raw;
    stable = raw;
    if (down & NES_SELECT) combo = false;
    if ((raw & NES_SELECT) && (down & NES_A)) { combo = true; return NES_ALL_ABOARD; }
    if ((raw & NES_SELECT) && (down & NES_B)) { combo = true; return NES_ENGINE_BELL; }
    if (down & NES_START)  return NES_ON_OFF;
    if (down & NES_A)      return NES_HORN;
    if (down & NES_B)      return NES_WHISTLE;
    if (down & NES_RIGHT)  return NES_TRAIN_NEXT;
    if (down & NES_LEFT)   return NES_TRAIN_PREV;
    if (down & (NES_UP | NES_DOWN)) { repeatMs = now + 450; return (down & NES_UP) ? NES_VOL_UP : NES_VOL_DOWN; }
    if ((up & NES_SELECT) && !combo) return NES_CROSSING;             // on release, so combos work
    return NES_NONE;
  }

 private:
  NesAction repeat(uint32_t now) {
    if (!(stable & (NES_UP | NES_DOWN)) || last != stable || (int32_t)(now - repeatMs) < 0) return NES_NONE;
    repeatMs = now + 180;
    return (stable & NES_UP) ? NES_VOL_UP : NES_VOL_DOWN;
  }
};
