#include <cstdio>
#include "ReplayDetector.h"
#define CHECK(x) if (!(x)) { puts("FAIL: " #x); return 1; }
int main()
{
  ReplayDetector d; CanFrame f; f.id = 0x200; f.dlc = 4;
  for (int i = 0; i < 20; ++i)
  {
    f.timestampUs = i * 20000; f.data[2] = i & 15;
    CHECK(!d.inspect(f).suspicious);        // normal traffic, counter wraps
  }
  f.timestampUs = 400000; f.data[2] = 10;
  CHECK(d.inspect(f).suspicious);           // old frame replayed
  f.timestampUs = 400100; f.data[2] = 4;
  CHECK(!d.inspect(f).suspicious);          // real sender continues
  puts("OK");
}
