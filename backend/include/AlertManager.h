#pragma once

#include "IDetector.h"
#include <cstdint>
#include <functional>
#include <mutex>
#include <queue>
#include <string>
#include <unordered_map>
#include <vector>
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
    uint64_t alertId = 0;
    AttackType type = AttackType :: None;
    Severity severity = Severity :: Low;
    uint32_t canId = 0;
    uint64_t timestampUs = 0;
    string description;
    int count = 1;
    bool acknowledged = false;
};

struct Cmp 
{ 
  bool operator()(const Alert& a, const Alert& b) const 
  {
    return a.severity < b.severity; 
  } 
};
     
class AlertManager 
{
public:
  using Listener = function<void(const Alert&)>;
  void subscribe(Listener l) 
  { 
    listeners.push_back(move(l)); 
  }
  void raise(AttackType t, Severity s, const CanFrame& f, const string& reason);
  vector<Alert> getTopAlerts(size_t n) const;
  bool acknowledge(uint64_t alertId);
  size_t totalCount() const;
private:
  priority_queue<Alert, vector<Alert>, Cmp> queue;
  unordered_map<string, uint64_t> dedupKey;
  vector<Alert> history;
  vector<Listener> listeners;
  uint64_t nextId = 1;
  mutable mutex m;
};