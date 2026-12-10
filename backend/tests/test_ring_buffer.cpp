#include <cstdio>
#include "RingBuffer.h"
#define CHECK(x) if (!(x)) { puts("FAIL: " #x); return 1; }
int main()
{
  RingBuffer<int> r(2); int v = 0;
  CHECK(r.push(1) && r.push(2) && !r.push(3));
  CHECK(r.pop(v) && v == 1 && r.push(3));
  LinkedQueue<int> q; q.enqueue(1); q.enqueue(2); q.dequeue();
  CHECK(q.size() == 1 && q.front() == 2);
  HashTable<int, int> h; h[1] = 10; h[258] = 20;   // same bucket
  CHECK(*h.find(1) == 10 && *h.find(258) == 20 && !h.find(5));
  puts("OK");
}
