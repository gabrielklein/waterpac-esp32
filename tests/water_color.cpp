#include "../src/water_color.h"
#include <cassert>
#include <cstdlib>
int main() {
  assert(waterColor(-32768) == waterColor(300));
  assert(waterColor(32767) == waterColor(600));
  assert(waterColor(300) == 0x3c1f);
  assert(waterColor(400) == 0x1f3f);
  assert(waterColor(500) == 0xff46);
  assert(waterColor(550) == 0xfc43);
  assert(waterColor(600) == 0xf947);
  for (int t = 300; t < 600; ++t) {
    int a = waterColor(t), b = waterColor(t + 1);
    assert(abs((a >> 11) - (b >> 11)) <= 1);
    assert(abs(((a >> 5) & 63) - ((b >> 5) & 63)) <= 1);
    assert(abs((a & 31) - (b & 31)) <= 1);
  }
}
