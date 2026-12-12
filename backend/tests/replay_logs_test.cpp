#include <cstdio>
#include <fstream>
#include <string>
#include <mutex>
#include <condition_variable>
#include <filesystem>

#include "AlertManager.h"
#include "DetectionEngine.h"
#include "LogFileSource.h"
#include "ReplayDetector.h"

#define CHECK(x) do { \
    if (!(x)) { \
        std::puts("FAIL: " #x); \
        return 1; \
    } \
} while (0)

int main()
{
    namespace fs = std::filesystem;

    const fs::path logPath =
        fs::temp_directory_path() / "can_replay_test.log";

    // Create normal traffic followed by an old replayed frame.
    {
        std::ofstream log(logPath);
        CHECK(log.is_open());

        for (int i = 0; i < 20; ++i)
        {
            char counter[3];
            std::snprintf(counter, sizeof(counter), "%02X", i & 15);

            log << i * 20000
                << ",0x200,8,0000"
                << counter
                << "0000000000\n";
        }

        // Old counter value is replayed.
        log << "400000,0x200,8,00000A0000000000\n";
    }

    AlertManager alerts;
    DetectionEngine engine(alerts);

    engine.registerDetector(
        std::make_shared<ReplayDetector>()
    );

    LogFileSource source(logPath.string(), false, 0.0);

    std::mutex m;
    std::condition_variable cv;
    int framesReceived = 0;

    source.onFrame([&](const CanFrame& frame)
    {
        engine.processFrame(frame);

        {
            std::lock_guard<std::mutex> lock(m);
            ++framesReceived;
        }
        cv.notify_one();
    });

    CHECK(source.start());

    {
        std::unique_lock<std::mutex> lock(m);
        bool completed = cv.wait_for(
            lock,
            std::chrono::seconds(3),
            [&]() { return framesReceived == 21; }
        );

        source.stop();
        CHECK(completed);
    }

    const EngineStats stats = engine.stats();

    CHECK(stats.framesProcessed == 21);
    CHECK(stats.alerts >= 1);

    std::puts("Replay log integration test: OK");

    fs::remove(logPath);
    return 0;
}
