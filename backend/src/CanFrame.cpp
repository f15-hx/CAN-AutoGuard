//abhi banaya hai 
// Owner: M3 | CanFrame helpers (toString, signal bit extraction)
#include "CanFrame.h"
#include <iomanip>
#include <sstream>
using namespace std;

string CanFrame::toString() const
{
  ostringstream os;
  os << "[" << timestampUs << "us] " << channel << " 0x"
     << uppercase << hex << id << dec << " [" << int(dlc) << "] ";
  for (int i = 0; i < dlc && i < 8; ++i)
  {
    os << uppercase << hex << setw(2) << setfill('0') << int(data[i]) << dec;
    if (i + 1 < dlc && i + 1 < 8) os << ' ';
  }
  return os.str();
}

// Same bit numbering as a DBC file: bit n lives in byte n/8, at position n%8 (0 = least significant).
// littleEndian (Intel, "@1"): startBit is the LEAST significant bit of the signal.
// bigEndian (Motorola, "@0"):  startBit is the MOST significant bit of the signal.
uint64_t CanFrame::getSignalRaw(int startBit, int length, bool littleEndian) const
{
  if (length <= 0 || length > 64 || startBit < 0) return 0;
  uint64_t value = 0;

  if (littleEndian)
  {
    for (int i = 0; i < length; ++i)
    {
      int pos = startBit + i;
      int byteIdx = pos / 8, bitIdx = pos % 8;
      if (byteIdx >= 8) break;
      uint64_t bit = (data[byteIdx] >> bitIdx) & 1u;
      value |= bit << i;
    }
  }
  else
  {
    int byteIdx = startBit / 8, bitIdx = startBit % 8;
    for (int i = 0; i < length; ++i)
    {
      if (byteIdx >= 8) break;
      uint64_t bit = (data[byteIdx] >> bitIdx) & 1u;
      value = (value << 1) | bit;
      if (bitIdx == 0) { bitIdx = 7; ++byteIdx; }
      else --bitIdx;
    }
  }
  return value;
}
