#include <cstdio>
#include "AlertManager.h"
#define CHECK(x) if (!(x)) { puts("FAIL: " #x); return 1; }
int main()
{
  AlertManager a; CanFrame f;
  a.raise(AttackType::Spoofing, Severity::Low, f, "A: r: x");
  a.raise(AttackType::Flooding, Severity::Critical, f, "B: r: x");
  a.raise(AttackType::Flooding, Severity::Critical, f, "B: r: x");   // merged
  CHECK(a.totalCount() == 2);
  CHECK(a.getTopAlerts(1)[0].severity == Severity::Critical && a.getTopAlerts(1)[0].count == 2);
  puts("OK");
}
