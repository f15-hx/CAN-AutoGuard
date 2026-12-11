
#include <gtest/gtest.h>

#include "CanFrame.h"
#include "RateMonitor.h"

class RateMonitorTest : public ::testing::Test
{
protected:
    RateMonitor monitor;

    CanFrame makeFrame(uint32_t id, uint64_t timestamp)
    {
        CanFrame f{};
        f.id = id;
        f.dlc = 8;
        f.timestampUs = timestamp;
        return f;
    }
};

TEST_F(RateMonitorTest, CalculatesFrameRate)
{
    monitor.record(makeFrame(0x100, 0));
    monitor.record(makeFrame(0x100, 100000));
    monitor.record(makeFrame(0x100, 200000));

    EXPECT_DOUBLE_EQ(monitor.getRate(0x100), 3.0);
}

TEST_F(RateMonitorTest, ReturnsZeroForUnknownId)
{
    EXPECT_DOUBLE_EQ(monitor.getRate(0x200), 0.0);
}

TEST_F(RateMonitorTest, DetectsFlooding)
{
    RateConfig config;
    config.windowUs = 1000000;
    config.maxFpsPerId = 2.0;

    RateMonitor floodingMonitor(config);

    floodingMonitor.record(makeFrame(0x100, 0));
    floodingMonitor.record(makeFrame(0x100, 100000));
    floodingMonitor.record(makeFrame(0x100, 200000));

    EXPECT_TRUE(floodingMonitor.isFlooding(0x100));
}

TEST_F(RateMonitorTest, DetectsPeriodViolation)
{
    RateMonitor periodMonitor;
    periodMonitor.setCycleTime(0x100, 100);

    periodMonitor.record(makeFrame(0x100, 0));

    CanFrame earlyFrame = makeFrame(0x100, 20000);
    EXPECT_TRUE(periodMonitor.isPeriodViolation(earlyFrame));
}

TEST_F(RateMonitorTest, DoesNotFlagNormalPeriod)
{
    RateMonitor periodMonitor;
    periodMonitor.setCycleTime(0x100, 100);

    periodMonitor.record(makeFrame(0x100, 0));

    CanFrame normalFrame = makeFrame(0x100, 100000);
    EXPECT_FALSE(periodMonitor.isPeriodViolation(normalFrame));
}

TEST_F(RateMonitorTest, CalculatesBusLoad)
{
    monitor.record(makeFrame(0x100, 0));

    // One frame contributes 47 + 8*8 = 111 estimated bits.
    EXPECT_NEAR(monitor.getBusLoad(500000), 0.0222, 0.0001);
}

TEST_F(RateMonitorTest, ReturnsZeroBusLoadForInvalidBitrate)
{
    monitor.record(makeFrame(0x100, 0));

    EXPECT_DOUBLE_EQ(monitor.getBusLoad(0), 0.0);
}

TEST_F(RateMonitorTest, ResetClearsMeasurements)
{
    monitor.record(makeFrame(0x100, 0));
    monitor.reset();

    EXPECT_DOUBLE_EQ(monitor.getRate(0x100), 0.0);
    EXPECT_DOUBLE_EQ(monitor.getBusLoad(), 0.0);
}

TEST_F(RateMonitorTest, InspectDetectsFlooding)
{
    RateConfig config;
    config.maxFpsPerId = 1.0;

    RateMonitor floodingMonitor(config);

    floodingMonitor.inspect(makeFrame(0x100, 0));
    DetectionResult result =
        floodingMonitor.inspect(makeFrame(0x100, 100000));

    EXPECT_TRUE(result.suspicious);
    EXPECT_EQ(result.type, AttackType::Flooding);
}

TEST_F(RateMonitorTest, InspectReturnsNoAlertForNormalTraffic)
{
    DetectionResult result =
        monitor.inspect(makeFrame(0x100, 0));

    EXPECT_FALSE(result.suspicious);
}

