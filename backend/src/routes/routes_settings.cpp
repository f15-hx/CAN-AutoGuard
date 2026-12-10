// Owner: M3 | /api/health, /status, /mode, /settings/*, /export
#include "Routes.h"

static json thresholds;   // guarded by ctx.engineMutex
static json whitelistJson;

static bool writeFile(const string& path, const json& j)
{
  ofstream out(path, ios :: trunc);
  out << j.dump(2) << "\n";
  return out.good();
}

static bool inRange(const json& group, const char* key, double lo, double hi)
{
  if (!group.contains(key) || !group[key].is_number()) 
    return false;
  double v = group[key].get<double>();
  return v >= lo && v <= hi;
}

static bool validThresholds(const json& t)
{
  for (const char* g : {"rate", "replay", "signal"})
  {
    if (!t.contains(g) || !t[g].is_object()) 
      return false;
  }
  return inRange(t["rate"], "periodTolerancePct", 1, 99) && inRange(t["rate"], "floodFramesPerSec", 1, 100000) && inRange(t["rate"], "busLoadWarnPct", 1, 100) && inRange(t["replay"], "hashWindowFrames", 10, 100000) && t["replay"].contains("counterCheck") && t["replay"]["counterCheck"].is_boolean() && inRange(t["signal"], "maxRateOfChangePerSec", 1, 10000);
}

static bool validWhitelist(const json& w)
{
  if (!w.is_object() || !w.contains("ids") || !w["ids"].is_array()) 
    return false;
  set<int> seen;
  for (const json& e : w["ids"])
  {
    if (!e.is_object() || !inRange(e, "id", 0, 0x7FF) || !inRange(e, "dlc", 0, 8) || !inRange(e, "periodMs", 0, 60000) || !e.contains("name") || !e["name"].is_string())
      return false;
    if (!seen.insert(e["id"].get<int>()).second) 
      return false;
  }
  return true;
}

static void applyWhitelist(RouteContext& ctx, const json& w)
{
  ctx.whitelist = Whitelist{};
  for (const json& e : w["ids"])
    ctx.whitelist.addRule(e["id"].get<uint32_t>(), {static_cast<uint8_t>(e["dlc"].get<int>()), e["periodMs"].get<int>()});
}

static json statusJson(RouteContext& ctx)   // caller holds engineMutex
{
  double up = chrono :: duration<double>(chrono :: steady_clock :: now() - ctx.started).count();
  string source = ctx.sourceMode == "live" ? "udp://0.0.0.0:" + to_string(ctx.config.udpPort) : ctx.config.logFilePath;
  return {{"mode", ctx.sourceMode}, {"source", source}, {"running", true}, {"uptimeSec", up}, {"framesTotal", ctx.frames.totalFrames()}, {"alertsTotal", visibleAlerts(ctx).size()}, {"version", "0.1"}};
}

static void loadSettings(RouteContext& ctx)
{
  thresholds = {
    {"rate", {{"periodTolerancePct", 30}, {"floodFramesPerSec", 1500}, {"busLoadWarnPct", 70}}},
    {"replay", {{"hashWindowFrames", 2000}, {"counterCheck", true}}},
    {"signal", {{"maxRateOfChangePerSec", 80}}}};
  ifstream t(ctx.configDir + "/thresholds.json");
  json saved = t ? json :: parse(t, nullptr, false) : json();
  if (saved.is_object() && validThresholds(saved))  
    thresholds = saved;
  if (ctx.applyThresholds) 
    ctx.applyThresholds(thresholds);

  ifstream w(ctx.configDir + "/whitelist.json");
  json list = w ? json :: parse(w, nullptr, false) : json();
  if (validWhitelist(list))
  {
    whitelistJson = list;
    applyWhitelist(ctx, list);
    return;
  }
  whitelistJson = {{"ids", json :: array()}};   // fall back to the DBC
  for (const auto& [id, msg] : ctx.dbc.all())
  {
    whitelistJson["ids"].push_back({{"id", id}, {"idHex", idHex(id)}, {"name", msg.name}, {"dlc", msg.dlc}, {"periodMs", msg.cycleTimeMs}});
  }
  ctx.whitelist.loadFromDbc(ctx.dbc);
}

