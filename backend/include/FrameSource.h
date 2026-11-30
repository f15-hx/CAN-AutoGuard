#pragma once

#include "CanFrame.h"
#include <functional>
#include <utility>

using namespace std;

class FrameSource 
{
public:
  using Callback = function<void(const CanFrame&)>;
  virtual ~FrameSource() = default;
  void onFrame(Callback cb) 
  { 
    callback = move(cb); 
  }
  virtual bool start() = 0;
  virtual void stop()  = 0;
protected:
  Callback callback;
};
