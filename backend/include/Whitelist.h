#pragma once

#include <cstdint>
#include <unordered_map>
#include "DbcParser.h"
#include "IDetector.h"
using namespace std;

struct MessageRule
{
  uint8_t dlc = 8;
  int cycleTimeMs = 0;
};

class Whitelist : public IDetector
{
  unordered_map<uint32_t, MessageRule> rules;
public:
  void loadFromDbc(const DbcParser& dbc);
  void addRule(uint32_t id, const MessageRule& rule);
  bool isKnownId(uint32_t id) const;
  bool validateDlc(uint32_t id, uint8_t dlc) const;
  string name() const override 
  { 
    return "Whitelist"; 
  }
  DetectionResult inspect(const CanFrame& f) override;
  void reset() override {}
};