#include "Routes.h"

void registerAlertRoutes(httplib::Server& svr, RouteContext& ctx)
{
  svr.Get("/api/alerts", [&ctx](const httplib::Request& req, httplib::Response& res)
  {
    uint64_t canId = 0, since = 0;
    if (!readParam(req, "canId", canId) || !readParam(req, "sinceUs", since))
      return sendError(res, 400, "canId and sinceUs must be numbers");

    json all = json::array();
    for (const Alert& a : visibleAlerts(ctx))
    {
      if (req.has_param("canId") && a.canID != canId) continue;
      if (a.timestampUs < since) continue;
      json j = alertToJson(a);
      bool match = true;
      for (const char* key : {"severity", "category", "detector"})
        if (req.has_param(key) && j[key] != req.get_param_value(key)) match = false;
      if (match) all.push_back(j);
    }
    paginate(req, res, all);
  });

  svr.Get(R"(/api/alerts/(\d+))", [&ctx](const httplib::Request& req, httplib::Response& res)
  {
    uint64_t id = 0;
    parseUint(req.matches[1].str(), id);
    for (const Alert& a : visibleAlerts(ctx))
    {
      if (a.alertID != id) continue;
      json j = alertToJson(a);
      j["frame"] = nullptr;
      for (const StoredFrame& s : ctx.frames.snapshot())
      {
        if (s.frame.id != a.canID || s.frame.timestampUs != a.timestampUs) continue;
        j["frameSeq"] = s.seq;
        j["frame"] = {{"seq", s.seq}, {"timestampUs", s.frame.timestampUs}, {"id", s.frame.id},
                      {"idHex", idHex(s.frame.id)}, {"dlc", s.frame.dlc}};
        break;
      }
      return sendJson(res, j);
    }
    sendError(res, 404, "alert not found");
  });

  svr.Post(R"(/api/alerts/(\d+)/ack)", [&ctx](const httplib::Request& req, httplib::Response& res)
  {
    uint64_t id = 0;
    parseUint(req.matches[1].str(), id);
    if (id <= ctx.clearedUpTo || !ctx.alerts.acknowledge(id))
      return sendError(res, 404, "alert not found");
    for (const Alert& a : visibleAlerts(ctx))
      if (a.alertID == id) return sendJson(res, alertToJson(a));
    sendError(res, 404, "alert not found");
  });

  svr.Post("/api/alerts/clear", [&ctx](const httplib::Request&, httplib::Response& res)
  {
    vector<Alert> v = visibleAlerts(ctx);
    if (!v.empty()) ctx.clearedUpTo = v.front().alertID;
    sendJson(res, {{"cleared", v.size()}});
  });
}
