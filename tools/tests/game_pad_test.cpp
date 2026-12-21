// PC test for src/game_pad.h. Build: c++ -std=c++17 -I../../src game_pad_test.cpp -o game_pad_test
#include <cstdio>
#include <vector>
#include "game_pad.h"

static int fails = 0;
struct Step { uint16_t raw; int ms; };
static const uint16_t NES = 0xFF00;   // an original NES pad: bits 9-16 read as pressed

static void check(const char *name, std::vector<Step> steps, std::vector<PadAction> want) {
  GamePad pad; std::vector<PadAction> got; uint32_t now = 0xFFFFFF00u;   // also crosses the clock wrap
  for (const Step &s : steps)
    for (int t = 0; t < s.ms; t += 2, now += 2) { PadAction a = pad.update(s.raw, now); if (a) got.push_back(a); }
  const bool ok = got == want; if (!ok) fails++;
  printf("%s  %s", ok ? "ok  " : "FAIL", name);
  if (!ok) { printf("  got:"); for (auto a : got) printf(" %d", a); }
  printf("\n");
}

int main() {
  check("nothing plugged in", {{0, 500}}, {});
  struct { const char *n; uint16_t b; PadAction a; } one[] = {
    {"A", PAD_A, PADA_HORN}, {"B", PAD_B, PADA_WHISTLE}, {"X", PAD_X, PADA_ALL_ABOARD}, {"Y", PAD_Y, PADA_ENGINE_BELL},
    {"L", PAD_L, PADA_LOOK_OUT}, {"R", PAD_R, PADA_CHOO}, {"Start", PAD_START, PADA_ON_OFF},
    {"Right", PAD_RIGHT, PADA_TRAIN_NEXT}, {"Left", PAD_LEFT, PADA_TRAIN_PREV}, {"Up", PAD_UP, PADA_VOL_UP}, {"Down", PAD_DOWN, PADA_VOL_DOWN}};
  for (auto &o : one) check(o.n, {{0, 50}, {o.b, 200}, {0, 50}}, {o.a});
  struct { const char *n; uint16_t b; PadAction a; } two[] = {
    {"Select + A", PAD_A, PADA_DIESEL}, {"Select + B", PAD_B, PADA_BRAKES}, {"Select + X", PAD_X, PADA_COUPLE},
    {"Select + Y", PAD_Y, PADA_CLACK}, {"Select + L", PAD_L, PADA_CHIME}, {"Select + R", PAD_R, PADA_AIR}};
  for (auto &o : two) check(o.n, {{PAD_SELECT, 80}, {(uint16_t)(PAD_SELECT | o.b), 80}, {PAD_SELECT, 40}, {0, 50}}, {o.a});
  check("Select alone acts on release", {{PAD_SELECT, 200}}, {});
  check("Select tap changes the crossing", {{PAD_SELECT, 200}, {0, 50}}, {PADA_CROSSING});
  check("Select works again after a combo", {{PAD_SELECT, 80}, {PAD_SELECT | PAD_A, 80}, {0, 50}, {PAD_SELECT, 80}, {0, 50}}, {PADA_DIESEL, PADA_CROSSING});
  check("Up repeats while held", {{PAD_UP, 850}, {0, 50}}, {PADA_VOL_UP, PADA_VOL_UP, PADA_VOL_UP, PADA_VOL_UP});
  check("contact bounce is ignored", {{PAD_A, 4}, {0, 4}, {PAD_A, 4}, {0, 4}, {PAD_A, 100}, {0, 50}}, {PADA_HORN});
  check("short glitch is ignored", {{0, 50}, {PAD_START, 6}, {0, 50}}, {});
  check("data wire shorted low", {{0xFFFF, 500}}, {});
  check("unknown device is ignored", {{0x8001, 200}}, {});
  check("horn while volume is held", {{PAD_UP, 60}, {PAD_UP | PAD_A, 60}, {0, 50}}, {PADA_VOL_UP, PADA_HORN});
  check("NES pad, nothing pressed", {{NES, 500}}, {});
  check("NES A is the horn", {{NES, 50}, {NES | 1, 100}, {NES, 50}}, {PADA_HORN});
  check("NES B is the whistle", {{NES, 50}, {NES | 2, 100}, {NES, 50}}, {PADA_WHISTLE});
  check("NES Start and Right", {{NES | 8, 60}, {NES, 60}, {NES | 128, 60}, {NES, 60}}, {PADA_ON_OFF, PADA_TRAIN_NEXT});
  check("NES Select + A is All aboard", {{NES | 4, 80}, {NES | 5, 80}, {NES, 50}}, {PADA_ALL_ABOARD});
  check("NES Select + B is the engine bell", {{NES | 4, 80}, {NES | 6, 80}, {NES, 50}}, {PADA_ENGINE_BELL});
  check("Select + Start held 5 s resets", {{PAD_SELECT, 60}, {PAD_SELECT | PAD_START, 5200}, {0, 50}}, {PADA_RESET});
  check("Start first, then Select, also resets", {{PAD_START, 60}, {PAD_SELECT | PAD_START, 5200}, {0, 50}}, {PADA_ON_OFF, PADA_RESET});
  check("Select + Start let go early does nothing", {{PAD_SELECT, 60}, {PAD_SELECT | PAD_START, 3000}, {0, 50}}, {});
  check("reset happens once per hold", {{PAD_SELECT | PAD_START, 12000}, {0, 50}}, {PADA_RESET});
  check("Select works again after a reset", {{PAD_SELECT | PAD_START, 5200}, {0, 50}, {PAD_SELECT, 60}, {0, 50}}, {PADA_RESET, PADA_CROSSING});
  if (fails) printf("%d FAILED\n", fails); else printf("all passed\n");
  return fails != 0;
}