#pragma once

#include "Alert.h"
#include "CanFrame.h"
#include "RingBuffer.h"
#include <string>
using namespace std;

struct HeapItem { Severity severity; uint64_t id; };

// Binary max heap: highest severity on top, newest first on ties.
class MaxHeap
{
  vector<HeapItem> a;
  static bool lower(const HeapItem& x, const HeapItem& y)
  {
    return x.severity != y.severity ? x.severity < y.severity : x.id < y.id;
  }
public:
  bool empty() const { return a.empty(); }
  void push(HeapItem item)
  {
    a.push_back(item);
    for (size_t i = a.size() - 1; i > 0 && lower(a[(i - 1) / 2], a[i]); i = (i - 1) / 2)
      swap(a[i], a[(i - 1) / 2]);
  }
  HeapItem pop()
  {
    HeapItem top = a.front();
    a.front() = a.back();
    a.pop_back();
    for (size_t i = 0;;)
    {
      size_t best = i, l = 2 * i + 1, r = l + 1;
      if (l < a.size() && lower(a[best], a[l])) best = l;
      if (r < a.size() && lower(a[best], a[r])) best = r;
      if (best == i) return top;
      swap(a[i], a[best]);
      i = best;
    }
  }
};

class AlertManager
{
public:
  using Listener = function<void(const Alert&)>;
  void subscribe(Listener l) { listeners.push_back(move(l)); }
  void raise(AttackType t, Severity s, const CanFrame& f, const string& reason);
  vector<Alert> getTopAlerts(size_t n) const;
  bool acknowledge(uint64_t alertId);
  size_t totalCount() const;
private:
  struct Seen { uint64_t id = 0, lastUs = 0; };
  MaxHeap heap;
  HashTable<string, Seen> dedup;
  vector<Alert> history;           // index = alertID - 1
  vector<Listener> listeners;
  mutable mutex m;
};