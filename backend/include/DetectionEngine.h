#pragma once

#include "AlertManager.h"
#include "IDetector.h"
#include <atomic>
#include <memory>
#include <mutex>
#include <vector>
using namespace std;

enum class Mode 
{ 
  IDS, 
  IPS 
};

struct EngineStats 
{
  uint64_t framesProcessed = 0, framesBlocked = 0, alerts = 0;
  double   lastLatencyUs = 0;
};

class DetectionEngine 
{
  AlertManager& Alerts;
  vector<shared_ptr<IDetector>> detectors;
  atomic<Mode> Mod{Mode :: IDS};
  double blockThreshold_ = 0.7;
  EngineStats statistics;
  mutable mutex statsMutex;
public:
  explicit DetectionEngine(AlertManager& alerts) : Alerts(alerts) {}
  void registerDetector(shared_ptr<IDetector> d);
  bool processFrame(const CanFrame& f);
  double computeRiskScore(const vector<DetectionResult>& r) const;
  void setMode(Mode m) 
  { 
    Mod = m; 
  }
  Mode mode() const    
  { 
    return Mod; 
  }
  void setBlockThreshold(double t) 
  { 
    blockThreshold_ = t; 
  }
  EngineStats stats() const 
  { 
    lock_guard<mutex> lock(statsMutex);
    return statistics; 
  }
};
