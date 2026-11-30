#pragma once

#include "IDetector.h"
#include <deque>
#include <unordered_map>
using namespace std;

struct Entry 
{ 
  uint64_t hash; uint64_t ts; 
};

class ReplayDetector : public IDetector 
{
  uint64_t windowUS = 2000000;
  unordered_map<uint32_t, deque<Entry>> recent;
  unordered_map<uint32_t, int> lastCounter;
public:
  explicit ReplayDetector(uint64_t windowUs = 2'000'000) : windowUS(windowUs) {}
  void setWindow(uint64_t us) 
  { 
    windowUS = us; 
  }
  static uint64_t hashPayload(const CanFrame& f);
  string name() const override 
  { 
    return "ReplayDetector"; 
  }
  DetectionResult inspect(const CanFrame& f) override;
  void reset() override;
};
