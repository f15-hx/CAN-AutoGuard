#pragma once

#include <atomic>
#include <cstdint>
#include <thread>
#include "DetectionResult.h"
using namespace std;

class AttackController
{
  atomic<bool> running;
  AttackType currentType;
  uint32_t targetID;
  uint64_t startTimeUs, endTimeUs;
  thread worker;
public:
  bool start(AttackType type, uint32_t targetId, int durationSec, int intensity);
  void stop();
  bool isRunning() const;
  uint64_t currentWindow() const;
};