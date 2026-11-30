#pragma once
#pragma once

#include "DbcParser.h"
#include "IDetector.h"
#include <map>
#include <string>
using namespace std;

struct Last 
{ 
  double value; uint64_t ts; 
};

class SignalValidator : public IDetector 
{
  const DbcParser& DBC;
  map<string, Last>   last;
  map<string, double> maxDelta;
public:
  explicit SignalValidator(const DbcParser& dbc) : DBC(dbc) {}
  void setMaxDelta(const string& signal, double perSecond);
  bool checkRange(const SignalDef& s, double value) const;
  bool checkRateOfChange(const string& signal, double value, uint64_t tsUs);
  bool checkCrossSignal();
  string name() const override 
  { 
    return "SignalValidator"; 
  }
  DetectionResult inspect(const CanFrame& f) override;
  void reset() override;
};