#include "Routes.h"

// AttackController uses its own clock, so remember the frame time at each start.
static mutex runMutex;
static map<int, uint64_t> startFrameUs;

static string scenarioApiName(AttackType t) { return categoryName(t); }

static AttackType scenarioType(const string& s)
{
  for (AttackType t : {AttackType::Spoofing, AttackType::Replay, AttackType::Flooding, AttackType::Fuzzing})
    if (scenarioApiName(t) == s) return t;
  return AttackType::None;
}

static AttackParams defaultsFor(AttackType t)
{
  AttackParams p;
  p.type = t;
  if (t == AttackType::Replay) p.targetId = 0x300;
  if (t == AttackType::Flooding) { p.targetId = 0; p.rate = 4000; }
  if (t == AttackType::Fuzzing) p.rate = 200;
  return p;
}

static json paramsToJson(const AttackParams& p)
{
  return {{"targetId", p.targetId}, {"fakeValue", p.value}, {"rate", p.rate}, {"duration", p.duration},
          {"recordWindow", p.recordWindow}, {"delay", p.delay}, {"seed", p.seed}};
}

static json runToJson(RouteContext& ctx, const AttackRun& r)
{
  uint64_t start = 0;
  {
    lock_guard<mutex> lk(runMutex);
    start = startFrameUs[r.runId];
  }
  uint64_t length = r.endUs > r.startUs ? r.endUs - r.startUs : 0;
  json result = nullptr;
  if (r.state == "finished" || r.state == "stopped")
  {
    uint64_t attackStart = start;
    if (r.params.type == AttackType::Replay)
      attackStart += (r.params.recordWindow + r.params.delay) * 1000000ULL;
    uint64_t end = start + length + 1000000, first = 0;
    int hits = 0, falsePositives = 0;
    for (const Alert& a : visibleAlerts(ctx))
    {
      if (a.timestampUs >= attackStart && a.timestampUs <= end)
      {
        ++hits;
        if (!first || a.timestampUs < first) first = a.timestampUs;
      }
      else if (a.timestampUs < attackStart && a.timestampUs + 2000000 >= attackStart) ++falsePositives;
    }
    result = {{"detected", hits > 0},
              {"latencyMs", hits ? json((first - attackStart) / 1000.0) : json(nullptr)},
              {"alertCount", hits}, {"falsePositives", falsePositives}};
  }
  return {{"runId", r.runId}, {"scenario", scenarioApiName(r.params.type)},
          {"targetId", r.params.targetId}, {"params", paramsToJson(r.params)}, {"startUs", start},
          {"endUs", r.state == "running" ? json(nullptr) : json(start + length)},
          {"state", r.state}, {"result", result}};
}

// Reads an optional whole number in [lo, hi] from the request body.
template <typename T>
static bool readField(const json& p, const char* key, T& out, double lo, double hi)
{
  if (!p.contains(key)) return true;
  if (!p[key].is_number()) return false;
  double v = p[key].get<double>();
  if (v < lo || v > hi) return false;
  out = static_cast<T>(v);
  return true;
}

void registerAttackRoutes(httplib::Server& svr, RouteContext& ctx)
{
  svr.Get("/api/attack/scenarios", [](const httplib::Request&, httplib::Response& res)
  {
    json items = json::array();
    for (AttackType t : {AttackType::Spoofing, AttackType::Replay, AttackType::Flooding, AttackType::Fuzzing})
      items.push_back({{"scenario", scenarioApiName(t)}, {"params", paramsToJson(defaultsFor(t))}});
    sendJson(res, {{"items", items}});
  });

  svr.Post("/api/attack/start", [&ctx](const httplib::Request& req, httplib::Response& res)
  {
    json body = json::parse(req.body, nullptr, false);
    if (!body.is_object() || !body.contains("scenario") || !body["scenario"].is_string())
      return sendError(res, 400, "body must contain a scenario");
    AttackType type = scenarioType(body["scenario"].get<string>());
    if (type == AttackType::None) return sendError(res, 400, "unknown scenario");

    AttackParams p = defaultsFor(type);
    json in = body.value("params", json::object());
    if (!in.is_object() || !readField(in, "targetId", p.targetId, 0, 0x7FF) ||
        !readField(in, "fakeValue", p.value, 0, 655.35) || !readField(in, "rate", p.rate, 1, 10000) ||
        !readField(in, "duration", p.duration, 1, 60) ||
        !readField(in, "recordWindow", p.recordWindow, 1, 30) ||
        !readField(in, "delay", p.delay, 0, 60) || !readField(in, "seed", p.seed, 0, 1000000))
      return sendError(res, 400, "a parameter is not a number or is out of range");

    if (ctx.attack.isRunning()) return sendError(res, 409, "an attack is already running");
    uint64_t now = ctx.frames.nowUs();
    if (!ctx.attack.start(p)) return sendError(res, 500, "could not start (check command.txt path)");

    AttackRun run = ctx.attack.history().front();
    {
      lock_guard<mutex> lk(runMutex);
      startFrameUs[run.runId] = now;
    }
    sendJson(res, runToJson(ctx, run));
  });

  svr.Post("/api/attack/stop", [&ctx](const httplib::Request&, httplib::Response& res)
  {
    if (!ctx.attack.isRunning()) return sendError(res, 409, "no attack is running");
    ctx.attack.stop();
    sendJson(res, runToJson(ctx, ctx.attack.history().front()));
  });

  svr.Get("/api/attack/status", [&ctx](const httplib::Request&, httplib::Response& res)
  {
    vector<AttackRun> runs = ctx.attack.history();
    bool active = ctx.attack.isRunning() && !runs.empty();
    sendJson(res, active ? runToJson(ctx, runs.front()) : json(nullptr));
  });

  svr.Get("/api/attack/runs", [&ctx](const httplib::Request&, httplib::Response& res)
  {
    json items = json::array();
    for (const AttackRun& r : ctx.attack.history()) items.push_back(runToJson(ctx, r));
    sendJson(res, {{"items", items}});
  });
}
