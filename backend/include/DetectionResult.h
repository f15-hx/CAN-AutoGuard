#pragma once

#include <iostream>
#include <string>
using namespace std;

enum class AttackType
{
  None, 
  Spoofing, 
  Replay, 
  Flooding, 
  Fuzzing, 
  Unknown
};

struct DetectionResult
{
  bool suspicious = false;
  AttackType type = AttackType :: None;
  double score = 0.0;
  string reason;
};