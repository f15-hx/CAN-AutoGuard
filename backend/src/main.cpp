#include "Routes.h"   // must stay first (httplib before "using namespace std" headers)

#include <csignal>
#include <iostream>
#include <memory>
#include <thread>

#include "LogFileSource.h"
#include "Logger.h"
#include "RateMonitor.h"
#include "ReplayDetector.h"
#include "SignalValidator.h"
#include "UdpSource.h"

static atomic<bool> running{true};
static void handleShutdown(int) { running = false; }

static long long wallMs()
{
    return chrono::duration_cast<chrono::milliseconds>(
        chrono::steady_clock::now().time_since_epoch()).count();
}

int main(int argc, char** argv)
{
    signal(SIGINT, handleShutdown);
    signal(SIGTERM, handleShutdown);

    Config config = Config::load("backend/config/config.json");
    if (config.udpPort == 5000) config.udpPort = 9000;   // ForwarderNode sends to 9000

    DbcParser dbc;
    if (!dbc.load("busmaster/dbc/vehicle.dbc"))
    {
        cerr << "ERROR: Could not load vehicle.dbc (run from the repo root)\n";
        return 1;
    }

    AlertManager alerts;
    DetectionEngine engine(alerts);
    engine.setBlockThreshold(config.blockThreshold);
    engine.setMode(config.ipsMode ? Mode::IPS : Mode::IDS);

    auto whitelist = make_shared<Whitelist>();           // shared with the settings API
    auto validator = make_shared<SignalValidator>(dbc);
    auto rate = make_shared<RateMonitor>();
    auto replay = make_shared<ReplayDetector>(15'000'000);   // attack replays data ~7-12 s old
    for (const auto& [id, msg] : dbc.all()) rate->setCycleTime(id, msg.cycleTimeMs);

    engine.registerDetector(whitelist);
    engine.registerDetector(validator);
    engine.registerDetector(rate);
    engine.registerDetector(replay);

    Logger logger(config.logDir);
    alerts.subscribe([&](const Alert& a) { logger.logAlert(a); });

    AttackController attack("busmaster/attack_commands/command.txt");
    RouteContext ctx(engine, alerts, attack, dbc, *whitelist, config);

    // ---- frame source (can be swapped at runtime) ----
    mutex sourceMutex;
    unique_ptr<FrameSource> source;
    atomic<long long> lastFrameMs{0};
    string replayFile;
    // The three below are guarded by ctx.engineMutex
    bool restart = false;
    uint64_t offset = 0, lastStamp = 0;

    auto onFrame = [&](const CanFrame& raw)
    {
        lastFrameMs = wallMs();
        lock_guard<mutex> lk(ctx.engineMutex);
        CanFrame f = raw;
        // Keep time moving forward when a log restarts or the source changes
        if (restart || f.timestampUs + offset < lastStamp)
        {
            offset = lastStamp + 20000;
            restart = false;
            validator->reset();
            rate->reset();
            replay->reset();
        }
        f.timestampUs += offset;
        lastStamp = f.timestampUs;

        uint64_t before = engine.stats().alerts;
        bool allowed = engine.processFrame(f);
        string status = !allowed ? "blocked" : engine.stats().alerts > before ? "flagged" : "ok";
        ctx.frames.add(f, status);
        logger.logFrame(f, status);
    };

    auto startSource = [&](const string& mode, const string& file) -> bool
    {
        lock_guard<mutex> guard(sourceMutex);
        if (source) source->stop();      // not under engineMutex: stop() joins the thread
        {
            lock_guard<mutex> lk(ctx.engineMutex);
            restart = lastStamp > 0;
            offset = 0;
        }
        replayFile = mode == "replay" ? file : "";
        if (mode == "replay") source = make_unique<LogFileSource>(file, false, 1.0);
        else source = make_unique<UdpSource>(config.udpPort);
        source->onFrame(onFrame);
        lastFrameMs = wallMs();
        return source->start();
    };
    ctx.switchSource = startSource;

    ctx.applyThresholds = [&](const json& t)     // caller already holds engineMutex
    {
        RateConfig rc;
        rc.maxFpsPerId = t["rate"]["floodFramesPerSec"].get<double>();
        rc.periodTolerance = t["rate"]["periodTolerancePct"].get<double>() / 100.0;
        rate->setConfig(rc);
    };

    // ---- HTTP server: dashboard + full API ----
    httplib::Server svr;
    if (!svr.set_mount_point("/", "./frontend"))
        cerr << "WARNING: ./frontend not found (run from the repo root)\n";
    registerSettingsRoutes(svr, ctx);    // also loads thresholds and whitelist
    registerAlertRoutes(svr, ctx);
    registerAttackRoutes(svr, ctx);
    registerFrameRoutes(svr, ctx);
    registerStatsRoutes(svr, ctx);

    if (!svr.bind_to_port("0.0.0.0", config.serverPort))
    {
        cerr << "ERROR: port " << config.serverPort << " is busy (old canguard or mock_server?)\n";
        return 1;
    }
    thread web([&] { svr.listen_after_bind(); });

    string mode = "live", file;
    if (argc > 1) { mode = "replay"; file = ctx.logsDir + "/" + argv[1]; }
    {
        lock_guard<mutex> lk(ctx.engineMutex);
        ctx.sourceMode = mode;
        if (mode == "replay") config.logFilePath = file;
    }

    int exitCode = 0;
    if (!startSource(mode, file))
    {
        cerr << "ERROR: could not start " << (mode == "live" ? "UDP input" : file) << "\n";
        running = false;
        exitCode = 1;
    }
    else
    {
        cout << "Dashboard: http://localhost:" << config.serverPort << "\n"
             << "Input: " << (mode == "live" ? "UDP port " + to_string(config.udpPort) : file) << "\n";
    }

    while (running)
    {
        this_thread::sleep_for(chrono::milliseconds(200));
        string again;
        {
            lock_guard<mutex> guard(sourceMutex);
            if (!replayFile.empty() && wallMs() - lastFrameMs > 2000) again = replayFile;
        }
        if (!again.empty()) startSource("replay", again);    // loop the log
    }

    {
        lock_guard<mutex> guard(sourceMutex);
        if (source) source->stop();
    }
    attack.stop();
    svr.stop();
    web.join();
    return exitCode;
}