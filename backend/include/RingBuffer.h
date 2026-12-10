// DSA containers shared by the backend: circular queue, linked-list queue, chained hash table
#pragma once

#include <cstddef>
#include <functional>
#include <mutex>
#include <vector>
using namespace std;

// Circular queue (fixed array, head wraps around). All operations O(1).
template<typename T>
class RingBuffer
{
  vector<T> buffer;
  size_t head = 0, count = 0, dropped = 0;
  mutable mutex m;
public:
  explicit RingBuffer(size_t capacity) : buffer(capacity) {}
  bool push(const T& item)
  {
    lock_guard<mutex> lock(m);
    if (count == buffer.size()) { ++dropped; return false; }
    buffer[(head + count) % buffer.size()] = item;
    ++count;
    return true;
  }
  bool pop(T& out)
  {
    lock_guard<mutex> lock(m);
    if (count == 0) return false;
    out = move(buffer[head]);
    head = (head + 1) % buffer.size();
    --count;
    return true;
  }
  bool isEmpty() const { lock_guard<mutex> lock(m); return count == 0; }
  bool isFull() const { lock_guard<mutex> lock(m); return count == buffer.size(); }
  size_t size() const { lock_guard<mutex> lock(m); return count; }
  size_t Dropped() const { lock_guard<mutex> lock(m); return dropped; }
};

// Singly linked list queue: add at tail, remove at head, both O(1).
template<typename T>
class LinkedQueue
{
  struct Node { T value; Node* next; };
  Node* head = nullptr;
  Node* tail = nullptr;
  size_t n = 0;
public:
  LinkedQueue() = default;
  LinkedQueue(const LinkedQueue&) = delete;
  LinkedQueue& operator=(const LinkedQueue&) = delete;
  ~LinkedQueue() { clear(); }
  void enqueue(const T& v)
  {
    Node* node = new Node{v, nullptr};
    if (tail) tail->next = node; else head = node;
    tail = node;
    ++n;
  }
  void dequeue()
  {
    if (!head) return;
    Node* old = head;
    head = head->next;
    if (!head) tail = nullptr;
    delete old;
    --n;
  }
  void clear() { while (head) dequeue(); }
  bool empty() const { return n == 0; }
  size_t size() const { return n; }
  const T& front() const { return head->value; }
  const T& back() const { return tail->value; }
  template<typename P> bool any(P match) const
  {
    for (Node* p = head; p; p = p->next)
      if (match(p->value)) return true;
    return false;
  }
};

// Hash table with separate chaining (each bucket is a linked list). Average O(1).
template<typename K, typename V>
class HashTable
{
  struct Node { K key; V value{}; Node* next = nullptr; };
  vector<Node*> buckets = vector<Node*>(257, nullptr);
  size_t slot(const K& key) const { return hash<K>{}(key) % buckets.size(); }
public:
  HashTable() = default;
  HashTable(const HashTable&) = delete;
  HashTable& operator=(const HashTable&) = delete;
  ~HashTable() { clear(); }
  V* find(const K& key) const
  {
    for (Node* p = buckets[slot(key)]; p; p = p->next)
      if (p->key == key) return &p->value;
    return nullptr;
  }
  V& operator[](const K& key)
  {
    if (V* v = find(key)) return *v;
    Node* node = new Node;
    node->key = key;
    node->next = buckets[slot(key)];
    buckets[slot(key)] = node;
    return node->value;
  }
  void clear()
  {
    for (Node*& head : buckets)
      while (head) { Node* next = head->next; delete head; head = next; }
  }
};