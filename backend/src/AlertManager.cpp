#include "AlertManager.h"

void AlertManager::raise(AttackType t, Severity s, const CanFrame& f, const string& reason)
{
  Alert a;
  {
    lock_guard<mutex> lock(m);
    // "Detector: rule" is everything before the second ": "
    size_t p = reason.find(": ");
    if (p != string::npos) p = reason.find(": ", p + 2);
    string key = to_string(f.id) + '|' + to_string(int(s)) + '|' + reason.substr(0, p);

    Seen& seen = dedup[key];
    if (seen.id && f.timestampUs >= seen.lastUs && f.timestampUs - seen.lastUs < 250000)
    {
      ++history[seen.id - 1].count;
      seen.lastUs = f.timestampUs;
      return;
    }
    a.alertID = history.size() + 1;
    a.type = t;
    a.severity = s;
    a.canID = f.id;
    a.timestampUs = f.timestampUs;
    a.description = reason;
    history.push_back(a);
    heap.push({s, a.alertID});
    seen = {a.alertID, f.timestampUs};
  }
  for (auto& listener : listeners) listener(a);   // outside the lock
}

vector<Alert> AlertManager::getTopAlerts(size_t n) const
{
  lock_guard<mutex> lock(m);
  MaxHeap copy = heap;
  vector<Alert> out;
  while (!copy.empty() && out.size() < n) out.push_back(history[copy.pop().id - 1]);
  return out;
}

bool AlertManager::acknowledge(uint64_t alertId)
{
  lock_guard<mutex> lock(m);
  if (alertId == 0 || alertId > history.size()) return false;
  history[alertId - 1].acknowledged = true;
  return true;
}

size_t AlertManager::totalCount() const
{
  lock_guard<mutex> lock(m);
  return history.size();
}
