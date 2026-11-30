#pragma once

#include "CanFrame.h"
#include <cstdint>
#include <map>
#include <string>
#include <unordered_map>
#include <vector>

using namespace std;

struct SignalDef 
{
  string name;
  int startBit = 0;
  int length = 0;
  bool littleEndian = true;
  bool isSigned = false;
  double factor = 1.0;
  double offset = 0.0;
  double minVal = 0.0;
  double maxVal = 0.0;
  string unit;
};

struct MessageDef 
{
  uint32_t id = 0;
  string name;
  uint8_t dlc = 8;
  // 0 means event-driven
  int cycleTimeMs = 0;
  vector<SignalDef> signals;
};

class DbcParser 
{ 
  unordered_map<uint32_t, MessageDef> messages;
public:
  bool load(const string& path);
  const MessageDef* getMessage(uint32_t id) const;
  map<string, double> decode(const CanFrame& f) const;
  const unordered_map<uint32_t, MessageDef>& all() const;
};