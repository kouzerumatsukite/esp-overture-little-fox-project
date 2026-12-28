#include <assert.h>
#include <stdio.h>
#include "acting.h"
int main(void) {
  unsigned count[2][8] = {{0}}; unsigned different = 0;
  for (unsigned ms = 0; ms < 180000; ++ms) {
    for (unsigned who = 0; who < 2; ++who) {
      const unsigned f = acting_idle_frame(ms, who);
      assert(f < 8); ++count[who][f];
      const int scale = acting_sleep_scale(ms, who);
      assert(scale == 250 || scale == 256);
      assert(acting_idle_frame(ms, who) == f);
    }
    different += acting_idle_frame(ms, 0) != acting_idle_frame(ms, 1);
  }
  for (unsigned who = 0; who < 2; ++who) {
    assert(count[who][5] && count[who][6]);
    assert(count[who][5] + count[who][6] < 180000 / 10);
    printf("fox %u: %.2f%% closed-eye time\n", who, (count[who][5] + count[who][6]) / 1800.0);
  }
  assert(different > 90000);
  assert(acting_sleep_scale(0, 0) != acting_sleep_scale(0, 1));
  assert(acting_sleep_scale(3200, 0) == acting_sleep_scale(0, 0));
  puts("acting clock checks passed");
}
