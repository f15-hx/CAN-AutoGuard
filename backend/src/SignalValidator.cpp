#include "SignalValidator.h"
#include <cmath>
#include <map>
#include <sstream>

static DetectionResult makeResult(double score, const std::string& reason) {
    DetectionResult r;
    r.suspicious = true;
    r.type = AttackType::Spoofing;       // bad signal values = spoofed/injected data
    r.score = score;
    r.reason = reason;
    return r;
}

static void keepWorst(DetectionResult& best, const DetectionResult& r) {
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
void SignalValidator::reset() { last_.clear(); strikes_.clear(); }

DetectionResult SignalValidator::checkRange(const SignalDef& sig, double value) const {
    DetectionResult r;
    if (value < sig.minVal || value > sig.maxVal) {
        std::ostringstream o;
        o << "signal_range: " << sig.name << " = " << value << " outside [" << sig.minVal << ", " << sig.maxVal << "]";
        r = makeResult(0.9, o.str());
    }
    return r;
}

DetectionResult SignalValidator::checkRateOfChange(const std::string& signal, double value) const {
    DetectionResult r;
    auto prev = last_.find(signal);
    auto lim  = maxDelta_.find(signal);
    if (prev == last_.end() || lim == maxDelta_.end()) return r;
    double delta = std::fabs(value - prev->second);
    if (delta > lim->second) {
        std::ostringstream o;
        o << "signal_rate_of_change: " << signal << " jumped " << prev->second << " -> " << value
          << " (limit " << lim->second << " per frame)";
        r = makeResult(0.75, o.str());
    }
    return r;
}

DetectionResult SignalValidator::checkCrossSignal() const {
    DetectionResult r;
    auto speed = last_.find("Speed"), rpm = last_.find("EngineRPM");
    if (speed != last_.end() && rpm != last_.end() && speed->second > 5.0 && rpm->second < 300.0)
        return makeResult(0.6, "signal_cross_check: vehicle moving but engine RPM near zero");
    auto pressed = last_.find("BrakePressed"), press = last_.find("BrakePressure");
    if (pressed != last_.end() && press != last_.end() &&
        pressed->second >= 1.0 && press->second <= 0.0)
        r = makeResult(0.6, "signal_cross_check: brake pressed but pressure is zero");
    return r;
}

DetectionResult SignalValidator::inspect(const CanFrame& f) {
    DetectionResult best;
    const MessageDef* msg = dbc_.getMessage(f.id);
    if (!msg || f.dlc < msg->dlc) return best;       // unknown ID / short DLC: Whitelist's job

    std::map<std::string, double> vals = dbc_.decode(f);
    if (vals.empty()) return best;

    // Range + rate-of-change. A flagged value is NOT stored as the new reference, so an injected
    // frame does not make the next real frame look like a jump. If a signal stays abnormal for
    // kResyncAfter frames in a row, the new level is accepted as the real one.
    for (const SignalDef& s : msg->signals) {
        auto it = vals.find(s.name);
        if (it == vals.end()) continue;
        DetectionResult range = checkRange(s, it->second);
        DetectionResult rate = checkRateOfChange(s.name, it->second);
        keepWorst(best, range);
        keepWorst(best, rate);
        int& strikes = strikes_[s.name];
        if (!range.suspicious && !rate.suspicious) { last_[s.name] = it->second; strikes = 0; }
        else if (++strikes >= kResyncAfter)         { last_[s.name] = it->second; strikes = 0; }
    }
    keepWorst(best, checkCrossSignal());
    return best;
}