#include "Routes.h"

// Frames and bits in the last complete second.
static Bucket lastSecond(RouteContext& ctx)
{
  auto b = ctx.frames.buckets();
  uint64_t sec = ctx.frames.nowUs() / 1000000;
  auto it = b.find(sec ? sec - 1 : 0);
  return it == b.end() ? Bucket{} : it->second;
}

static double busLoad(uint64_t bits, int bitrate)
{
  return bitrate > 0 ? min(100.0, 100.0 * bits / bitrate) : 0.0;
}

void registerStatsRoutes(httplib::Server& svr, RouteContext& ctx)
{
  svr.Get("/api/stats", [&ctx](const httplib::Request&, httplib::Response& res)
  {
    json sev = {{"low", 0}, {"medium", 0}, {"high", 0}, {"critical", 0}};
    json cat = {{"spoofing", 0}, {"replay", 0}, {"flood", 0}, {"fuzzing", 0}, {"unknown", 0}};
    json det = {{"Whitelist", 0}, {"SignalValidator", 0}, {"RateMonitor", 0}, {"ReplayDetector", 0}};
    vector<Alert> alerts = visibleAlerts(ctx);
    for (const Alert& a : alerts)
    {
      json j = alertToJson(a);
      for (auto& [group, key] : {pair<json*, string>{&sev, j["severity"]},
                                 {&cat, j["category"]}, {&det, j["detector"]}})
        if (group->contains(key)) (*group)[key] = (*group)[key].get<int>() + 1;
    }

    auto counts = ctx.frames.idCounts();
    vector<pair<uint32_t, uint64_t>> top(counts.begin(), counts.end());
    sort(top.begin(), top.end(), [](const auto& a, const auto& b) { return a.second > b.second; });
    json topIds = json::array();
    for (size_t i = 0; i < top.size() && i < 5; ++i)
      topIds.push_back({{"id", top[i].first}, {"idHex", idHex(top[i].first)}, {"count", top[i].second}});

    Bucket b = lastSecond(ctx);
    sendJson(res, {{"framesTotal", ctx.frames.totalFrames()}, {"framesPerSec", b.frames},
                   {"busLoadPct", busLoad(b.bits, ctx.config.bitrate)}, {"alertsTotal", alerts.size()},
                   {"alertsBySeverity", sev}, {"alertsByCategory", cat},
                   {"alertsByDetector", det}, {"topIds", topIds}});
  });

  svr.Get("/api/stats/timeseries", [&ctx](const httplib::Request& req, httplib::Response& res)
  {
    uint64_t window = 60;
    if (!readParam(req, "windowSec", window) || window < 1 || window > 600)
      return sendError(res, 400, "windowSec must be 1 to 600");

    map<uint64_t, int> perSec;
    for (const Alert& a : visibleAlerts(ctx)) ++perSec[a.timestampUs / 1000000];
    auto buckets = ctx.frames.buckets();
    uint64_t now = ctx.frames.nowUs() / 1000000;
    json points = json::array();
    for (uint64_t s = now >= window ? now - window + 1 : 0; s <= now; ++s)
    {
      Bucket b = buckets[s];
      points.push_back({{"tUs", s * 1000000}, {"frames", b.frames},
                        {"busLoadPct", busLoad(b.bits, ctx.config.bitrate)}, {"alerts", perSec[s]}});
    }
    sendJson(res, {{"bucketSec", 1}, {"points", points}});
  });

  svr.Get("/api/stats/ids", [&ctx](const httplib::Request&, httplib::Response& res)
  {
    uint64_t now = ctx.frames.nowUs();
    map<uint32_t, vector<uint64_t>> times;   // newest first
    for (const StoredFrame& s : ctx.frames.snapshot()) times[s.frame.id].push_back(s.frame.timestampUs);

    json items = json::array();
    for (const auto& [id, t] : times)
    {
      int fps = count_if(t.begin(), t.end(), [now](uint64_t x) { return x + 1000000 >= now; });
      const MessageDef* msg = ctx.dbc.getMessage(id);
      items.push_back({{"id", id}, {"idHex", idHex(id)},
                       {"name", msg ? json(msg->name) : json(nullptr)}, {"framesPerSec", fps},
                       {"expectedPeriodMs", msg ? json(msg->cycleTimeMs) : json(nullptr)},
                       {"lastPeriodMs", t.size() > 1 ? json((t[0] - t[1]) / 1000.0) : json(nullptr)}});
    }
    sendJson(res, {{"items", items}});
  });

  svr.Get("/api/ecus", [&ctx](const httplib::Request&, httplib::Response& res)
  {
    // Matches the senders in vehicle.dbc
    const vector<pair<string, uint32_t>> ecus = {
      {"EngineECU", 0x100}, {"SpeedSensorECU", 0x200}, {"BrakeECU", 0x300}, {"DoorECU", 0x400}};
    uint64_t now = ctx.frames.nowUs();
    auto seen = ctx.frames.idLastSeen();
    vector<Alert> alerts = visibleAlerts(ctx);
    vector<StoredFrame> frames = ctx.frames.snapshot();

    json items = json::array();
    for (const auto& [name, id] : ecus)
    {
      const MessageDef* msg = ctx.dbc.getMessage(id);
      uint64_t timeout = max<uint64_t>(1000000, msg ? msg->cycleTimeMs * 3000ULL : 0);
      int alertCount = 0;
      bool recent = false;
      for (const Alert& a : alerts)
      {
        if (a.canID != id) continue;
        ++alertCount;
        if (a.timestampUs + 3000000 >= now) recent = true;
      }
      int fps = count_if(frames.begin(), frames.end(), [&, id = id](const StoredFrame& s)
                         { return s.frame.id == id && s.frame.timestampUs + 1000000 >= now; });
      bool offline = !seen.count(id) || now - min(now, seen[id]) > timeout;
      items.push_back({{"name", name}, {"ids", json::array({id})},
                       {"status", offline ? "offline" : recent ? "warning" : "ok"},
                       {"framesPerSec", fps},
                       {"lastSeenUs", seen.count(id) ? json(seen[id]) : json(nullptr)},
                       {"alertCount", alertCount}});
    }
    sendJson(res, {{"items", items}});
  });

  svr.Get("/api/metrics", [&ctx](const httplib::Request&, httplib::Response& res)
  {
    EngineStats s = ctx.engine.stats();
    sendJson(res, {{"framesProcessed", s.framesProcessed}, {"framesBlocked", s.framesBlocked},
                   {"alertsRaised", s.alerts}, {"lastLatencyUs", s.lastLatencyUs},
                   {"engineMode", ctx.engine.mode() == Mode::IPS ? "ips" : "ids"}});
  });
}
