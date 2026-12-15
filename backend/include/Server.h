
#pragma once

#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <winsock2.h>
#include <ws2tcpip.h>
#endif

#include <httplib.h>

#include "AlertManager.h"
#include "DetectionEngine.h"

#include <atomic>
#include <functional>
#include <string>
#include <thread>

using namespace std;

class Server
{
    void registerRoutes();
    DetectionEngine& Engine;
    AlertManager& Alerts;
    uint16_t Port;
    atomic<bool> running{false};
    thread worker;
    function<void(httplib::Server&)> registrar;   // adds the real /api routes (see Routes.h)

public:
    Server(DetectionEngine& engine, AlertManager& alerts, uint16_t port = 8080)
        : Engine(engine), Alerts(alerts), Port(port) {}

    // Call before start(). Without it only /api/ping, /api/stats and /api/alerts exist.
    void setRouteRegistrar(function<void(httplib::Server&)> r) { registrar = move(r); }

    bool start();
    void stop();
    void pushFrame(const CanFrame& f, const string& status);
    void pushAlert(const Alert& a);
    static string toJson(const Alert& a);
    static string toJson(const CanFrame& f);
};
