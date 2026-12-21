#include "../repcountercode_final/RepCycleTracker.h"
#include <assert.h>
#include <stdio.h>

int main() {
  RepCycleTracker tracker;
  unsigned long now = 0;
  float amplitude = 0;
  auto sample = [&](float angle, unsigned long step = 100) {
    now += step;
    return tracker.update(angle, now, amplitude);
  };
  assert(!sample(0));
  for (int i = 0; i < 100; ++i) assert(!sample(i % 3 - 1));
  // Repeated full cycles count once each, without moving the starting point.
  for (int rep = 0; rep < 10; ++rep) {
    int count = 0;
    for (int a = 0; a <= 90; a += 5) count += sample(a);
    for (int a = 85; a >= 0; a -= 5) count += sample(a);
    assert(count == 1);
    assert(amplitude >= 90 && amplitude <= 91);
  }
  // Partial excursion produces its true amplitude for classification.
  for (int a = 0; a <= 45; a += 5) assert(!sample(a));
  int partial = 0;
  for (int a = 40; a >= 0; a -= 5) partial += sample(a);
  assert(partial == 1 && amplitude == 45);
  // Holding at the top or stopping halfway back never completes a rep.
  tracker.reset();
  assert(!sample(0));
  for (int a = 5; a <= 90; a += 5) assert(!sample(a));
  for (int i = 0; i < 40; ++i) assert(!sample(90));
  for (int a = 85; a >= 45; a -= 5) assert(!sample(a));
  tracker.reset();
  // Fast bumps are ignored even after a long idle period.
  assert(!sample(0));
  assert(!sample(0, 5000));
  assert(!sample(30, 20));
  assert(!sample(0, 20));
  // Negative direction and slow returns use the same completion rules.
  tracker.reset();
  assert(!sample(0));
  for (int a = -5; a >= -90; a -= 5) assert(!sample(a));
  int negative = 0;
  for (int a = -85; a <= 0; a += 5) negative += sample(a, 200);
  assert(negative == 1 && amplitude == 90);
  // A full excursion returning within 12 degrees counts once; settling does not.
  tracker.reset();
  assert(!sample(0));
  for (int a = 5; a <= 90; a += 5) assert(!sample(a));
  for (int a = 85; a >= 15; a -= 5) assert(!sample(a));
  assert(sample(12));
  assert(amplitude == 90);
  for (int i = 0; i < 100; ++i) assert(!sample(8 + i % 5));
  // A small wrist excursion still cannot produce a rep.
  tracker.reset();
  assert(!sample(0));
  for (int a = 1; a <= 14; ++a) assert(!sample(a));
  for (int a = 13; a >= 0; --a) assert(!sample(a));
  puts("Rep cycle tests passed");
}
