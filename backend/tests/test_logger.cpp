
#include <iostream>
#include <fstream>
#include <filesystem>
#include <cassert>
#include "Logger.h"
#include "json.hpp"

using namespace std;

int main()
{
    filesystem::remove_all("test_logs");

    Logger logger("test_logs");

    // Test CAN frame logging
    CanFrame frame;
    frame.id = 0x200;
    frame.dlc = 2;
    frame.data[0] = 0xAA;
    frame.data[1] = 0xBB;
    frame.timestampUs = 1000;

    logger.logFrame(frame, "ok");

    // Test alert logging
    Alert alert;
    alert.alertID = 1;
    alert.type = AttackType::Spoofing;
    alert.severity = Severity::High;
    alert.canID = 0x200;
    alert.timestampUs = 2000;
    alert.description = "Spoofing detected";

    logger.logAlert(alert);

    assert(logger.alertCount() == 1);

    // Test CSV export
    assert(logger.exportCsv("test_logs/export.csv"));

    // Test JSON export
    assert(logger.exportJson("test_logs/export.json"));

    ifstream csv("test_logs/export.csv");
    assert(csv.good());

    ifstream jsonFile("test_logs/export.json");
    assert(jsonFile.good());

    nlohmann::json data;
    jsonFile >> data;

    assert(data["total"] == 1);
    assert(data["items"].size() == 1);

    cout << "Logger tests passed!" << endl;

    return 0;
}

