// Owner: M1
// Build and run from the repo root (one line):
//   g++ -std=c++17 -Ibackend/include backend/src/CanFrame.cpp backend/src/DbcParser.cpp backend/src/SignalValidator.cpp backend/tests/test_signal_validator.cpp -o test_sv
//   ./test_sv .
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <sstream>
#include <string>
#include <vector>
#include "SignalValidator.h"

// ---- minimal test helpers (no external framework) ----
static int g_run = 0, g_fail = 0;
#define CHECK(c) do { ++g_run; if (!(c)) { ++g_fail; std::printf("  FAIL %s:%d  %s\n", __FILE__, __LINE__, #c); } } while (0)
#define TEST_REPORT(name) do { std::printf("%s: %d checks, %d failed\n", name, g_run, g_fail); return g_fail ? 1 : 0; } while (0)

// Reads either log format:
//   team wire format : timestampUs,0xID,dlc,HEXBYTES        e.g. 1310,0x200,4,70170000
//   BusMaster format : HH:MM:SS:mmmt Rx 1 0xID s DLC bytes   e.g. 12:00:00:0006 Rx 1 0x200 s 4 70 17 00 00
static std::vector<CanFrame> loadLog(const std::string& path) {
    std::vector<CanFrame> out;
    std::ifstream in(path);
    std::string line;
    while (std::getline(in, line)) {
        if (line.empty() || line[0] == '*') continue;
        CanFrame f;
        if (line.find(',') != std::string::npos) {                   // team wire format
            unsigned long long ts; unsigned id, dlc; char hex[40] = {0};
            if (std::sscanf(line.c_str(), "%llu,0x%x,%u,%39s", &ts, &id, &dlc, hex) < 3) continue;
            f.timestampUs = ts; f.id = id; f.dlc = (uint8_t)dlc;
            for (int i = 0; i < 8 && hex[2 * i] && hex[2 * i + 1]; ++i) {
                char two[3] = {hex[2 * i], hex[2 * i + 1], 0};
                f.data[i] = (uint8_t)std::strtoul(two, nullptr, 16);
            }
            out.push_back(f);
            continue;
        }
        unsigned h, m, s, frac, ch, id, dlc; char dir[3], typ; int pos = 0;       // BusMaster format
        int n = std::sscanf(line.c_str(), "%u:%u:%u:%u %2s %u 0x%x %c %u%n",
                            &h, &m, &s, &frac, dir, &ch, &id, &typ, &dlc, &pos);
        if (n != 9) continue;                                        // not a frame line
        f.timestampUs = (((uint64_t)h * 60 + m) * 60 + s) * 1000000ULL + (uint64_t)frac * 100;
        f.id = id; f.dlc = (uint8_t)dlc; f.isExtended = (typ == 'x');
        std::istringstream rest(line.substr(pos));
        unsigned b; int i = 0;
        while (i < 8 && (rest >> std::hex >> b)) f.data[i++] = (uint8_t)b;
        out.push_back(f);
    }
    return out;
}

static CanFrame makeFrame(uint32_t id, std::vector<uint8_t> bytes) {
    CanFrame f; f.id = id; f.dlc = (uint8_t)bytes.size();
    for (size_t i = 0; i < bytes.size() && i < 8; ++i) f.data[i] = bytes[i];
    return f;
}

static int countSuspicious(const std::vector<CanFrame>& frames, const DbcParser& dbc) {
    SignalValidator sv(dbc);
    int n = 0;
    for (const auto& f : frames) if (sv.inspect(f).suspicious) ++n;
    return n;
}

