// Owner: M3 | Load/save thresholds
// Owner: M3 | Load/save thresholds
#include "Config.h"
#include "json.hpp"
#include <fstream>
using namespace std;
using nlohmann::json;

// Missing file or missing keys fall back to the defaults in Config.h.
Config Config::load(const string& path)
{
  Config c;
  ifstream in(path);
  if (!in) return c;
  json j = json::parse(in, nullptr, false);    // false = no exceptions
  if (j.is_discarded() || !j.is_object()) return c;

  c.dbcPath         = j.value("dbcPath", c.dbcPath);
  c.logDir          = j.value("logDir", c.logDir);
  c.inputMode       = j.value("inputMode", c.inputMode);
  c.logFilePath     = j.value("logFilePath", c.logFilePath);
  c.udpPort         = j.value("udpPort", c.udpPort);
  c.serverPort      = j.value("serverPort", c.serverPort);
  c.ringBufferSize  = j.value("ringBufferSize", c.ringBufferSize);
  c.bitrate         = j.value("bitrate", c.bitrate);
  c.maxFpsPerId     = j.value("maxFpsPerId", c.maxFpsPerId);
  c.periodTolerance = j.value("periodTolerance", c.periodTolerance);
  c.replayWindowUs  = j.value("replayWindowUs", c.replayWindowUs);
  c.blockThreshold  = j.value("blockThreshold", c.blockThreshold);
  c.ipsMode         = j.value("ipsMode", c.ipsMode);
  return c;
}

bool Config::save(const string& path) const
{
  json j = {
    {"dbcPath", dbcPath}, {"logDir", logDir}, {"inputMode", inputMode}, {"logFilePath", logFilePath},
    {"udpPort", udpPort}, {"serverPort", serverPort}, {"ringBufferSize", ringBufferSize},
    {"bitrate", bitrate}, {"maxFpsPerId", maxFpsPerId}, {"periodTolerance", periodTolerance},
    {"replayWindowUs", replayWindowUs}, {"blockThreshold", blockThreshold}, {"ipsMode", ipsMode}
  };
  ofstream out(path);
  if (!out) return false;
  out << j.dump(2) << "\n";
  return static_cast<bool>(out);
}
