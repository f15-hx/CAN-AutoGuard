// Owner: M3 | Main backend application
// Wires every module together:  source (UDP / log) -> engine -> alerts -> HTTP routes -> dashboard
//
// Run from the repository root:   build/canguard        (needs backend/config/config.json)
#include <utility>

#include "Routes.h"   // must stay first: it sets up httplib / Windows headers in the right order
#include "Server.h"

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

    // 1. Configuration (missing file or keys fall back to the defaults in Config.h)
    Config config = Config::load("backend/config/config.json");

    // 2. DBC database
    DbcParser dbc;
    if (!dbc.load(config.dbcPath))
    {
        cerr << "ERROR: Could not load DBC file: " << config.dbcPath
             << "  (run from the repository root)\n";
        return 1;
    }
    cout << "DBC loaded: " << dbc.all().size() << " messages\n";

    // 3. Alert manager and detection engine
    AlertManager alerts;
    DetectionEngine engine(alerts);
    engine.setBlockThreshold(config.blockThreshold);
    engine.setMode(config.ipsMode ? Mode::IPS : Mode::IDS);

    // 4. Detectors
    auto whitelist = make_shared<Whitelist>();
    whitelist->loadFromDbc(dbc);

    RateConfig rateConfig;
    rateConfig.maxFpsPerId = config.maxFpsPerId;
    rateConfig.periodTolerance = config.periodTolerance;
    auto rateMonitor = make_shared<RateMonitor>(rateConfig);
    for (const auto& entry : dbc.all())                       // cycle times come from the DBC
        rateMonitor->setCycleTime(entry.first, entry.second.cycleTimeMs);

    auto replayDetector = make_shared<ReplayDetector>(config.replayWindowUs);
    auto signalValidator = make_shared<SignalValidator>(dbc);

    engine.registerDetector(whitelist);
    engine.registerDetector(signalValidator);
    engine.registerDetector(rateMonitor);
    engine.registerDetector(replayDetector);
    cout << "Detection modules registered\n";

    // 5. Logger and attack controller
    Logger logger(config.logDir);
    AttackController attack("busmaster/attack_commands/command.txt");

    // Every alert is printed here and written to the alert log
    alerts.subscribe([&logger](const Alert& a)
    {
        logger.logAlert(a);
        cout << string("[ALERT] #") + to_string(a.alertID) + " " + severityName(a.severity) + " " +
                categoryName(a.type) + " " + idHex(a.canID) + " | " + a.description << endl;
    });

    // 6. Shared state for the HTTP routes (frames, alerts, settings, attack control)
    RouteContext ctx(engine, alerts, attack, dbc, *whitelist, config);
    ctx.sourceMode = (config.inputMode == "udp") ? "live" : "replay";

    // PUT /api/settings/thresholds lands here (called with engineMutex held, or before start)
    ctx.applyThresholds = [rateMonitor](const json& t)
    {
        RateConfig rc;
        rc.maxFpsPerId = t["rate"]["floodFramesPerSec"].get<double>();
        rc.periodTolerance = t["rate"]["periodTolerancePct"].get<double>() / 100.0;
        rateMonitor->setConfig(rc);
    };

    // 7. Frame source (UDP from BusMaster, or a log replay) and the one function every frame goes through
    mutex sourceMutex;
    unique_ptr<FrameSource> source;

    auto handleFrame = [&](const CanFrame& frame)
    {
        bool allowed;
        string status;
        {
            lock_guard<mutex> lock(ctx.engineMutex);
            uint64_t alertsBefore = engine.stats().alerts;
            allowed = engine.processFrame(frame);
            status = !allowed ? "blocked" : (engine.stats().alerts > alertsBefore ? "flagged" : "ok");
            ctx.frames.add(frame, status);
        }
        logger.logFrame(frame, status);
    };

    auto startSource = [&](const string& mode, const string& file) -> bool
    {
        unique_ptr<FrameSource> next;
        if (mode == "live")
            next = make_unique<UdpSource>(config.udpPort);
        else
            next = make_unique<LogFileSource>(file, false, 1.0);
        next->onFrame(handleFrame);
        if (!next->start()) return false;
        source = move(next);
        return true;
    };

    // PUT /api/mode lands here (never called with engineMutex held)
    ctx.switchSource = [&](const string& mode, const string& file) -> bool
    {
        lock_guard<mutex> lock(sourceMutex);
        if (source) { source->stop(); source.reset(); }
        return startSource(mode, file);
    };

    // 8. HTTP server with every route from backend/src/routes/
    Server server(engine, alerts, config.serverPort);
    server.setRouteRegistrar([&ctx](httplib::Server& svr)
    {
        registerSettingsRoutes(svr, ctx);   // first: it loads thresholds and the whitelist
        registerAlertRoutes(svr, ctx);
        registerAttackRoutes(svr, ctx);
        registerFrameRoutes(svr, ctx);
        registerStatsRoutes(svr, ctx);
    });

    if (!server.start())
    {
        cerr << "ERROR: HTTP server could not start on port " << config.serverPort << "\n";
        return 1;
    }
    cout << "HTTP server: http://localhost:" << config.serverPort << "/\n";

    // 9. Start receiving frames
    bool ok;
    {
        lock_guard<mutex> lock(sourceMutex);
        if (config.inputMode == "udp")
        {
            ok = startSource("live", "");
            if (ok) cout << "Input mode: UDP on port " << config.udpPort << " (BusMaster ForwarderNode)\n";
            else cerr << "ERROR: Could not open UDP port " << config.udpPort << " (already in use?)\n";
        }
        else
        {
            ok = !config.logFilePath.empty() && startSource("replay", config.logFilePath);
            if (ok) cout << "Input mode: log replay of " << config.logFilePath << "\n";
            else cerr << "ERROR: Could not open log file '" << config.logFilePath << "'\n";
        }
    }
    if (!ok)
    {
        server.stop();
        return 1;
    }

    cout << "CAN Guard is running. Press CTRL+C to stop.\n";

    // 10. Keep running; print a one-line summary every 2 seconds instead of one line per frame
    auto lastPrint = chrono::steady_clock::now();
    uint64_t lastFrames = 0;
    while (running)
    {
        this_thread::sleep_for(chrono::milliseconds(200));
        auto now = chrono::steady_clock::now();
        if (now - lastPrint >= chrono::seconds(2))
        {
            EngineStats s = engine.stats();
            cout << "[STATS] frames " << s.framesProcessed << " (+" << (s.framesProcessed - lastFrames)
                 << " in 2 s) | alerts " << s.alerts << " | blocked " << s.framesBlocked << endl;
            lastFrames = s.framesProcessed;
            lastPrint = now;
        }
    }

    // 11. Clean shutdown
    cout << "\nStopping CAN Guard...\n";
    {
        lock_guard<mutex> lock(sourceMutex);
        if (source) source->stop();
    }
    attack.stop();
    server.stop();
    cout << "CAN Guard stopped successfully.\n";
    return 0;
}