// Call after the DBC is loaded and the callbacks are set.
void registerSettingsRoutes(httplib::Server& svr, RouteContext& ctx)
{
  loadSettings(ctx);
  svr.Get("/api/health", [](const httplib::Request&, httplib::Response& res)
  {
    sendJson(res, {{"ok", true}});
  });

  svr.Get("/api/status", [&ctx](const httplib::Request&, httplib::Response& res)
  {
    lock_guard<mutex> lk(ctx.engineMutex);
    sendJson(res, statusJson(ctx));
  });

  svr.Put("/api/mode", [&ctx](const httplib::Request& req, httplib::Response& res)
  {
    static mutex switching;   // one switch at a time
    lock_guard<mutex> guard(switching);
    json body = json::parse(req.body, nullptr, false);
    if (!body.is_object() || !body.contains("mode") || !body["mode"].is_string())
      return sendError(res, 400, "body must contain a mode");
    string mode = body["mode"], file;
    if (mode != "live" && mode != "replay") return sendError(res, 400, "mode must be live or replay");
    if (mode == "replay")
    {
      if (!body.contains("file") || !body["file"].is_string())
        return sendError(res, 400, "replay needs a file");
      string name = body["file"];
      if (name.size() < 5 || name.find_first_of("/\\") != string :: npos || name.substr(name.size() - 4) != ".log")
        return sendError(res, 400, "file must be a .log file name");
      file = ctx.logsDir + "/" + name;
      if (!ifstream(file)) return sendError(res, 404, "log file not found");
    }

    // Not under engineMutex: stopping a source joins its thread, which may be waiting for that lock.
    if (!ctx.switchSource || !ctx.switchSource(mode, file))
      return sendError(res, 500, "could not switch source");
    lock_guard<mutex> lk(ctx.engineMutex);
    ctx.sourceMode = mode;
    if (mode == "replay") 
      ctx.config.logFilePath = file;
    sendJson(res, statusJson(ctx));
  });

  svr.Get("/api/settings/thresholds", [&ctx](const httplib::Request&, httplib::Response& res)
  {
    lock_guard<mutex> lk(ctx.engineMutex);
    sendJson(res, thresholds);
  });

  svr.Put("/api/settings/thresholds", [&ctx](const httplib :: Request& req, httplib :: Response& res)
  {
    json body = json :: parse(req.body, nullptr, false);
    if (!body.is_object() || !validThresholds(body))
      return sendError(res, 400, "invalid thresholds");
    lock_guard<mutex> lk(ctx.engineMutex);
    if (!writeFile(ctx.configDir + "/thresholds.json", body))
      return sendError(res, 500, "could not save thresholds");
    thresholds = body;
    if (ctx.applyThresholds) ctx.applyThresholds(thresholds);
    sendJson(res, thresholds);
  });

  svr.Get("/api/settings/whitelist", [&ctx](const httplib :: Request&, httplib :: Response& res)
  {
    lock_guard<mutex> lk(ctx.engineMutex);
    sendJson(res, whitelistJson);
  });

  svr.Put("/api/settings/whitelist", [&ctx](const httplib :: Request& req, httplib :: Response& res)
  {
    json body = json :: parse(req.body, nullptr, false);
    if (!validWhitelist(body)) 
      return sendError(res, 400, "invalid whitelist");
    lock_guard<mutex> lk(ctx.engineMutex);
    if (!writeFile(ctx.configDir + "/whitelist.json", body))
      return sendError(res, 500, "could not save whitelist");
    whitelistJson = body;
    applyWhitelist(ctx, body);
    sendJson(res, whitelistJson);
  });

  svr.Get("/api/export", [&ctx](const httplib :: Request& req, httplib :: Response& res)
  {
    string format = req.has_param("format") ? req.get_param_value("format") : "json";
    if (format == "json")
    {
      json items = json :: array();
      for (const Alert& a : visibleAlerts(ctx)) items.push_back(alertToJson(a));
      res.set_header("Content-Disposition", "attachment; filename=alerts.json");
      return sendJson(res, {{"items", items}, {"total", items.size()}});
    }

    if (format != "csv") 
      return sendError(res, 400, "format must be csv or json");
    
    ostringstream out;
    out << "alertId,timestampUs,type,severity,canId,count,description\n";
    for (const Alert& a : visibleAlerts(ctx))
    {
      string d;
      for (char c : a.description) 
      { 
        if (c == '"') 
          d += '"'; 
        d += c; 
      }
      out << a.alertID << ',' << a.timestampUs << ',' << categoryName(a.type) << ',' << severityName(a.severity) << ',' << a.canID << ',' << a.count << ",\"" << d << "\"\n";
    }
    res.set_header("Content-Disposition", "attachment; filename=alerts.csv");
    res.set_content(out.str(), "text/csv");
  });
}
