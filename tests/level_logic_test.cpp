#include "level_logic.h"
#include <cassert>
#include <cmath>

int main() {
  using namespace esphome::van_level;
  const uint32_t now = 1700000000;
  assert(fresh(now, now));
  assert(fresh(now, now - 4.9));
  assert(!fresh(now, now - 5.0));
  assert(!fresh(now, now + 0.1));
  assert(!fresh(0, 0));
  assert(!fresh(now, NAN));
  assert(ready("Level", "Level", "Calibration loaded", "PARKED", "parked"));
  assert(!ready("Level", "Not level", "Calibration loaded", "parked", "parked"));
  assert(!ready("Unstable", "Unstable", "Calibration loaded", "parked", "parked"));
  assert(!ready("Level", "Level", "Not calibrated", "parked", "parked"));
  assert(!ready("Level", "Level", "Calibration loaded", "moving", "parked"));
  double result[4];
  assert(lifts(0, 0, 4, 2, 2, result));
  for (double value : result) assert(value == 0);
  assert(lifts(1, 0, 4, 2, 2, result));
  assert(result[0] == 0 && result[1] == 0 && result[2] > 69 && result[3] == result[2]);
  assert(lifts(0, 1, 4, 2, 2, result));
  assert(result[0] == 0 && result[2] == 0 && result[1] > 34 && result[3] == result[1]);
  assert(!lifts(NAN, 0, 4, 2, 2, result));
  assert(!lifts(45, 0, 4, 2, 2, result));
  assert(!lifts(0, 0, 0, 2, 2, result));
}
