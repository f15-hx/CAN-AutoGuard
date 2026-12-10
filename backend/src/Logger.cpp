#include "Logger.h"
#include "json.hpp"
#include <cstdio>
#include <filesystem>
#include <iomanip>
#include <sstream>

using namespace std;

static const char* typeName(AttackType t)
{
  switch (t)
  {
    case AttackType :: Spoofing: 
      return "spoofing";
    case AttackType :: Replay:   
      return "replay";
    case AttackType :: Flooding:
      return "flood";
    case AttackType :: Fuzzing:  
      return "fuzzing";
    default:                  
      return "unknown";
  }
}

static const char* sevName(Severity s)
{
  switch (s)
  {
    case Severity :: Low:    
      return "low";
    case Severity :: Medium: 
      return "medium";
    case Severity :: High:   
      return "high";
    default:               
      return "critical";
  }
}

static string csvEscape(const string& s)
{
  string o = "\"";
  for (char c : s)
  {
    if (c == '"') 
    o += '"';
    o += c;
  }
  return o + "\"";
}

bool Logger :: ensureOpen()
{
  if (frameLog.is_open() && alertLog.is_open()) 
    return true;

  error_code ec;
  filesystem :: create_directories(directory, ec);

  if (!frameLog.is_open())
    frameLog.open(directory + "/frames.log", ios :: app);

  if (!alertLog.is_open())
  {
    bool fresh = !filesystem::exists(directory + "/alerts.csv", ec);
    alertLog.open(directory + "/alerts.csv", ios :: app);

    if (alertLog && fresh)
      alertLog << "alertId,timestampUs,type,severity,canId,count,description\n";
  }
  return frameLog.is_open() && alertLog.is_open();
}

void Logger :: logFrame(const CanFrame& f, const string& status)
{
  lock_guard<mutex> lk(m);
  if (!ensureOpen()) 
    return;

  ostringstream hex;

  for (int i = 0; i < f.dlc && i < 8; ++i)
    hex << uppercase << std :: hex << setw(2) << setfill('0') << (int)f.data[i];

  frameLog << f.timestampUs << ",0x" << std :: hex << uppercase << f.id << std :: dec << ',' << (int)f.dlc << ',' << hex.str() << ',' << status << '\n';
}

void Logger :: logAlert(const Alert& a)
{
  lock_guard<mutex> lk(m);
  alertHistory.push_back(a);

  if (!ensureOpen()) 
    return;

  alertLog << a.alertID << ',' << a.timestampUs << ',' << typeName(a.type) << ',' << sevName(a.severity) << ',' << a.canID << ',' << a.count << ',' << csvEscape(a.description) << '\n';

  alertLog.flush(); // evaluate.py may read while we run
}

bool Logger :: exportCsv(const string& path) const
{
  lock_guard<mutex> lk(m);
  ofstream f(path, ios::trunc);
  if (!f) 
    return false;

  f << "alertId,timestampUs,type,severity,canId,count,description\n";

  for (const auto& a : alertHistory)
      f << a.alertID << ',' << a.timestampUs << ',' << typeName(a.type) << ',' << sevName(a.severity) << ',' << a.canID << ',' << a.count << ',' << csvEscape(a.description) << '\n';

  return f.good();
}

bool Logger :: exportJson(const string& path) const
{
  lock_guard<mutex> lk(m);
  nlohmann :: json arr = nlohmann :: json :: array();

  for (const auto& a : alertHistory)
  arr.push_back(
    {
      {"id", a.alertID},
      {"timestampUs", a.timestampUs},
      {"category", typeName(a.type)},
      {"severity", sevName(a.severity)},
      {"canId", a.canID},
      {"message", a.description},
      {"acknowledged", a.acknowledged}
    });

  ofstream f(path, ios::trunc);
  if (!f) 
    return false;

  f << nlohmann :: json { {"items", arr}, {"total", arr.size()} }.dump(2);
  return f.good();
}

size_t Logger :: alertCount() const
{
  lock_guard<mutex> lk(m);
  return alertHistory.size();
}
