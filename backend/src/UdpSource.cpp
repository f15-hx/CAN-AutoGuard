// Owner: M3 | UDP input
// Owner: M3 | UDP input (live mode, frames forwarded by BusMaster ForwarderNode)
// Packet = 20 bytes, little-endian:
//  [0..3] tick ms  [4..7] CAN id  [8] dlc  [9] flags (bit0 extended, bit1 RTR)  [10..11] reserved  [12..19] data
#include "UdpSource.h"
#include <chrono>
#include <cstring>

#ifdef _WIN32
  #include <winsock2.h>
  #include <ws2tcpip.h>
  static void closeSock(intptr_t s) { closesocket(static_cast<SOCKET>(s)); }
#else
  #include <arpa/inet.h>
  #include <netinet/in.h>
  #include <sys/socket.h>
  #include <sys/time.h>
  #include <unistd.h>
  static void closeSock(intptr_t s) { close(static_cast<int>(s)); }
#endif
using namespace std;

bool UdpSource::start()
{
  if (running) return true;
  if (worker.joinable()) worker.join();

#ifdef _WIN32
  WSADATA wsa;
  if (WSAStartup(MAKEWORD(2, 2), &wsa) != 0) return false;
#endif
  intptr_t s = static_cast<intptr_t>(socket(AF_INET, SOCK_DGRAM, IPPROTO_UDP));
  if (s < 0)
  {
#ifdef _WIN32
    WSACleanup();
#endif
    return false;
  }

  int yes = 1;
  setsockopt(static_cast<decltype(socket(0, 0, 0))>(s), SOL_SOCKET, SO_REUSEADDR, reinterpret_cast<const char*>(&yes), sizeof(yes));
  // 200 ms receive timeout so stop() never hangs on a quiet bus
#ifdef _WIN32
  DWORD tv = 200;
  setsockopt(static_cast<SOCKET>(s), SOL_SOCKET, SO_RCVTIMEO, reinterpret_cast<const char*>(&tv), sizeof(tv));
#else
  timeval tv{0, 200000};
  setsockopt(static_cast<int>(s), SOL_SOCKET, SO_RCVTIMEO, &tv, sizeof(tv));
#endif

  sockaddr_in addr{};
  addr.sin_family = AF_INET;
  addr.sin_addr.s_addr = htonl(INADDR_ANY);
  addr.sin_port = htons(port);
  if (::bind(static_cast<decltype(socket(0, 0, 0))>(s), reinterpret_cast<sockaddr*>(&addr), sizeof(addr)) != 0)
  {
    closeSock(s);
#ifdef _WIN32
    WSACleanup();
#endif
    return false;
  }

  sock = s;
  running = true;
  worker = thread(&UdpSource::run, this);
  return true;
}

void UdpSource::stop()
{
  running = false;
  if (worker.joinable()) worker.join();
  if (sock >= 0)
  {
    closeSock(sock);
    sock = -1;
#ifdef _WIN32
    WSACleanup();
#endif
  }
}

void UdpSource::run()
{
  using clk = chrono::steady_clock;
  const auto t0 = clk::now();
  unsigned char b[64];

  while (running)
  {
    int n = static_cast<int>(recvfrom(static_cast<decltype(socket(0, 0, 0))>(sock), reinterpret_cast<char*>(b), sizeof(b), 0, nullptr, nullptr));
    if (n < 20) continue;                      // timeout, error or runt packet

    CanFrame f;
    f.id = b[4] | (uint32_t(b[5]) << 8) | (uint32_t(b[6]) << 16) | (uint32_t(b[7]) << 24);
    f.dlc = b[8] > 8 ? 8 : b[8];
    f.isExtended = (b[9] & 1) != 0;
    memcpy(f.data.data(), b + 12, 8);
    // BusMaster's tick (GetTickCount) only has ~15 ms resolution, too coarse for 10 ms cycle checks,
    // so timestamp on arrival instead: microseconds since this source started.
    f.timestampUs = static_cast<uint64_t>(chrono::duration_cast<chrono::microseconds>(clk::now() - t0).count());
    if (callback) callback(f);
  }
}

