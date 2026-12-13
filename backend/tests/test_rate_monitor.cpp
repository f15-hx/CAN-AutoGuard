// Owner: M4 | RateMonitor tests (plain main(), no GoogleTest needed)
#include <cstdio>
#include <cmath>
#include "CanFrame.h"
#include "RateMonitor.h"

static int failures = 0;
#define CHECK(x) do { if (!(x)) { std::puts("FAIL: " #x); ++failures; } } while (0)
#define CLOSE_TO(a, b, eps) (std::fabs((a) - (b)) <= (eps))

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
    { // CalculatesFrameRate
        RateMonitor m;
        m.record(makeFrame(0x100, 0));
        m.record(makeFrame(0x100, 100000));
        m.record(makeFrame(0x100, 200000));
        CHECK(CLOSE_TO(m.getRate(0x100), 3.0, 1e-9));
    }
    { // ReturnsZeroForUnknownId
        RateMonitor m;
        CHECK(CLOSE_TO(m.getRate(0x200), 0.0, 1e-9));
    }
    { // DetectsFlooding
        RateConfig c; c.windowUs = 1000000; c.maxFpsPerId = 2.0;
        RateMonitor m(c);
        m.record(makeFrame(0x100, 0));
        m.record(makeFrame(0x100, 100000));
        m.record(makeFrame(0x100, 200000));
        CHECK(m.isFlooding(0x100));
    }
    { // DetectsPeriodViolation
        RateMonitor m;
        m.setCycleTime(0x100, 100);
        m.record(makeFrame(0x100, 0));
        CHECK(m.isPeriodViolation(makeFrame(0x100, 20000)));
    }
    { // DoesNotFlagNormalPeriod
        RateMonitor m;
        m.setCycleTime(0x100, 100);
        m.record(makeFrame(0x100, 0));
        CHECK(!m.isPeriodViolation(makeFrame(0x100, 100000)));
    }
    { // CalculatesBusLoad (47 + 8*8 = 111 bits)
        RateMonitor m;
        m.record(makeFrame(0x100, 0));
        CHECK(CLOSE_TO(m.getBusLoad(500000), 0.0222, 0.0001));
    }
    { // ReturnsZeroBusLoadForInvalidBitrate
        RateMonitor m;
        m.record(makeFrame(0x100, 0));
        CHECK(CLOSE_TO(m.getBusLoad(0), 0.0, 1e-9));
    }
    { // ResetClearsMeasurements
        RateMonitor m;
        m.record(makeFrame(0x100, 0));
        m.reset();
        CHECK(CLOSE_TO(m.getRate(0x100), 0.0, 1e-9));
        CHECK(CLOSE_TO(m.getBusLoad(), 0.0, 1e-9));
    }
    { // InspectDetectsFlooding
        RateConfig c; c.maxFpsPerId = 1.0;
        RateMonitor m(c);
        m.inspect(makeFrame(0x100, 0));
        DetectionResult r = m.inspect(makeFrame(0x100, 100000));
        CHECK(r.suspicious);
        CHECK(r.type == AttackType::Flooding);
    }
    { // InspectReturnsNoAlertForNormalTraffic
        RateMonitor m;
        CHECK(!m.inspect(makeFrame(0x100, 0)).suspicious);
    }

    if (failures == 0) std::puts("OK");
    return failures ? 1 : 0;
}