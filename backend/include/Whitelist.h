#pragma once

#include <cstdint>
#include <memory>
#include <vector>
#include "DbcParser.h"
#include "IDetector.h"
using namespace std;

struct MessageRule
{
  uint8_t dlc = 8;
  int cycleTimeMs = 0;
};

// Rules are stored in an AVL tree (self-balancing BST) keyed by CAN ID: O(log n).
class Whitelist : public IDetector
{
  struct Node
  {
    uint32_t id;
    MessageRule rule;
    int height = 1;
    unique_ptr<Node> left, right;
  };
  unique_ptr<Node> root;
  static int height(const unique_ptr<Node>& n) { return n ? n->height : 0; }
  static void update(Node& n);
  static void rotateLeft(unique_ptr<Node>& n);
  static void rotateRight(unique_ptr<Node>& n);
  static void insert(unique_ptr<Node>& n, uint32_t id, const MessageRule& rule);
  static void inOrder(const Node* n, vector<uint32_t>& out);
  const Node* search(uint32_t id) const;
public:
  void loadFromDbc(const DbcParser& dbc);
  void addRule(uint32_t id, const MessageRule& rule) { insert(root, id, rule); }
  bool isKnownId(uint32_t id) const { return search(id) != nullptr; }
  bool validateDlc(uint32_t id, uint8_t dlc) const;
  vector<uint32_t> sortedIds() const;
  int treeHeight() const { return height(root); }
  string name() const override { return "Whitelist"; }
  DetectionResult inspect(const CanFrame& f) override;
  void reset() override {}
};
