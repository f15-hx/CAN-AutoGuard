#pragma once

#include "AlertManager.h"
#include <fstream>
#include <mutex>
#include <string>
using namespace std;

class Logger 
{
  string directory;
  ofstream frameLog, alertLog;
  mutable mutex m;
public:
  explicit Logger(string dir) : directory(move(dir)) {}
  void logFrame(const CanFrame& f, const string& status);
  void logAlert(const Alert& a);
  bool exportCsv(const string& path) const;
  bool exportJson(const string& path) const;
};
