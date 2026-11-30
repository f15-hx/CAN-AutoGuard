#pragma once

#include "CanFrame.h"
#include "DetectionResult.h"
#include <string>
using namespace std;

class IDetector
{
  public:
  virtual ~IDetector() = default;
  virtual string name() const = 0;
  virtual DetectionResult inspect(const CanFrame& frame) = 0;
  virtual void reset() = 0;
};