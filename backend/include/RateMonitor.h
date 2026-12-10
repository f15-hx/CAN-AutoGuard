RateMonitor
 · H
#pragma once
 
#include "IDetector.h"
#include "RingBuffer.h"
using namespace std;
 
struct RateConfig
{
  uint64_t windowUs = 1'000'000;
  double   maxFpsPerId = 300.0;
  double   periodTolerance = 0.5;
};
 
class RateMonitor : public IDetector
{
  struct Sample { uint64_t ts; int bits; };
  RateConfig CFG;
  HashTable<uint32_t, LinkedQueue<uint64_t>> window;   // sliding window per ID
  HashTable<uint32_t, int> cycleMs;
  LinkedQueue<Sample> allFrames;                       // sliding window for bus load
  uint64_t bitSum = 0;
public:
  explicit RateMonitor(RateConfig cfg = {}) : CFG(cfg) {}
  void setCycleTime(uint32_t id, int ms) { cycleMs[id] = ms; }
  void setConfig(const RateConfig& c) { CFG = c; }
  void record(const CanFrame& f);
  double getRate(uint32_t id) const;
  double getBusLoad(int bitrate = 500000) const;
  bool isFlooding(uint32_t id) const { return getRate(id) > CFG.maxFpsPerId; }
  bool isPeriodViolation(const CanFrame& f) const;
  string name() const override { return "RateMonitor"; }
  DetectionResult inspect(const CanFrame& f) override;
  void reset() override;
};