int main(int argc, char** argv) {
    std::string root = argc > 1 ? argv[1] : ".";
    DbcParser dbc;
    CHECK(dbc.load(root + "/busmaster/dbc/vehicle.dbc"));

    // --- unit checks -------------------------------------------------------
    {
        SignalValidator sv(dbc);
        CHECK(sv.name() == "SignalValidator");
        CHECK(!sv.inspect(makeFrame(0x200, {0x70, 0x17, 0, 0})).suspicious);       // 60 km/h normal
        CHECK(!sv.inspect(makeFrame(0x200, {0x7A, 0x17, 1, 0})).suspicious);       // 60.1 km/h, tiny change

        DetectionResult r = sv.inspect(makeFrame(0x200, {0x9C, 0x63, 2, 0}));      // 253.40 km/h
        CHECK(r.suspicious && r.type == AttackType::Spoofing);                      // out of range
        CHECK(r.score > 0.8);
    }
    {   // in-range spoof is caught by rate-of-change
        SignalValidator sv(dbc);
        sv.inspect(makeFrame(0x200, {0x70, 0x17, 0, 0}));                           // 60 km/h
        DetectionResult r = sv.inspect(makeFrame(0x200, {0x20, 0x4E, 1, 0}));       // 200 km/h
        CHECK(r.suspicious);
        CHECK(r.reason.find("jumped") != std::string::npos);
    }
    {   // injected frame between real ones: only the injected frame is flagged, and alert text follows "rule: text"
        SignalValidator sv(dbc);
        CHECK(!sv.inspect(makeFrame(0x200, {0x70, 0x17, 0, 0})).suspicious);       // real 60.0
        DetectionResult spoof = sv.inspect(makeFrame(0x200, {0x20, 0x4E, 1, 0}));  // fake 200
        CHECK(spoof.suspicious && spoof.reason.rfind("signal_rate_of_change: ", 0) == 0);
        CHECK(!sv.inspect(makeFrame(0x200, {0x7A, 0x17, 2, 0})).suspicious);       // real 60.1 again: not flagged
        DetectionResult big = sv.inspect(makeFrame(0x200, {0x9C, 0x63, 3, 0}));    // fake 253.4
        CHECK(big.suspicious && big.reason.rfind("signal_range: ", 0) == 0);
    }
    {   // a level that persists is accepted after kResyncAfter frames (real change, not an injection)
        SignalValidator sv(dbc);
        sv.inspect(makeFrame(0x200, {0x70, 0x17, 0, 0}));                          // 60
        int flagged = 0;
        for (int i = 0; i < 12; ++i) flagged += sv.inspect(makeFrame(0x200, {0x20, 0x4E, (uint8_t)(i & 15), 0})).suspicious;
        CHECK(flagged == 8);                                                        // 8 alerts, then 200 is the new normal
    }
    {   // first frame has no history -> no rate-of-change alert
        SignalValidator sv(dbc);
        CHECK(!sv.inspect(makeFrame(0x200, {0x20, 0x4E, 0, 0})).suspicious);        // 200 km/h, in range
    }
    {   // unknown ID and wrong DLC are not this detector's job
        SignalValidator sv(dbc);
        CHECK(!sv.inspect(makeFrame(0x555, {1, 2, 3})).suspicious);
        CHECK(!sv.inspect(makeFrame(0x200, {0x70})).suspicious);
    }
    {   // cross-signal: moving but RPM ~0
        SignalValidator sv(dbc);
        sv.inspect(makeFrame(0x200, {0x70, 0x17, 0, 0}));                           // 60 km/h
        DetectionResult r = sv.inspect(makeFrame(0x100, {0x00, 0x00, 130, 100, 0}));// 0 rpm
        CHECK(r.suspicious && r.reason.find("RPM") != std::string::npos);
    }
    {   // cross-signal: brake pressed with zero pressure
        SignalValidator sv(dbc);
        DetectionResult r = sv.inspect(makeFrame(0x300, {1, 0, 0}));
        CHECK(r.suspicious && r.reason.find("pressure") != std::string::npos);
    }
    {   // brake ramp is normal; sudden pressure jump is not
        SignalValidator sv(dbc);
        CHECK(!sv.inspect(makeFrame(0x300, {1, 8, 0})).suspicious);                 // 4 %
        CHECK(!sv.inspect(makeFrame(0x300, {1, 16, 1})).suspicious);                // 8 %
        CHECK(sv.inspect(makeFrame(0x300, {1, 200, 2})).suspicious);                // 100 %
    }
    {   // tunable threshold + reset
        SignalValidator sv(dbc);
        sv.setMaxDelta("Speed", 200.0);
        sv.inspect(makeFrame(0x200, {0x70, 0x17, 0, 0}));
        CHECK(!sv.inspect(makeFrame(0x200, {0x20, 0x4E, 1, 0})).suspicious);        // +140, limit now 200
        sv.setMaxDelta("Speed", 5.0);
        sv.reset();                                                                  // history cleared
        sv.inspect(makeFrame(0x200, {0x70, 0x17, 0, 0}));
        CHECK(sv.inspect(makeFrame(0x200, {0x20, 0x4E, 1, 0})).suspicious);         // +140, limit 5
    }

    // --- end-to-end on the sample logs ------------------------------------
    auto normal = loadLog(root + "/busmaster/logs/normal_traffic.log");
    auto spoof  = loadLog(root + "/busmaster/logs/attack_spoof.log");
    CHECK(normal.size() > 100);                      // log exists and parsed
    CHECK(countSuspicious(normal, dbc) == 0);        // no false positives on baseline
    CHECK(countSuspicious(spoof, dbc) >= 200);       // spoofed frames detected

    TEST_REPORT("test_signal_validator");
}