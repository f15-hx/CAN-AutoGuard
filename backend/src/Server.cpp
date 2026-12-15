
// Owner: M4 | HTTP server implementation

#include "Server.h"
#include "json.hpp"

#include <chrono>
#include <iomanip>
#include <thread>
#include <memory>
#include <mutex>
#include <sstream>


#include <httplib.h>

using namespace std;
using json = nlohmann::json;

namespace
{
    mutex serverMutex;
    shared_ptr<httplib::Server> activeServer;

    string attackTypeName(AttackType type)
    {
        switch (type)
        {
            case AttackType::Spoofing: return "spoofing";
            case AttackType::Replay:   return "replay";
            case AttackType::Flooding: return "flood";
            case AttackType::Fuzzing:  return "fuzzing";
            default:                   return "unknown";
        }
    }

    string severityName(Severity severity)
    {
        switch (severity)
        {
            case Severity::Low:    return "low";
            case Severity::Medium: return "medium";
            case Severity::High:   return "high";
            default:               return "critical";
        }
    }
}

string Server::toJson(const Alert& alert)
{
    json j =
    {
        {"id", alert.alertID},
        {"timestampUs", alert.timestampUs},
        {"category", attackTypeName(alert.type)},
        {"severity", severityName(alert.severity)},
        {"canId", alert.canID},
        {"message", alert.description},
        {"count", alert.count},
        {"acknowledged", alert.acknowledged}
    };

    return j.dump();
}

string Server::toJson(const CanFrame& frame)
{
    ostringstream data;

    for (int i = 0; i < frame.dlc && i < 8; ++i)
    {
        data << uppercase
             << hex
             << setw(2)
             << setfill('0')
             << static_cast<int>(frame.data[i]);
    }

    json j =
    {
        {"timestampUs", frame.timestampUs},
        {"id", frame.id},
        {"idHex", "0x" + [&]()
            {
                ostringstream id;
                id << uppercase << hex << frame.id;
                return id.str();
            }()},
        {"dlc", frame.dlc},
        {"data", data.str()}
    };

    return j.dump();
}

void Server::registerRoutes()
{
    // Routes are registered in start(), where the HTTP server is created.
}

bool Server::start()
{
    lock_guard<mutex> lock(serverMutex);

    if (running)
        return true;

    auto svr = make_shared<httplib::Server>();
    svr->set_mount_point("/", "./frontend");
    // Health check
    svr->Get("/api/ping",
        [](const httplib::Request&, httplib::Response& res)
    {
        res.set_content(
            R"({"status":"ok","project":"CAN Guard"})",
            "application/json"
        );
    });

    // The full API (frames, alerts, attack, settings, stats) is registered by main.cpp.
    // The two minimal routes below are only a fallback when no registrar was set; they must
    // not be registered together with the full routes because the first match wins.
    if (registrar)
        registrar(*svr);

    // Detection engine statistics
    if (!registrar) svr->Get("/api/stats",
        [this](const httplib::Request&, httplib::Response& res)
    {
        EngineStats stats = Engine.stats();

        json result =
        {
            {"framesProcessed", stats.framesProcessed},
            {"framesBlocked", stats.framesBlocked},
            {"alerts", stats.alerts},
            {"lastLatencyUs", stats.lastLatencyUs}
        };

        res.set_content(result.dump(), "application/json");
    });

    // Alert history
    if (!registrar) svr->Get("/api/alerts",
        [this](const httplib::Request&, httplib::Response& res)
    {
        vector<Alert> alerts =
            Alerts.getTopAlerts(Alerts.totalCount());

        json items = json::array();

        for (const Alert& alert : alerts)
            items.push_back(json::parse(toJson(alert)));

        json result =
        {
            {"items", items},
            {"total", items.size()}
        };

        res.set_content(result.dump(), "application/json");
    });

    if (!svr->bind_to_port("0.0.0.0", Port))
        return false;

    activeServer = svr;
    running = true;

    worker = thread([this, svr]()
    {
        svr->listen_after_bind();
        running = false;
    });

    // stop() called before the server loop is up would do nothing and then hang on join():
    // wait until the loop is really running.
    for (int i = 0; i < 200 && !svr->is_running(); ++i)
        this_thread::sleep_for(chrono::milliseconds(10));

    return true;
}

void Server::stop()
{
    shared_ptr<httplib::Server> svr;

    {
        lock_guard<mutex> lock(serverMutex);

        if (!running && !worker.joinable())
            return;

        running = false;
        svr = activeServer;
    }

    if (svr)
        svr->stop();

    if (worker.joinable())
        worker.join();

    {
        lock_guard<mutex> lock(serverMutex);
        activeServer.reset();
    }
}

void Server::pushFrame(const CanFrame& frame, const string& status)
{
    // WebSocket frame broadcasting is not implemented yet.
    (void)frame;
    (void)status;
}

void Server::pushAlert(const Alert& alert)
{
    // WebSocket alert broadcasting is not implemented yet.
    (void)alert;
}

