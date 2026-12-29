#include <cassert>
#include <cstring>
#include "../firmware/include/logic.h"
#define B1 1  // same macro as Arduino: guards against the collision
#include "../firmware/include/model.h"
int main() {
  Chan a; step(a, 6, 4000); assert(a.on); step(a, 6, 5000); assert(!a.on && !strcmp(a.why, "over"));
  Chan b; step(b, 0.1f, 4000); step(b, 0.1f, 9000); assert(!b.on && !strcmp(b.why, "under"));
  assert(classify(12, .18f) == 0 && classify(12, .48f) == 1 && classify(12, .01f) == 2);
}
