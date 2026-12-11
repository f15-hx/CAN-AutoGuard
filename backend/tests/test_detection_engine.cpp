
// Owner: M3

#include <cstdio>
#include "DetectionEngine.h"

#define CHECK(x) do { if (!(x)) { puts("FAIL: " #x); return 1; } } while (0)

int main()
{
    AlertManager alerts;
    DetectionEngine engine(alerts);

    CanFrame frame;
    frame.id = 0x200;
    frame.dlc = 4;
    frame.timestampUs = 1000;

    CHECK(engine.mode() == Mode::IDS);

    engine.setMode(Mode::IPS);
    CHECK(engine.mode() == Mode::IPS);

    engine.setBlockThreshold(0.8);

    engine.processFrame(frame);

    EngineStats stats = engine.stats();
    CHECK(stats.framesProcessed == 1);

    puts("Detection Engine tests passed");
    return 0;
}

