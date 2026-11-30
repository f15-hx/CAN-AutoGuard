#include "DbcParser.h" 
using namespace std;

const unordered_map<uint32_t, MessageDef>& DbcParser ::  all() const 
{ 
  return messages; 
}