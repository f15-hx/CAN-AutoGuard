// Owner: M3 | Detection pipeline
// Owner: M3 | Detection pipeline
#include "DetectionEngine.h"
#include <chrono>
using namespace std;

void DetectionEngine::registerDetector(shared_ptr<IDetector> d)
{
  if (d) detectors.push_back(move(d));
}

// Noisy-OR: risk = 1 - product(1 - score_i) over suspicious results.
// Independent detectors that agree push the risk up; one weak signal alone stays weak.
double DetectionEngine::computeRiskScore(const vector<DetectionResult>& r) const
{
  double clean = 1.0;
  for (const auto& d : r)
  {
    if (!d.suspicious) continue;
    double s = d.score < 0.0 ? 0.0 : (d.score > 1.0 ? 1.0 : d.score);
    clean *= (1.0 - s);
  }
  return 1.0 - clean;
}

static Severity severityFor(double score)
{
  if (score >= 0.9) return Severity::Critical;
  if (score >= 0.7) return Severity::High;
  if (score >= 0.4) return Severity::Medium;
  return Severity::Low;
}

// Returns true  -> frame is allowed (forward it)
//         false -> frame is blocked (IPS mode only, risk >= blockThreshold_)
bool DetectionEngine::processFrame(const CanFrame& f)
{
  auto t0 = chrono::steady_clock::now();

  vector<DetectionResult> results;
  results.reserve(detectors.size());
  uint64_t raised = 0;

  for (auto& d : detectors)
  {
    DetectionResult r = d->inspect(f);
    if (r.suspicious)
    {
      AttackType t = (r.type == AttackType::None) ? AttackType::Unknown : r.type;
      Alerts.raise(t, severityFor(r.score), f, d->name() + ": " + r.reason);
      ++raised;
    }
    results.push_back(move(r));
  }

  double risk = computeRiskScore(results);
  bool blocked = (Mod.load() == Mode::IPS) && risk >= blockThreshold_;

  double us = chrono::duration<double, micro>(chrono::steady_clock::now() - t0).count();
  {
    lock_guard<mutex> lock(statsMutex);
    ++statistics.framesProcessed;
    statistics.alerts += raised;
    if (blocked) ++statistics.framesBlocked;
    statistics.lastLatencyUs = us;
  }
  return !blocked;
}

