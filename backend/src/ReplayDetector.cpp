#include "ReplayDetector.h"

uint64_t ReplayDetector::hashPayload(const CanFrame& f)
{
  uint64_t h = 1469598103934665603ULL;   // FNV-1a
  for (int i = 0; i < f.dlc && i < 8; ++i) h = (h ^ f.data[i]) * 1099511628211ULL;
  return h;
}

DetectionResult ReplayDetector::inspect(const CanFrame& f)
{
  // Counter byte for each message in vehicle.dbc (DoorStatus has none)
  int byte = f.id == 0x100 ? 4 : (f.id == 0x200 || f.id == 0x300) ? 2 : -1;
  if (byte < 0 || byte >= f.dlc) return {};

  LinkedQueue<Entry>& q = recent[f.id];
  Counter& c = lastCounter[f.id];
  if (!q.empty() && f.timestampUs < q.back().ts) { q.clear(); c = {}; }
  while (!q.empty() && q.front().ts + windowUS < f.timestampUs) q.dequeue();

  uint64_t h = hashPayload(f);
  int counter = f.data[byte] & 0x0F;
  bool outOfOrder = c.last >= 0 && counter != ((c.last + 1) & 0x0F);
  bool seen = q.any([h](const Entry& e) { return e.hash == h; });

  if (outOfOrder && seen && ++c.misses <= 3)   // after 3 misses, resynchronise
    return {true, AttackType::Replay, 0.8, "counter_regression: old payload sent again"};

  c = {counter, 0};
  q.enqueue({h, f.timestampUs});
  return {};
}
