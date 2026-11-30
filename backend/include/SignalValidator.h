// Owner: M1 | Range and rate-of-change checks
// SignalValidator.h (M1) - range + rate-of-change + cross-signal checks.
// DSA: unordered_map<signal, last value> = O(1) state per signal.
// Catches spoofing: a fake speed that is in range still shows up as an
// impossible jump between consecutive frames.
#pragma once
#include <map>
#include <string>
#include <unordered_map>
#include "DbcParser.h"
#include "IDetector.h"

class SignalValidator : public IDetector {
public:
    explicit SignalValidator(const DbcParser& dbc);

    Result check(const CanFrame& frame) override;
    std::string name() const override { return "SignalValidator"; }

    // Tuning (keys also live in thresholds.json). maxDelta = largest allowed
    // change of a signal between two consecutive frames of the same message.
    void setMaxDelta(const std::string& signal, double maxDelta);
    void reset();                                    // forget history

    // Individual checks, public so tests can call them directly.
    Result checkRange(const std::string& signal, double value) const;
    Result checkRateOfChange(const std::string& signal, double value) const;
    Result checkCrossSignal() const;                 // uses latest values seen

private:
    const DbcParser& dbc_;
    std::unordered_map<std::string, double> maxDelta_;
    std::unordered_map<std::string, double> last_;   // latest value per signal
};