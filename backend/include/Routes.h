#pragma once

// These two must come BEFORE the project headers: "using namespace std" ahead of
// windows.h makes "byte" ambiguous on Windows.
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include "httplib.h"
#include "json.hpp"

#include <algorithm>
#include <atomic>
#include <chrono>
#include <deque>
#include <fstream>
#include <functional>
#include <map>
#include <mutex>
#include <set>
#include <sstream>

#include "AlertManager.h"
#include "AttackController.h"
#include "Config.h"
#include "DbcParser.h"
#include "DetectionEngine.h"
#include "Whitelist.h"

using namespace std;
using json = nlohmann::json;

struct StoredFrame
{
  uint64_t seq;
  CanFrame frame;
  string status;
};

struct Bucket
{
  int frames = 0;
  uint64_t bits = 0;
};

// Recent frames and traffic counters. Call add() once for every processed frame.
class FrameStore
{
  mutable mutex m;
  deque<StoredFrame> recent;
  map<uint32_t, uint64_t> counts, lastSeen;
  map<uint64_t, Bucket> seconds;
  uint64_t total = 0, lastUs = 0;
  chrono::steady_clock::time_point lastWall = chrono::steady_clock::now();
public:
  void add(const CanFrame& f, const string& status)
  {
    lock_guard<mutex> lk(m);
    recent.push_back({++total, f, status});
    if (recent.size() > 5000) recent.pop_front();
    ++counts[f.id];
    lastSeen[f.id] = f.timestampUs;
    lastUs = f.timestampUs;
    lastWall = chrono::steady_clock::now();
    Bucket& b = seconds[f.timestampUs / 1000000];
    ++b.frames;
    b.bits += 47 + 8 * f.dlc;
    while (seconds.size() > 700) seconds.erase(seconds.begin());
  }
  // Frame clock "now": keeps moving when the bus goes quiet.
  uint64_t nowUs() const
  {
    lock_guard<mutex> lk(m);
    return lastUs + chrono::duration_cast<chrono::microseconds>(chrono::steady_clock::now() - lastWall).count();
  }
  vector<StoredFrame> snapshot() const
  {
    lock_guard<mutex> lk(m);
    return vector<StoredFrame>(recent.rbegin(), recent.rend());   // newest first
  }
  uint64_t totalFrames() const { lock_guard<mutex> lk(m); return total; }
  map<uint32_t, uint64_t> idCounts() const { lock_guard<mutex> lk(m); return counts; }
  map<uint32_t, uint64_t> idLastSeen() const { lock_guard<mutex> lk(m); return lastSeen; }
  map<uint64_t, Bucket> buckets() const { lock_guard<mutex> lk(m); return seconds; }
};

struct RouteContext
{
  DetectionEngine& engine;
  AlertManager& alerts;
  AttackController& attack;
  DbcParser& dbc;
  Whitelist& whitelist;
  Config& config;

  FrameStore frames;
  mutex engineMutex;                 // hold this around engine.processFrame()
  atomic<uint64_t> clearedUpTo{0};   // alerts up to this ID are hidden
  chrono::steady_clock::time_point started = chrono::steady_clock::now();
  string configDir = "backend/config";
  string logsDir = "busmaster/logs";
  string sourceMode = "live";        // guarded by engineMutex

  // Wire these in main.cpp
  function<bool(const string& mode, const string& file)> switchSource;
  function<void(const json&)> applyThresholds;

  RouteContext(DetectionEngine& e, AlertManager& a, AttackController& at, DbcParser& d,
               Whitelist& w, Config& c)
    : engine(e), alerts(a), attack(at), dbc(d), whitelist(w), config(c) {}
};

void registerAlertRoutes(httplib::Server& svr, RouteContext& ctx);
void registerAttackRoutes(httplib::Server& svr, RouteContext& ctx);
void registerFrameRoutes(httplib::Server& svr, RouteContext& ctx);
void registerSettingsRoutes(httplib::Server& svr, RouteContext& ctx);
void registerStatsRoutes(httplib::Server& svr, RouteContext& ctx);

