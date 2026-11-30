#pragma once

#include "IDetector.h"
#include <deque>
#include <unordered_map>
using namespace std;

struct RateConfig 
{
  uint64_t windowUs = 1'000'000;
  double   maxFpsPerId = 300.0;
  double   periodTolerance = 0.5;
};

class RateMonitor : public IDetector 
{
  RateConfig CFG;
  unordered_map<uint32_t, deque<uint64_t>> window;
  unordered_map<uint32_t, int> cycleMs;
  deque<uint64_t> allFrames;
public:
  explicit RateMonitor(RateConfig cfg = {}) : CFG(cfg) {}
  void setCycleTime(uint32_t id, int cycleMs);
  void setConfig(const RateConfig& c) 
  { 
    CFG = c; 
  }
  void record(const CanFrame& f);
  double getRate(uint32_t id) const;
  double getBusLoad(int bitrate = 500000) const;
  bool isFlooding(uint32_t id) const;
  bool isPeriodViolation(const CanFrame& f) const;
  string name() const override 
  { 
    return "RateMonitor"; 
  }
  DetectionResult inspect(const CanFrame& f) override;
  void reset() override;
};