#include "CanFrame.h"
#include "AttackController.h"
#include "Logger.h"
#include "RateMonitor.h"

void RateMonitor::record(const CanFrame& f)
{
  LinkedQueue<uint64_t>& q = window[f.id];
  if (!q.empty() && f.timestampUs < q.back()) q.clear();   // clock restarted
  q.enqueue(f.timestampUs);
  while (q.front() + CFG.windowUs <= f.timestampUs) q.dequeue();

  if (!allFrames.empty() && f.timestampUs < allFrames.back().ts) { allFrames.clear(); bitSum = 0; }
  allFrames.enqueue({f.timestampUs, 47 + 8 * f.dlc});
  bitSum += 47 + 8 * f.dlc;
  while (allFrames.front().ts + CFG.windowUs <= f.timestampUs)
  {
    bitSum -= allFrames.front().bits;
    allFrames.dequeue();
  }
}

double RateMonitor::getRate(uint32_t id) const
{
  const auto* q = window.find(id);
  return q ? q->size() * 1e6 / CFG.windowUs : 0.0;
}

double RateMonitor::getBusLoad(int bitrate) const
{
  return bitrate > 0 ? 100.0 * bitSum * (1e6 / CFG.windowUs) / bitrate : 0.0;
}

// Call before record(): compares with the previous frame of the same ID.
bool RateMonitor::isPeriodViolation(const CanFrame& f) const
{
  const int* cycle = cycleMs.find(f.id);
  const auto* q = window.find(f.id);
  if (!cycle || *cycle <= 0 || !q || q->empty() || f.timestampUs < q->back()) return false;
  return f.timestampUs - q->back() < *cycle * 1000.0 * (1.0 - CFG.periodTolerance);
}

DetectionResult RateMonitor::inspect(const CanFrame& f)
{
  bool early = isPeriodViolation(f);
  record(f);
  if (isFlooding(f.id))
    return {true, AttackType::Flooding, 0.9, "frame_rate: too many frames per second"};
  if (early)
    return {true, AttackType::Spoofing, 0.5, "period_violation: frame arrived too early"};
  return {};
}

void RateMonitor::reset()
{
  window.clear();
  allFrames.clear();
  bitSum = 0;
}
