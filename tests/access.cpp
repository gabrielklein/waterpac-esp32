#include "../src/access/control.hpp"
#include <cassert>

int main() {
  using namespace accessPolicy;
  Grant g;
  assert(!g.permits(0, false, 1, 0));
  assert(g.permits(1, false, 1, 0));
  assert(!g.permits(1, false, 2, 0));
  assert(g.permits(2, false, 2, 0));
  g.activate(100);
  assert(!g.permits(2, true, 1, 200));
  assert(!g.permits(3, false, 1, 200));
  assert(g.permits(0, false, 2, 300099));
  assert(!g.permits(0, false, 1, 300100));
  assert(!g.permits(1, false, 2, 300100));
  Button b;
  b.update(false, 0);
  b.update(true, 10);
  b.update(true, 65);
  b.update(false, 120);
  assert(b.update(false, 175) == Action::Grant);
  b.update(true, 210);
  b.update(true, 265);
  assert(b.update(true, 8264) == Action::None);
  assert(b.update(true, 8265) == Action::ResetWifi);
  b.update(false, 8300);
  assert(b.update(false, 8360) == Action::None);
}
