#include "Routes.h"

using AlertIndex = map<pair<uint32_t, uint64_t>, vector<Alert>>;   // (canId, timestamp)

static AlertIndex indexAlerts(RouteContext& ctx)
{
  AlertIndex index;
  for (const Alert& a : visibleAlerts(ctx)) index[{a.canID, a.timestampUs}].push_back(a);
  return index;
}

static json frameToJson(RouteContext& ctx, const StoredFrame& s, const AlertIndex& index)
{
  const CanFrame& f = s.frame;
  ostringstream data;
  const char* digits = "0123456789ABCDEF";
  for (int i = 0; i < f.dlc && i < 8; ++i) data << digits[f.data[i] >> 4] << digits[f.data[i] & 15];

  json ids = json::array();
  auto it = index.find({f.id, f.timestampUs});
  if (it != index.end())
    for (const Alert& a : it->second) ids.push_back(a.alertID);

  const MessageDef* msg = ctx.dbc.getMessage(f.id);
  return {{"seq", s.seq}, {"timestampUs", f.timestampUs}, {"id", f.id}, {"idHex", idHex(f.id)},
          {"dlc", f.dlc}, {"data", data.str()}, {"name", msg ? json(msg->name) : json(nullptr)},
          {"flagged", s.status != "ok" || !ids.empty()}, {"alertIds", ids}};
}

void registerFrameRoutes(httplib::Server& svr, RouteContext& ctx)
{
  svr.Get("/api/frames", [&ctx](const httplib::Request& req, httplib::Response& res)
  {
    uint64_t id = 0, since = 0;
    if (!readParam(req, "id", id) || !readParam(req, "sinceUs", since))
      return sendError(res, 400, "id and sinceUs must be numbers");
    string flagged = req.get_param_value("flagged");
    if (req.has_param("flagged") && flagged != "true" && flagged != "false")
      return sendError(res, 400, "flagged must be true or false");

    AlertIndex index = indexAlerts(ctx);
    json all = json::array();
    for (const StoredFrame& s : ctx.frames.snapshot())
    {
      if (req.has_param("id") && s.frame.id != id) continue;
      if (s.frame.timestampUs < since) continue;
      json j = frameToJson(ctx, s, index);
      if (req.has_param("flagged") && j["flagged"].get<bool>() != (flagged == "true")) continue;
      all.push_back(j);
    }
    paginate(req, res, all);
  });

  svr.Get(R"(/api/frames/(\d+))", [&ctx](const httplib::Request& req, httplib::Response& res)
  {
    uint64_t seq = 0;
    parseUint(req.matches[1].str(), seq);
    AlertIndex index = indexAlerts(ctx);
    for (const StoredFrame& s : ctx.frames.snapshot())
    {
      if (s.seq != seq) continue;
      json j = frameToJson(ctx, s, index);
      j["alerts"] = json::array();
      for (const Alert& a : index[{s.frame.id, s.frame.timestampUs}])
        j["alerts"].push_back(alertToJson(a));
      return sendJson(res, j);
    }
    sendError(res, 404, "frame is no longer in the buffer");
  });
}