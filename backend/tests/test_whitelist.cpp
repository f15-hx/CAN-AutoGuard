// Owner: M3
#include <cstdio>
#include "Whitelist.h"
#define CHECK(x) if (!(x)) { puts("FAIL: " #x); return 1; }
int main()
{
  Whitelist w;
  for (uint32_t id = 1; id <= 100; ++id) w.addRule(id, {8, 0});   // sorted input
  CHECK(w.treeHeight() <= 8);                                     // stays balanced
  CHECK(w.isKnownId(57) && !w.isKnownId(101) && w.validateDlc(57, 8));
  CHECK(w.sortedIds().size() == 100 && w.sortedIds().front() == 1);
  puts("OK");
}