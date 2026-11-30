#pragma once

#include <cstdint>
#include <string>
#include "DetectionResult.h"
using namespace std;

enum class Severity
{
  Low = 1,
  Medium = 2,
  High = 3,
  Critical = 4
};

struct Alert
{
  uint64_t alertID = 0;
  AttackType type = AttackType :: Unknown;
  Severity severity = Severity :: Low;
  uint32_t canID = 0;
  uint64_t timestampUs = 0;
  string description;
  int count = 1;
  bool acknowledged = false;
};