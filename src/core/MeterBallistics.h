// Meter ballistics for the UI (v0.12): peak hold with release, and a latched over-0-dBFS indicator.
// Message-thread only; fed with the read-and-reset peaks of Engine::readMeters / readSlotPeaks. Never touches audio.
#pragma once

#include <algorithm>
#include <cmath>

namespace mfx {

class PeakHoldMeter {
public:
    /// holdSeconds: how long a new maximum is held; releaseDbPerSecond: fall rate afterwards.
    explicit PeakHoldMeter(double holdSeconds = 1.5, double releaseDbPerSecond = 20.0)
        : hold_(holdSeconds), release_(releaseDbPerSecond) {}

    /// peak: linear peak since the previous update; dt: seconds since the previous update.
    void update(float peak, double dt) {
        if (!std::isfinite(peak)) peak = 0.0f;
        if (peak >= 1.0f) over_ = true; // latched until reset()
        maxSeen_ = std::max(maxSeen_, peak);
        if (peak >= held_) { held_ = peak; age_ = 0.0; return; }
        age_ += dt;
        if (age_ > hold_) {
            const float fall = (float)std::pow(10.0, -release_ * dt / 20.0);
            held_ = std::max(peak, held_ * fall);
        }
    }
    float heldLinear() const { return held_; }
    float heldDb() const { return held_ > 1e-9f ? 20.0f * std::log10(held_) : -180.0f; }
    /// Highest peak since reset (linear) - e.g. "max +4.2 dBFS" read-out.
    float maxLinear() const { return maxSeen_; }
    /// A peak at or above 0 dBFS was seen since reset (sticky).
    bool over() const { return over_; }
    void reset() { held_ = 0.0f; maxSeen_ = 0.0f; age_ = 0.0; over_ = false; }

private:
    double hold_, release_;
    float held_ = 0.0f, maxSeen_ = 0.0f;
    double age_ = 0.0;
    bool over_ = false;
};

} // namespace mfx
