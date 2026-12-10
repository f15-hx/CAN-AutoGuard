#pragma once

#include "Alert.h"
#include "CanFrame.h"
#include <fstream>
#include <mutex>
#include <string>
#include <vector>
using namespace std;

class Logger
{
  string directory;
  ofstream frameLog, alertLog;
  vector<Alert> alertHistory;
  mutable mutex m;
  bool ensureOpen();
public:
  explicit Logger(string dir) : directory(move(dir)) {}
  void logFrame(const CanFrame& f, const string& status);   // status: "ok" | "flagged" | "blocked"
  void logAlert(const Alert& a);
  bool exportCsv(const string& path) const;
  bool exportJson(const string& path) const;
  size_t alertCount() const;
};
