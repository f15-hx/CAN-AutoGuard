#pragma once

#include <atomic>
#include <ctime>
#include <cstdint>
#include <mutex>
#include <vector>
#include <thread>
#include "DetectionResult.h"
using namespace std;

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

// Linked-list stack (LIFO): the latest attack run is always on top.
template<typename T>
class Stack
{
  struct Node { T value; Node* next; };
  Node* head = nullptr;
public:
  Stack() = default;
  Stack(const Stack&) = delete;
  Stack& operator=(const Stack&) = delete;
  ~Stack() { while (head) pop(); }
  void push(const T& v) { head = new Node{v, head}; }
  void pop() { if (head) { Node* old = head; head = head->next; delete old; } }
  T& top() { return head->value; }
  bool empty() const { return !head; }
  vector<T> toVector() const   // newest first
  {
    vector<T> out;
    for (Node* p = head; p; p = p->next) out.push_back(p->value);
    return out;
  }
};

class AttackController
{
  string commandFile;
  atomic<bool> running{false};
  AttackParams current;
  uint64_t startTimeUs = 0, endTimeUs = 0;
  thread worker;
  Stack<AttackRun> runs;
  int nextRunId = 1;
  int cmdSeq = static_cast<int>(time(nullptr) & 0x3FFFFFFF);   // unique across restarts: AttackerNode ignores a repeated command line
  mutable mutex m;
  bool writeCommand(const string& line);
  void joinWorker();
public:
  explicit AttackController(string cmdFile = "busmaster/attack_commands/command.txt") : commandFile(move(cmdFile)) {}
  ~AttackController() { stop(); }
  bool start(const AttackParams& p);
  bool start(AttackType type, uint32_t targetId, int durationSec, int intensity);
  void stop();
  bool isRunning() const;
  uint64_t currentWindow() const;
  vector<AttackRun> history() const;
  static const char* scenarioName(AttackType t);
};