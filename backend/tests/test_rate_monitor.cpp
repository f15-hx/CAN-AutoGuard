// Owner: M2 | RateMonitor tests
// Same checks as the old gtest version, rewritten without gtest so that CMake builds and runs
// it like the other tests (the old file had no main() and was silently skipped).
#include <cmath>
#include <cstdio>

#include "CanFrame.h"
#include "RateMonitor.h"

static int g_run = 0, g_fail = 0;
#define CHECK(c) do { ++g_run; if (!(c)) { ++g_fail; std::printf("  FAIL line %d: %s\n", __LINE__, #c); } } while (0)
#define CHECK_NEAR(a, b, eps) CHECK(std::fabs((a) - (b)) <= (eps))

static CanFrame makeFrame(uint32_t id, uint64_t timestamp)
{
    CanFrame f{};
    f.id = id;
    f.dlc = 8;
    f.timestampUs = timestamp;
    return f;
}

int main()
{
    {   // CalculatesFrameRate
        RateMonitor monitor;
        monitor.record(makeFrame(0x100, 0));
        monitor.record(makeFrame(0x100, 100000));
        monitor.record(makeFrame(0x100, 200000));
        CHECK_NEAR(monitor.getRate(0x100), 3.0, 1e-9);
    }
    {   // ReturnsZeroForUnknownId
        RateMonitor monitor;
        CHECK_NEAR(monitor.getRate(0x200), 0.0, 1e-9);
    }
    {   // DetectsFlooding
        RateConfig config;
        config.windowUs = 1000000;
        config.maxFpsPerId = 2.0;
        RateMonitor floodingMonitor(config);
        floodingMonitor.record(makeFrame(0x100, 0));
        floodingMonitor.record(makeFrame(0x100, 100000));
        floodingMonitor.record(makeFrame(0x100, 200000));
        CHECK(floodingMonitor.isFlooding(0x100));
    }
    {   // DetectsPeriodViolation
        RateMonitor periodMonitor;
        periodMonitor.setCycleTime(0x100, 100);
        periodMonitor.record(makeFrame(0x100, 0));
        CHECK(periodMonitor.isPeriodViolation(makeFrame(0x100, 20000)));
    }
    {   // DoesNotFlagNormalPeriod
        RateMonitor periodMonitor;
        periodMonitor.setCycleTime(0x100, 100);
        periodMonitor.record(makeFrame(0x100, 0));
        CHECK(!periodMonitor.isPeriodViolation(makeFrame(0x100, 100000)));
    }
    {   // CalculatesBusLoad: one frame = 47 + 8*8 = 111 bits
        RateMonitor monitor;
        monitor.record(makeFrame(0x100, 0));
        CHECK_NEAR(monitor.getBusLoad(500000), 0.0222, 0.0001);
    }
    {   // ReturnsZeroBusLoadForInvalidBitrate
        RateMonitor monitor;
        monitor.record(makeFrame(0x100, 0));
        CHECK_NEAR(monitor.getBusLoad(0), 0.0, 1e-9);
    }
    {   // ResetClearsMeasurements
        RateMonitor monitor;
        monitor.record(makeFrame(0x100, 0));
        monitor.reset();
        CHECK_NEAR(monitor.getRate(0x100), 0.0, 1e-9);
        CHECK_NEAR(monitor.getBusLoad(), 0.0, 1e-9);
    }
    {   // InspectDetectsFlooding
        RateConfig config;
        config.maxFpsPerId = 1.0;
        RateMonitor floodingMonitor(config);
        floodingMonitor.inspect(makeFrame(0x100, 0));
        DetectionResult result = floodingMonitor.inspect(makeFrame(0x100, 100000));
        CHECK(result.suspicious);
        CHECK(result.type == AttackType::Flooding);
    }
    {   // InspectReturnsNoAlertForNormalTraffic
        RateMonitor monitor;
        CHECK(!monitor.inspect(makeFrame(0x100, 0)).suspicious);
    }
    {   // Real traffic rhythm from vehicle.dbc: 0x200 every 20 ms is normal, a burst is not
        RateMonitor monitor;
        monitor.setCycleTime(0x200, 20);
        for (int i = 0; i < 50; ++i)
            CHECK(!monitor.inspect(makeFrame(0x200, 20000ULL * i)).suspicious);
        DetectionResult burst = monitor.inspect(makeFrame(0x200, 20000ULL * 49 + 2000));   // 2 ms after the last frame
        CHECK(burst.suspicious && burst.type == AttackType::Spoofing);
    }

    std::printf("test_rate_monitor: %d checks, %d failed\n", g_run, g_fail);
    return g_fail ? 1 : 0;
}
