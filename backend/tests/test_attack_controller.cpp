
#include <iostream>
#include <cassert>
#include "AttackController.h"

using namespace std;

int main()
{
    AttackController controller("test_command.txt");

    // Test scenario names
    assert(string(AttackController::scenarioName(AttackType::Spoofing)) == "spoof");
    assert(string(AttackController::scenarioName(AttackType::Flooding)) == "flood");
    assert(string(AttackController::scenarioName(AttackType::Replay)) == "replay");
    assert(string(AttackController::scenarioName(AttackType::Fuzzing)) == "fuzz");

    // Test invalid attack
    assert(!controller.start(AttackType::None, 0x200, 5, 100));

    // Test invalid duration
    assert(!controller.start(AttackType::Spoofing, 0x200, 0, 100));

    // Test invalid intensity
    assert(!controller.start(AttackType::Spoofing, 0x200, 5, 0));

    // Controller should not be running
    assert(!controller.isRunning());

    cout << "AttackController tests passed!" << endl;

    return 0;
}
