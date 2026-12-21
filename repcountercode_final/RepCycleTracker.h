#pragma once
#include <math.h>

// A rep must leave the start, reverse, and return before it can be counted.
class RepCycleTracker {
 public:
  void reset() {
    initialized = false;
    active = false;
  }

  bool update(float angle, unsigned long now, float& amplitude) {
    if (!initialized) {
      initialized = true;
      startAngle = low = high = angle;
      startedAt = now;
      return false;
    }

    if (angle < low) low = angle;
    if (angle > high) high = angle;
    float distance = fabsf(angle - startAngle);
    if (!active && distance >= 15.0f) active = true;

    float range = high - low;
    // Allow a slightly short return while staying below the 15-degree departure gate.
    float returnBand = range * 0.20f;
    if (returnBand < 4.0f) returnBand = 4.0f;
    if (returnBand > 12.0f) returnBand = 12.0f;
    if (active && distance <= returnBand) {
      // Reject quick bumps; keep the start fixed to prevent rep-to-rep drift.
      bool valid = range >= 20.0f && now - startedAt >= 450;
      amplitude = range;
      low = high = startAngle;
      startedAt = now;
      active = false;
      return valid;
    }
    // Do not combine unrelated movements into one rep indefinitely.
    if (now - startedAt > 12000) {
      startAngle = low = high = angle;
      startedAt = now;
      active = false;
    }
    // Measure duration from actual departure, not time spent waiting at rest.
    if (!active && distance < 4.0f) startedAt = now;
    return false;
  }

 private:
  bool initialized = false;
  bool active = false;
  float startAngle = 0, low = 0, high = 0;
  unsigned long startedAt = 0;
};
