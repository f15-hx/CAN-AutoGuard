// SignalValidator.h (M1) - range + rate-of-change + cross-signal checks.
// DSA: unordered_map<signal, last value> = O(1) state per signal.
// Catches spoofing: a fake speed that is in range still shows up as an
// impossible jump between consecutive frames.
#pragma once
#include <string>
#include <unordered_map>
#include "DbcParser.h"
#include "IDetector.h"

class SignalValidator : public IDetector {
public:
    explicit SignalValidator(const DbcParser& dbc);

    std::string name() const override { return "SignalValidator"; }
    DetectionResult inspect(const CanFrame& frame) override;
    void reset() override;                           // forget history

    // Tuning (keys also live in thresholds.json). maxDelta = largest allowed
    // change of a signal between two consecutive frames of the same message.
    void setMaxDelta(const std::string& signal, double maxDelta);

    // Individual checks, public so tests can call them directly.
    DetectionResult checkRange(const SignalDef& sig, double value) const;
    DetectionResult checkRateOfChange(const std::string& signal, double value) const;
    DetectionResult checkCrossSignal() const;        // uses latest values seen

private:
    const DbcParser& dbc_;
    std::unordered_map<std::string, double> maxDelta_;
    std::unordered_map<std::string, double> last_;   // last ACCEPTED value per signal
    std::unordered_map<std::string, int> strikes_;   // consecutive anomalies per signal
    static const int kResyncAfter = 8;               // accept a new level after this many anomalies in a row
};