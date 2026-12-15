#pragma once

#include <cstdint>
#include <cstddef>
#include <string>
using namespace std;

struct Config 
{
  string dbcPath = "busmaster/dbc/vehicle.dbc";
  string logDir = "logs";
  string inputMode = "udp";
  string logFilePath = "";
  uint16_t udpPort = 9000;
  uint16_t serverPort = 8080;
  size_t ringBufferSize = 1024;
  int bitrate = 500000;
  double maxFpsPerId = 100.0;
  double periodTolerance = 0.2;
  uint64_t replayWindowUs = 1000000;
  double blockThreshold = 0.8;
  bool ipsMode = false;

  static Config load(const string& path);
  bool save(const string& path) const;
};