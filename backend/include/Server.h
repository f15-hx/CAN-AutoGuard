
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

public:
    function<void(httplib::Server&)> extraRoutes;

    Server(DetectionEngine& engine, AlertManager& alerts, uint16_t port = 8080)
        : Engine(engine), Alerts(alerts), Port(port) {}

    bool start();
    void stop();
    void pushFrame(const CanFrame& f, const string& status);
    void pushAlert(const Alert& a);
    static string toJson(const Alert& a);
    static string toJson(const CanFrame& f);
};
