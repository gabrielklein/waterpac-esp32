#include <cassert>
#include "../src/firmware.h"

int main() {
  uint8_t image[128] = {0xe9};
  memcpy(image + 32, "\x32\x54\xcd\xab", 4);
  auto upload = [&](int size, int bytes) {
    FirmwareUpload f;
    f.begin(size);
    f.write(image, 64);
    f.write(image + 64, bytes - 64);
    assert(!f.install());
    f.finish();
    bool installed = f.install();
    f.cancel();
    return installed;
  };
  assert(!upload(1025, 128));
  image[12] = 9;
  assert(!upload(128, 128));
  image[12] = 0;
  assert(starts == 0);
  assert(!upload(128, 128)); // missing project identifier
  strcpy(reinterpret_cast<char *>(image + 60), "@WaterPAC-tenstar-v1");
  assert(!upload(128, 127));
  assert(!upload(127, 128));
  assert(aborts == 3);
  validation = -1;
  assert(!upload(128, 128));
  assert(installs == 0);
  validation = 0;
  assert(upload(128, 128));
  assert(installs == 1);
}
