#pragma once

#include "FrameSource.h"
#include <atomic>
#include <string>
#include <thread>
#include <utility>
using namespace std;

class LogFileSource : public FrameSource 
{
  void run();
  string path;
  bool follow;
  double speed;
  atomic<bool> running_{false};
  thread worker;
public:
  explicit LogFileSource(string p, bool f = false, double s = 1.0) : path(move(p)), follow(f), speed(s) {}
  ~LogFileSource() override { stop(); }
  bool start() override;
  void stop() override;
};