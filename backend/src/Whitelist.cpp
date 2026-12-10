 Whitelist checks (unknown ID, wrong DLC) on an AVL tree
#include "Whitelist.h"
#include <algorithm>
#include <sstream>
using namespace std;

void Whitelist::update(Node& n)
{
  n.height = 1 + max(height(n.left), height(n.right));
}

void Whitelist::rotateRight(unique_ptr<Node>& n)
{
  unique_ptr<Node> l = move(n->left);
  n->left = move(l->right);
  update(*n);
  l->right = move(n);
  n = move(l);
  update(*n);
}

void Whitelist::rotateLeft(unique_ptr<Node>& n)
{
  unique_ptr<Node> r = move(n->right);
  n->right = move(r->left);
  update(*n);
  r->left = move(n);
  n = move(r);
  update(*n);
}

void Whitelist::insert(unique_ptr<Node>& n, uint32_t id, const MessageRule& rule)
{
  if (!n) { n = make_unique<Node>(); n->id = id; n->rule = rule; return; }
  if (id == n->id) { n->rule = rule; return; }
  insert(id < n->id ? n->left : n->right, id, rule);
  update(*n);

  int balance = height(n->left) - height(n->right);
  if (balance > 1)
  {
    if (height(n->left->left) < height(n->left->right)) rotateLeft(n->left);    // left-right
    rotateRight(n);
  }
  else if (balance < -1)
  {
    if (height(n->right->right) < height(n->right->left)) rotateRight(n->right);  // right-left
    rotateLeft(n);
  }
}

const Whitelist::Node* Whitelist::search(uint32_t id) const
{
  const Node* p = root.get();
  while (p && p->id != id) p = (id < p->id ? p->left : p->right).get();
  return p;
}

void Whitelist::inOrder(const Node* n, vector<uint32_t>& out)
{
  if (!n) return;
  inOrder(n->left.get(), out);
  out.push_back(n->id);
  inOrder(n->right.get(), out);
}

vector<uint32_t> Whitelist::sortedIds() const
{
  vector<uint32_t> out;
  inOrder(root.get(), out);
  return out;
}

void Whitelist::loadFromDbc(const DbcParser& dbc)
{
  root.reset();
  for (const auto& [id, msg] : dbc.all()) addRule(id, {msg.dlc, msg.cycleTimeMs});
}

bool Whitelist::validateDlc(uint32_t id, uint8_t dlc) const
{
  const Node* n = search(id);
  return n && n->rule.dlc == dlc;
}

DetectionResult Whitelist::inspect(const CanFrame& f)
{
  const Node* n = search(f.id);
  if (n && n->rule.dlc == f.dlc) return {};

  ostringstream os;
  os << "0x" << uppercase << hex << f.id;
  if (!n)
    return {true, AttackType::Fuzzing, 0.9, "unknown_id: " + os.str() + " is not in the whitelist"};
  return {true, AttackType::Fuzzing, 0.8, "invalid_dlc: " + os.str() + " has the wrong DLC"};
}
