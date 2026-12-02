// Owner: M3 | Log file input
// Owner: M3 | Log file input (replay mode)
// Line format (docs/wire_format.md): timestampUs,0xID,dlc,HEXDATA   e.g. 2003,0x244,8,2319000000000000
#include "LogFileSource.h"
#include <algorithm>
#include <chrono>
#include <fstream>
#include <sstream>
using namespace std;

static bool parseLine(const string& line, CanFrame& f)
{
  if (line.empty() || line[0] == '#') return false;
  stringstream ss(line);
  string ts, id, dlc, hex;
  if (!getline(ss, ts, ',') || !getline(ss, id, ',') || !getline(ss, dlc, ',')) return false;
  getline(ss, hex, ',');
  try
  {
    f = CanFrame{};
    f.timestampUs = stoull(ts);
    f.id = static_cast<uint32_t>(stoul(id, nullptr, 0));   // base 0 accepts 0x244 and 580
    f.isExtended = f.id > 0x7FF;
    f.dlc = static_cast<uint8_t>(min(stoi(dlc), 8));
    hex.erase(remove_if(hex.begin(), hex.end(), [](char c) { return isspace(static_cast<unsigned char>(c)); }), hex.end());
    for (size_t i = 0; i < 8 && 2 * i + 1 < hex.size() && i < f.dlc; ++i)
      f.data[i] = static_cast<uint8_t>(stoul(hex.substr(2 * i, 2), nullptr, 16));
  }
  catch (const exception&) { return false; }   // header line or garbage: skip
  return true;
}

bool LogFileSource::start()
{
  if (running_) return true;
  if (worker.joinable()) worker.join();        // previous run already finished
  ifstream probe(path);
  if (!probe) return false;
  running_ = true;
  worker = thread(&LogFileSource::run, this);
  return true;
}

void LogFileSource::stop()
{
  running_ = false;
  if (worker.joinable()) worker.join();
}

void LogFileSource::run()
{
  using clk = chrono::steady_clock;
  ifstream in(path);
  string line;
  bool first = true;
  uint64_t logStart = 0;
  clk::time_point wallStart;

  while (running_)
  {
    if (!getline(in, line))
    {
      if (!follow) break;                       // end of file: replay finished
      in.clear();                               // follow mode: wait for new lines (tail -f)
      this_thread::sleep_for(chrono::milliseconds(100));
      continue;
    }
    if (!line.empty() && line.back() == '\r') line.pop_back();

    CanFrame f;
    if (!parseLine(line, f)) continue;

    // Pace against an absolute schedule so small sleeps do not accumulate drift.
    if (speed > 0.0)
    {
      if (first) { first = false; logStart = f.timestampUs; wallStart = clk::now(); }
      if (f.timestampUs > logStart)
      {
        auto target = wallStart + chrono::microseconds(static_cast<int64_t>((f.timestampUs - logStart) / speed));
        while (running_ && clk::now() < target)
          this_thread::sleep_for(min<clk::duration>(target - clk::now(), chrono::milliseconds(50)));
      }
    }
    if (!running_) break;
    if (callback) callback(f);
  }
  running_ = false;
}

