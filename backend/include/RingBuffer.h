#pragma once

#include <cstddef>
#include <mutex>
#include <vector>
using namespace std;

template<typename T>
class RingBuffer 
{
  vector<T> buffer;
  size_t head = 0;
  size_t count = 0;
  size_t dropped = 0;
  mutable mutex m;
public:
  explicit RingBuffer(size_t capacity) : buffer(capacity) {}

  bool push(const T& item) 
  {
    lock_guard<mutex> lock(m);
    if (buffer.empty() || count_ == buffer.size()) 
    {
      ++dropped;
      return false;
    }
    size_t tail = (head + count) % buffer.size();
    buffer[tail] = item;
    ++count;
    return true;
  }

  bool pop(T& out) 
  {
    lock_guard<mutex> lock(m);
    if (count_ == 0) return false;
    out = move(buffer[head]);
    head = (head + 1) % buffer.size();
    --count_;
    return true;
  }

  bool isEmpty() const 
  {
    lock_guard<mutex> lock(m);
    return count == 0;
  }

  bool isFull() const 
  {
    lock_guard<mutex> lock(m);
    return count == buffer.size();
}

  size_t size() const 
  {
    lock_guard<mutex> lock(m);
    return count;
  }

  size_t Dropped() const 
  {
    lock_guard<mutex> lock(m);
    return dropped;
  }
};