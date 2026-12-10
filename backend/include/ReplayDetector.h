#pragma once

#include "IDetector.h"
#include "RingBuffer.h"
using namespace std;

struct Entry
{
  uint64_t hash; uint64_t ts;
};

class ReplayDetector : public IDetector
{
  struct Counter { int last = -1; int misses = 0; };
  uint64_t windowUS;
  HashTable<uint32_t, LinkedQueue<Entry>> recent;
  HashTable<uint32_t, Counter> lastCounter;
public:
  explicit ReplayDetector(uint64_t windowUs = 10'000'000) : windowUS(windowUs) {}
  void setWindow(uint64_t us) { windowUS = us; }
  static uint64_t hashPayload(const CanFrame& f);
  string name() const override { return "ReplayDetector"; }
  DetectionResult inspect(const CanFrame& f) override;
  void reset() override { recent.clear(); lastCounter.clear(); }
};
