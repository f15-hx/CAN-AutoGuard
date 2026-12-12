
// Owner: M3 | Main backend application
#include <utility>
#include <atomic>
#include <chrono>
#include <csignal>
#include <iostream>
#include <memory>
#include <thread>

#include "AlertManager.h"
#include "AttackController.h"
#include "Config.h"
#include "DbcParser.h"
#include "DetectionEngine.h"
#include "LogFileSource.h"
#include "Logger.h"
#include "RateMonitor.h"
#include "ReplayDetector.h"
#include "Server.h"
#include "SignalValidator.h"
#include "UdpSource.h"
#include "Whitelist.h"

using namespace std;

static atomic<bool> running{true};

static void handleShutdown(int)
{
    running = false;
}

int main()
{
    signal(SIGINT, handleShutdown);
    signal(SIGTERM, handleShutdown);

    cout << "=================================\n";
    cout << "       CAN GUARD BACKEND\n";
    cout << "=================================\n";

    // 1. Load configuration
    Config config = Config::load("backend/config/config.json");

    // 2. Load DBC database
    DbcParser dbc;

    if (!dbc.load("busmaster/dbc/vehicle.dbc"))
    {
        cerr << "ERROR: Could not load vehicle.dbc\n";
        return 1;
    }

    cout << "DBC loaded: " << dbc.all().size()
         << " messages\n";

    // 3. Initialize alert manager and detection engine
    AlertManager alerts;
    DetectionEngine engine(alerts);

    engine.setBlockThreshold(config.blockThreshold);

    if (config.ipsMode)
        engine.setMode(Mode::IPS);
    else
        engine.setMode(Mode::IDS);

    // 4. Initialize detectors
    Whitelist whitelist;
    whitelist.loadFromDbc(dbc);

    RateConfig rateConfig;
    rateConfig.maxFpsPerId = config.maxFpsPerId;
    rateConfig.periodTolerance = config.periodTolerance;

    auto rateMonitor =
        make_shared<RateMonitor>(rateConfig);

    auto replayDetector =
        make_shared<ReplayDetector>(config.replayWindowUs);

    auto signalValidator =
        make_shared<SignalValidator>(dbc);

    auto whitelistDetector =
make_shared<Whitelist>(std::move(whitelist));

    // 5. Register detectors
    engine.registerDetector(whitelistDetector);
    engine.registerDetector(signalValidator);
    engine.registerDetector(rateMonitor);
    engine.registerDetector(replayDetector);

    cout << "Detection modules registered\n";

    // 6. Initialize logger
    Logger logger(config.logDir);

    // 7. Initialize attack controller
    AttackController attack(
        "busmaster/attack_commands/command.txt"
    );

    // 8. Start HTTP server
    Server server(engine, alerts, config.serverPort);

    if (!server.start())
    {
        cerr << "ERROR: HTTP server could not start\n";
        return 1;
    }

    cout << "HTTP server started on port "
         << config.serverPort << "\n";

    // 9. Initialize CAN frame source
    unique_ptr<FrameSource> source;

    if (config.inputMode == "udp")
    {
        source = make_unique<UdpSource>(config.udpPort);
        cout << "Input mode: UDP\n";
    }
    else
    {
        if (config.logFilePath.empty())
        {
            cerr << "ERROR: No log file configured\n";
            server.stop();
            return 1;
        }

        source = make_unique<LogFileSource>(
            config.logFilePath,
            false,
            1.0
        );

        cout << "Input mode: Log replay\n";
    }

    // 10. Process every received CAN frame
    source->onFrame([&](const CanFrame& frame)
    {
        bool allowed = engine.processFrame(frame);

        string status = allowed ? "ok" : "blocked";

        logger.logFrame(frame, status);

        cout << "CAN ID: 0x"
             << hex << uppercase << frame.id
             << dec
             << " | DLC: " << int(frame.dlc)
             << " | " << status << "\n";
    });

    // 11. Start input source
    if (!source->start())
    {
        cerr << "ERROR: Could not start CAN input source\n";
        server.stop();
        return 1;
    }

    cout << "CAN Guard is running.\n";
    cout << "Press CTRL+C to stop.\n";

    // 12. Keep application alive
    while (running)
    {
        this_thread::sleep_for(
            chrono::milliseconds(200)
        );
    }

    // 13. Clean shutdown
    cout << "\nStopping CAN Guard...\n";

    source->stop();
    attack.stop();
    server.stop();

    cout << "CAN Guard stopped successfully.\n";

    return 0;
}
