#include "SignalValidator.h"
#include <cmath>
#include <sstream>

static void keepWorst(Result& best, const Result& r) {
    if (r.suspicious && r.score > best.score) best = r;
}

SignalValidator::SignalValidator(const DbcParser& dbc) : dbc_(dbc) {
    // Defaults derived from the normal drive profile (see docs/dbc_notes.md)
    maxDelta_["Speed"]         = 5.0;     // km/h per frame (normal: well under 1)
    maxDelta_["EngineRPM"]     = 500.0;   // rpm per frame
    maxDelta_["Throttle"]      = 10.0;    // %
    maxDelta_["EngineTemp"]    = 5.0;     // degC
    maxDelta_["BrakePressure"] = 10.0;    // % per frame (normal ramp: 4)
}

void SignalValidator::setMaxDelta(const std::string& s, double d) { maxDelta_[s] = d; }
void SignalValidator::reset() { last_.clear(); }

Result SignalValidator::checkRange(const std::string& signal, double value) const {
    Result r;
    double lo, hi;
    if (!dbc_.getMinMax(signal, lo, hi)) return r;
    if (value < lo || value > hi) {
        std::ostringstream o;
        o << signal << " = " << value << " outside [" << lo << ", " << hi << "]";
        r = {true, 0.9, Severity::High, name(), o.str()};
    }
    return r;
}

Result SignalValidator::checkRateOfChange(const std::string& signal, double value) const {
    Result r;
    auto prev = last_.find(signal);
    auto lim  = maxDelta_.find(signal);
    if (prev == last_.end() || lim == maxDelta_.end()) return r;
    double delta = std::fabs(value - prev->second);
    if (delta > lim->second) {
        std::ostringstream o;
        o << signal << " jumped " << prev->second << " -> " << value
          << " (limit " << lim->second << " per frame)";
        r = {true, 0.75, Severity::High, name(), o.str()};
    }
    return r;
}

Result SignalValidator::checkCrossSignal() const {
    Result r;
    auto speed = last_.find("Speed"), rpm = last_.find("EngineRPM");
    if (speed != last_.end() && rpm != last_.end() && speed->second > 5.0 && rpm->second < 300.0) {
        r = {true, 0.6, Severity::Medium, name(), "Vehicle moving but engine RPM near zero"};
        return r;
    }
    auto pressed = last_.find("BrakePressed"), press = last_.find("BrakePressure");
    if (pressed != last_.end() && press != last_.end() &&
        pressed->second >= 1.0 && press->second <= 0.0) {
        r = {true, 0.6, Severity::Medium, name(), "Brake pressed but pressure is zero"};
    }
    return r;
}

Result SignalValidator::check(const CanFrame& f) {
    Result best;
    best.detector = name();
    std::map<std::string, double> vals;
    if (!dbc_.decode(f, vals)) return best;      // unknown ID / bad DLC: Whitelist's job

    for (const auto& kv : vals) {                // range + rate-of-change (before updating history)
        keepWorst(best, checkRange(kv.first, kv.second));
        keepWorst(best, checkRateOfChange(kv.first, kv.second));
    }
    for (const auto& kv : vals) last_[kv.first] = kv.second;
    keepWorst(best, checkCrossSignal());
    return best;
}