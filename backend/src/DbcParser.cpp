// Owner: M3 | DBC parsing and signal decoding
#include "DbcParser.h"
#include <fstream>
#include <regex>
using namespace std;

static string trim(const string& s)
{
  size_t a = s.find_first_not_of(" \t\r\n");
  if (a == string::npos) return "";
  size_t b = s.find_last_not_of(" \t\r\n");
  return s.substr(a, b - a + 1);
}

bool DbcParser::load(const string& path)
{
  ifstream in(path);
  if (!in) return false;
  messages.clear();

  // BO_ 512 VehicleSpeed: 4 SpeedSensorECU
  static const regex boRe(R"(^BO_\s+(\d+)\s+(\w+)\s*:\s*(\d+)\s+\w+)");
  // SG_ Speed : 0|16@1+ (0.01,0) [0|250] "km/h" Receivers   (optional multiplexer marker before ':')
  static const regex sgRe(R"re(^SG_\s+(\w+)\s*(?:[mM]\d*\s*)?:\s*(\d+)\|(\d+)@([01])([+-])\s*\(\s*([^,\s]+)\s*,\s*([^)\s]+)\s*\)\s*\[\s*([^|\s]+)\s*\|\s*([^\]\s]+)\s*\]\s*"([^"]*)")re");
  // BA_ "GenMsgCycleTime" BO_ 512 20;
  static const regex baRe(R"re(^BA_\s+"GenMsgCycleTime"\s+BO_\s+(\d+)\s+(\d+)\s*;)re");

  unordered_map<uint32_t, int> cycle;   // BA_ lines can appear after the messages
  MessageDef* current = nullptr;
  string raw;
  while (getline(in, raw))
  {
    string line = trim(raw);
    if (line.empty()) continue;
    smatch m;
    try
    {
      if (regex_search(line, m, boRe))
      {
        uint32_t id = static_cast<uint32_t>(stoul(m[1]));
        if (id & 0x80000000u) id &= 0x1FFFFFFFu;     // DBC marks extended IDs with bit 31
        MessageDef def;
        def.id = id;
        def.name = m[2];
        def.dlc = static_cast<uint8_t>(stoi(m[3]));
        current = &(messages[id] = def);
      }
      else if (current && regex_search(line, m, sgRe))
      {
        SignalDef s;
        s.name = m[1];
        s.startBit = stoi(m[2]);
        s.length = stoi(m[3]);
        s.littleEndian = (m[4] == "1");
        s.isSigned = (m[5] == "-");
        s.factor = stod(m[6]);
        s.offset = stod(m[7]);
        s.minVal = stod(m[8]);
        s.maxVal = stod(m[9]);
        s.unit = m[10];
        current->signals.push_back(s);
      }
      else if (regex_search(line, m, baRe))
      {
        cycle[static_cast<uint32_t>(stoul(m[1]))] = stoi(m[2]);
      }
      else if (line.rfind("BO_", 0) == 0)
      {
        current = nullptr;   // a malformed message line: ignore its signals
      }
    }
    catch (const exception&) { /* skip a malformed line, keep parsing */ }
  }

  for (auto& [id, ms] : cycle)
  {
    auto it = messages.find(id);
    if (it != messages.end()) it->second.cycleTimeMs = ms;
  }
  return !messages.empty();
}

const MessageDef* DbcParser::getMessage(uint32_t id) const
{
  auto it = messages.find(id);
  return it == messages.end() ? nullptr : &it->second;
}

map<string, double> DbcParser::decode(const CanFrame& f) const
{
  map<string, double> out;
  const MessageDef* msg = getMessage(f.id);
  if (!msg) return out;

  for (const SignalDef& s : msg->signals)
  {
    // Skip signals that do not fit inside the received payload (short or fuzzed frames).
    if (s.littleEndian && s.startBit + s.length > int(f.dlc) * 8) continue;

    uint64_t raw = f.getSignalRaw(s.startBit, s.length, s.littleEndian);
    double value;
    if (s.isSigned && s.length > 0 && s.length < 64 && (raw >> (s.length - 1)) & 1u)
      value = static_cast<double>(static_cast<int64_t>(raw | (~0ULL << s.length)));   // sign-extend
    else
      value = static_cast<double>(raw);
    out[s.name] = value * s.factor + s.offset;
  }
  return out;
}

const unordered_map<uint32_t, MessageDef>& DbcParser::all() const
{
  return messages;
}
