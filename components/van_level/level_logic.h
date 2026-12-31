#pragma once

#include <cmath>
#include <cstdint>
#include <cstring>
#include <strings.h>

namespace esphome::van_level {

inline bool fresh(uint32_t now, double sample) {
  return now >= 1577836800U && std::isfinite(sample) && sample >= 1577836800.0 &&
         sample <= now && now - sample < 5.0;
}

inline bool angle_valid(double value) { return std::isfinite(value) && std::abs(value) < 45.0; }

inline bool ready(const char *state, const char *level, const char *calibration, const char *van,
                  const char *parked) {
  return state && level && std::strcmp(state, level) == 0 &&
         (std::strcmp(level, "Level") == 0 || std::strcmp(level, "Not level") == 0) && calibration &&
         (std::strcmp(calibration, "Calibration loaded") == 0 || std::strcmp(calibration, "Level reference saved") == 0) &&
         van && parked && *parked && strcasecmp(van, parked) == 0;
}

inline bool lifts(double pitch, double roll, double wheelbase, double front, double rear, double (&out)[4]) {
  if (!angle_valid(pitch) || !angle_valid(roll) || !std::isfinite(wheelbase) || !std::isfinite(front) ||
      !std::isfinite(rear) || wheelbase <= 0 || wheelbase >= 10 || front <= 0 || front >= 5 || rear <= 0 || rear >= 5)
    return false;
  const double p = wheelbase * std::tan(pitch * 0.017453292519943295) / 2;
  const double f = front * std::tan(roll * 0.017453292519943295) / 2;
  const double r = rear * std::tan(roll * 0.017453292519943295) / 2;
  const double heights[] = {p + f, p - f, -p + r, -p - r};
  double highest = heights[0];
  for (double h : heights) if (h > highest) highest = h;
  for (int i = 0; i < 4; ++i) out[i] = (highest - heights[i]) * 1000;
  return true;
}

}  // namespace esphome::van_level
