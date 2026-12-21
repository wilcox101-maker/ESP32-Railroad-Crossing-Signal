// PC test for src/nes_pad.h. Build: c++ -std=c++17 -I../../src nes_pad_test.cpp -o nes_pad_test
#include <cstdio>
#include <vector>
#include "nes_pad.h"

static int fails = 0;
struct Step { uint8_t raw; int ms; };

static void check(const char *name, std::vector<Step> steps, std::vector<NesAction> want) {
  NesPad pad; std::vector<NesAction> got; uint32_t now = 0xFFFFFF00u;   // also crosses the clock wrap
  for (const Step &s : steps)
    for (int t = 0; t < s.ms; t += 2, now += 2) { NesAction a = pad.update(s.raw, now); if (a) got.push_back(a); }
  const bool ok = got == want; if (!ok) fails++;
  printf("%s  %s", ok ? "ok  " : "FAIL", name);
  if (!ok) { printf("  got:"); for (auto a : got) printf(" %d", a); }
  printf("\n");
}

int main() {
  check("nothing plugged in", {{0, 500}}, {});
  check("A plays the horn once", {{0, 50}, {NES_A, 300}, {0, 50}}, {NES_HORN});
  check("B plays the whistle", {{NES_B, 60}, {0, 50}}, {NES_WHISTLE});
  check("Start is on/off", {{NES_START, 60}, {0, 60}, {NES_START, 60}, {0, 60}}, {NES_ON_OFF, NES_ON_OFF});
  check("Select alone acts on release", {{NES_SELECT, 200}}, {});
  check("Select tap changes the crossing", {{NES_SELECT, 200}, {0, 50}}, {NES_CROSSING});
  check("Select + A is All aboard only", {{NES_SELECT, 80}, {NES_SELECT | NES_A, 80}, {NES_SELECT, 40}, {0, 50}}, {NES_ALL_ABOARD});
  check("Select + B is the engine bell only", {{NES_SELECT, 80}, {NES_SELECT | NES_B, 80}, {0, 50}}, {NES_ENGINE_BELL});
  check("Select works again after a combo", {{NES_SELECT, 80}, {NES_SELECT | NES_A, 80}, {0, 50}, {NES_SELECT, 80}, {0, 50}}, {NES_ALL_ABOARD, NES_CROSSING});
  check("Right and Left pick trains", {{NES_RIGHT, 60}, {0, 50}, {NES_LEFT, 60}, {0, 50}}, {NES_TRAIN_NEXT, NES_TRAIN_PREV});
  check("Up repeats while held", {{NES_UP, 850}, {0, 50}}, {NES_VOL_UP, NES_VOL_UP, NES_VOL_UP, NES_VOL_UP});
  check("Down tap is one step", {{NES_DOWN, 100}, {0, 600}}, {NES_VOL_DOWN});
  check("contact bounce is ignored", {{NES_A, 4}, {0, 4}, {NES_A, 4}, {0, 4}, {NES_A, 100}, {0, 50}}, {NES_HORN});
  check("short glitch is ignored", {{0, 50}, {NES_START, 6}, {0, 50}}, {});
  check("data wire shorted low", {{0xFF, 500}}, {});
  check("horn while volume is held", {{NES_UP, 60}, {NES_UP | NES_A, 60}, {0, 50}}, {NES_VOL_UP, NES_HORN});
  printf(fails ? "%d FAILED\n" : "all passed\n", fails);
  return fails != 0;
}