// ---------------- helpers ----------------
inline void sendJson(httplib::Response& res, const json& j, int status = 200)
{
  res.status = status;
  res.set_content(j.dump(-1, ' ', false, json::error_handler_t::replace), "application/json");
}

inline void sendError(httplib::Response& res, int status, const string& message)
{
  string code = status == 400 ? "bad_request" : status == 404 ? "not_found"
              : status == 409 ? "conflict" : "internal";
  sendJson(res, {{"error", {{"code", code}, {"message", message}}}}, status);
}

// Accepts decimal or 0x hex. Returns false if the text is not a non-negative number.
inline bool parseUint(const string& s, uint64_t& out)
{
  try
  {
    size_t used = 0;
    if (s.empty() || s[0] == '-') return false;
    bool isHex = s.rfind("0x", 0) == 0 || s.rfind("0X", 0) == 0;
    out = stoull(s, &used, isHex ? 16 : 10);
    return used == s.size();
  }
  catch (const exception&) { return false; }
}

// Missing parameter keeps the default already in "out".
inline bool readParam(const httplib::Request& req, const char* name, uint64_t& out)
{
  return !req.has_param(name) || parseUint(req.get_param_value(name), out);
}

inline bool paginate(const httplib::Request& req, httplib::Response& res, const json& all)
{
  uint64_t limit = 100, offset = 0;
  if (!readParam(req, "limit", limit) || !readParam(req, "offset", offset) || limit < 1 || limit > 1000)
  {
    sendError(res, 400, "limit must be 1 to 1000 and offset 0 or more");
    return false;
  }
  json items = json::array();
  for (size_t i = offset; i < all.size() && items.size() < limit; ++i) items.push_back(all[i]);
  sendJson(res, {{"items", items}, {"total", all.size()}, {"limit", limit}, {"offset", offset}});
  return true;
}

inline string idHex(uint32_t id)
{
  ostringstream os;
  os << "0x" << uppercase << hex << id;
  return os.str();
}

inline string severityName(Severity s)
{
  switch (s)
  {
    case Severity::Low: return "low";
    case Severity::Medium: return "medium";
    case Severity::High: return "high";
    default: return "critical";
  }
}

inline string categoryName(AttackType t)
{
  switch (t)
  {
    case AttackType::Spoofing: return "spoofing";
    case AttackType::Replay: return "replay";
    case AttackType::Flooding: return "flood";
    case AttackType::Fuzzing: return "fuzzing";
    default: return "unknown";
  }
}

// DetectionEngine writes descriptions as "Detector: rule: text".
inline json alertToJson(const Alert& a)
{
  string detector, rule, text = a.description;
  size_t p = text.find(": ");
  if (p != string::npos) { detector = text.substr(0, p); text = text.substr(p + 2); }
  p = text.find(": ");
  if (p != string::npos) { rule = text.substr(0, p); text = text.substr(p + 2); }
  return {{"id", a.alertID}, {"timestampUs", a.timestampUs}, {"severity", severityName(a.severity)},
          {"category", categoryName(a.type)}, {"detector", detector}, {"rule", rule},
          {"canId", a.canID}, {"idHex", idHex(a.canID)}, {"frameSeq", nullptr}, {"message", text},
          {"details", {{"count", a.count}}}, {"acknowledged", a.acknowledged}};
}

// Newest first, without cleared alerts.
inline vector<Alert> visibleAlerts(RouteContext& ctx)
{
  vector<Alert> v = ctx.alerts.getTopAlerts(ctx.alerts.totalCount());
  uint64_t cut = ctx.clearedUpTo;
  v.erase(remove_if(v.begin(), v.end(), [cut](const Alert& a) { return a.alertID <= cut; }), v.end());
  sort(v.begin(), v.end(), [](const Alert& a, const Alert& b) { return a.alertID > b.alertID; });
  return v;
}