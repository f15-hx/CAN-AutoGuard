//Frame structure | Holds one CAN frame that every file uses
#pragma once

#include <iostream>
#include <array>
#include <string>
#include <cstdint>
using namespace std;

struct CanFrame
{
  uint32_t id = 0;
  uint8_t dlc = 0;
  array<uint8_t, 8> data{};
  uint64_t timestampUs = 0;
  bool isExtended = false; 
  string channel = "can0";

  string toString() const;
  uint64_t getSignalRaw(int startBit, int length, bool littleEndian=true) const;
};