// Owner: M2 | Attack control, run history kept on a stack
#include "AttackController.h"
#include <chrono>
#include <fstream>
#include <sstream>
using namespace std;

static uint64_t nowUs()
{
  using namespace chrono;
  return duration_cast<microseconds>(steady_clock::now().time_since_epoch()).count();
}

const char* AttackController::scenarioName(AttackType t)
{
  switch (t)
  {
    case AttackType::Spoofing: return "spoof";
    case AttackType::Flooding: return "flood";
    case AttackType::Replay: return "replay";
    case AttackType::Fuzzing: return "fuzz";
    default: return "none";
  }
}

bool AttackController::writeCommand(const string& line)
{
  ofstream f(commandFile, ios::trunc);
  if (!f) return false;
  f << "# Owner: M2 | Trigger file for AttackerNode\n" << line << "\n";
  return f.good();
}

void AttackController::joinWorker()
{
  if (worker.joinable() && worker.get_id() != this_thread::get_id()) worker.join();
}

bool AttackController::start(const AttackParams& p)
{
  if (p.type == AttackType::None || p.type == AttackType::Unknown) return false;
  if (p.duration < 1 || p.duration > 60 || p.rate < 1 || p.rate > 10000) return false;

  bool expected = false;
  if (!running.compare_exchange_strong(expected, true)) return false;
  joinWorker();

  int sequence;
  {
    lock_guard<mutex> lk(m);
    sequence = ++cmdSeq;
    current = p;
    startTimeUs = nowUs();
    endTimeUs = startTimeUs + (uint64_t)p.duration * 1000000ULL;
    runs.push({nextRunId++, p, startTimeUs, 0, "running"});
  }

  ostringstream ss;
  ss << sequence << ',' << scenarioName(p.type) << ',' << p.targetId << ',' << p.value << ','
     << p.rate << ',' << p.duration << ',' << p.seed << ',' << p.recordWindow << ',' << p.delay;

  if (!writeCommand(ss.str()))
  {
    lock_guard<mutex> lk(m);
    runs.top().state = "failed";
    runs.top().endUs = nowUs();
    running = false;
    return false;
  }

  int total = p.duration;
  if (p.type == AttackType::Replay) total += p.recordWindow + p.delay;

  worker = thread([this, total]()
  {
    for (int i = 0; i < total * 10 && running; ++i)
      this_thread::sleep_for(chrono::milliseconds(100));

    lock_guard<mutex> lk(m);
    if (running)
    {
      runs.top().state = "finished";
      runs.top().endUs = nowUs();
      running = false;
    }
  });
  return true;
}

bool AttackController::start(AttackType type, uint32_t targetId, int durationSec, int intensity)
{
  AttackParams p;
  p.type = type;
  p.targetId = targetId;
  p.duration = durationSec;
  p.rate = intensity;
  return start(p);
}

void AttackController::stop()
{
  if (running.exchange(false))
  {
    lock_guard<mutex> lk(m);
    writeCommand(to_string(++cmdSeq) + ",stop");
    if (!runs.empty())
    {
      runs.top().state = "stopped";
      runs.top().endUs = nowUs();
    }
  }
  joinWorker();
}

bool AttackController::isRunning() const { return running; }

uint64_t AttackController::currentWindow() const
{
  lock_guard<mutex> lk(m);
  return running ? nowUs() - startTimeUs : 0;
}

vector<AttackRun> AttackController::history() const
{
  lock_guard<mutex> lk(m);
  return runs.toVector();
}