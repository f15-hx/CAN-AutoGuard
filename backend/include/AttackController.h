#pragma once

#include <atomic>
#include <cstdint>
#include <mutex>
#include <vector>
#include <thread>
#include "DetectionResult.h"
using namespace std;

enum class AttackType
{
  None,
  Spoofing,
  Replay,
  Flooding,
  Fuzzing,
  Unknown
};

struct AttackParams
{
  AttackType type = AttackType :: None;
  uint32_t targetId = 0x200;
  double value = 255.0;
  int rate = 100;
  int duration = 5; 
  int recordWindow = 2;
  int delay = 5;
  int seed = 1;
};

struct AttackRun
{
  int runId = 0;
  AttackParams params;
  uint64_t startUs = 0, endUs = 0;
  string state = "running";
};

class AttackController
{
  string commandFile = "busmaster/attack_commands/command.txt";
  atomic<bool> running{false};
  AttackParams current;
  uint64_t startTimeUs = 0, endTimeUs = 0;
  thread worker;
  vector<AttackRun> runs;
  int nextRunId = 1;
  int cmdSeq = 0;
  mutable mutex m;
  bool writeCommand(const string& line);
  void joinWorker();
public:
  explicit AttackController(string cmdFile = "busmaster/attack_commands/command.txt") : commandFile(move(cmdFile)) {}
  ~AttackController() 
  { 
    stop(); 
  }
  bool start(const AttackParams& p);  
  bool start(AttackType type, uint32_t targetId, int durationSec, int intensity);
  void stop();
  bool isRunning() const;
  uint64_t currentWindow() const;
  vector<AttackRun> history() const;
  static const char* scenarioName(AttackType t);
};