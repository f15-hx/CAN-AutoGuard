// Owner: M3 | Whitelist checks
// Owner: M3 | Whitelist checks (unknown ID, wrong DLC)
#include "Whitelist.h"
#include <sstream>
using namespace std;

static string hexId(uint32_t id)
{
  ostringstream os;
  os << "0x" << uppercase << hex << id;
  return os.str();
}

void Whitelist::loadFromDbc(const DbcParser& dbc)
{
  rules.clear();
  for (const auto& [id, msg] : dbc.all())
  {
    MessageRule r;
    r.dlc = msg.dlc;
    r.cycleTimeMs = msg.cycleTimeMs;
    rules[id] = r;
  }
}

void Whitelist::addRule(uint32_t id, const MessageRule& rule)
{
  rules[id] = rule;
}

bool Whitelist::isKnownId(uint32_t id) const
{
  return rules.find(id) != rules.end();
}

bool Whitelist::validateDlc(uint32_t id, uint8_t dlc) const
{
  auto it = rules.find(id);
  return it != rules.end() && it->second.dlc == dlc;
}

DetectionResult Whitelist::inspect(const CanFrame& f)
{
  DetectionResult r;
  if (!isKnownId(f.id))
  {
    r.suspicious = true;
    r.type = AttackType::Fuzzing;
    r.score = 0.9;
    r.reason = "unknown_id: " + hexId(f.id) + " is not in the whitelist";
    return r;
  }
  if (!validateDlc(f.id, f.dlc))
  {
    r.suspicious = true;
    r.type = AttackType::Fuzzing;
    r.score = 0.8;
    r.reason = "invalid_dlc: " + hexId(f.id) + " has DLC " + to_string(int(f.dlc)) +
               ", expected " + to_string(int(rules.at(f.id).dlc));
  }
  return r;
}

