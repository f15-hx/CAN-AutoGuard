#pragma once

#include <cstdint>
#include <thread>
#include <atomic>
#include "FrameSource.h"
using namespace std;

class UdpSource : public FrameSource
{
  uint16_t port;
  atomic<bool> running{false};
  thread worker;
  intptr_t sock = -1;
  void run();
  public:
  explicit UdpSource(uint16_t p) : port(p) {}
  bool start() override;
  void stop() override;
  ~UdpSource()
  { 
    stop(); 
  }
};
