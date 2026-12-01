// Custom Drive model 3 ("Codex v0.8") - algorithm port of the Custom Drive developed in the owner's Codex
// project (github.com/aktnfgo13/multi_effects, branch feature/custom-drive-v08, commit b02124c, files
// cpp/include/effects/CustomDrive.h, GrainFeedback.h, Oversampler.h). Ported by owner decision 2026-12-01
// (DECISION_LOG D-082) so that the listening-approved Codex drive is available in MFX Claude.
//
// The arithmetic is kept operation-for-operation (float / double types and evaluation order) so that the
// output matches the Codex build; tests/unit/test_custom_drive_codex.cpp checks it against reference renders.
// Changes from the source, none of which alter the audio:
//   * namespace / class names, comments, formatting
//   * exceptions on invalid sample rate / factor / delay length are replaced by clamping (real-time safe)
// One instance = one channel (the Codex engine also used one fresh instance per stereo lane).
#pragma once

#include <algorithm>
#include <array>
#include <cmath>

namespace mfx::codexdrive {

// Linear-phase windowed-sinc interpolation/decimation, one nonlinear island.
// 64*factor+1 Blackman taps, cutoff 0.45/factor; total delay 64 base samples (0 at 1x). Fixed capacity.
class Oversampler {
public:
    void prepare(int factor) {
        if (factor != 1 && factor != 2 && factor != 4) factor = factor < 2 ? 1 : (factor < 4 ? 2 : 4);
        factor_ = factor; taps_ = 64 * factor + 1;
        double sum = 0;
        for (int i = 0; i < taps_; ++i) {
            const double d = i - (taps_ - 1) * .5, cutoff = .45 / factor;
            const double sinc = d == 0 ? 2 * cutoff : std::sin(6.283185307179586 * cutoff * d) / (3.141592653589793 * d);
            const double w = .42 - .5 * std::cos(6.283185307179586 * i / (taps_ - 1)) + .08 * std::cos(12.566370614359172 * i / (taps_ - 1));
            coefficients_[i] = float(sinc * w); sum += coefficients_[i];
        }
        for (int i = 0; i < taps_; ++i) coefficients_[i] = float(coefficients_[i] / sum);
        reset();
    }
    void reset() noexcept { input_.fill(0); output_.fill(0); inIndex_ = outIndex_ = 0; }
    int latencySamples() const noexcept { return factor_ == 1 ? 0 : 64; }
    int factor() const noexcept { return factor_; }
    template <class F> float processSample(float x, F&& nonlinear) noexcept {
        if (!std::isfinite(x)) x = 0;
        if (factor_ == 1) { const float y = nonlinear(x); return std::isfinite(y) ? y : 0; }
        input_[inIndex_] = x;
        float result = 0;
        for (int phase = 0; phase < factor_; ++phase) {
            float up = 0;
            for (int k = phase, j = 0; k < taps_; k += factor_, ++j) up += coefficients_[k] * input_[(inIndex_ + 65 - j) % 65];
            float y = nonlinear(up * factor_);
            output_[outIndex_] = std::isfinite(y) ? y : 0;
            if (phase == 0) // phase zero: the combined symmetric FIR delay is integral
                for (int k = 0; k < taps_; ++k) result += coefficients_[k] * output_[(outIndex_ + 257 - k) % 257];
            outIndex_ = (outIndex_ + 1) % 257;
        }
        inIndex_ = (inIndex_ + 1) % 65;
        return result;
    }
private:
    int factor_ = 1, taps_ = 65, inIndex_ = 0, outIndex_ = 0;
    std::array<float, 257> coefficients_{}, output_{};
    std::array<float, 65> input_{};
};

class SampleDelay {
public:
    void reset(int length) { length_ = std::clamp(length, 0, int(data_.size())); index_ = 0; data_.fill(0); }
    float process(float x) noexcept { if (!length_) return x; const float y = data_[index_]; data_[index_] = x; index_ = (index_ + 1) % length_; return y; }
private:
    std::array<float, 128> data_{}; int length_ = 0, index_ = 0;
};

// Normalised antiparallel piecewise-linear shunts in a resistive return with RC charge memory.
class GrainFeedback {
public:
    void prepare(double rate) noexcept {
        highRate = rate;
        senseStep = float(-std::expm1(-6.283185307179586 * 2400 / rate));
        leak = float(std::exp(-1 / (.006 * rate)));
        reset();
    }
    void reset() noexcept { charge = sense = 0; }
    void configure(float position) noexcept {
        const float knob = position;
        position *= .35f + .65f * position;
        const float spread = 1 - position;
        slope = {.65f * spread, 5.8f - 4.6f * spread, 2.35f * spread};
        threshold = {.10f, .12f + .075f * position, .145f + .16f * position};
        float sum = 0, offset = 0;
        for (int i = 0; i < 3; ++i) {
            onset[i] = threshold[i] * (1 + sum) - offset;
            sum += slope[i]; offset += slope[i] * threshold[i];
            reciprocal[i] = 1 / (1 + sum); intercept[i] = offset;
        }
        chargeStep = float(-std::expm1(-1 / (highRate * (.000135 + .0034 * position * position))));
        const float upper = std::max(0.f, (knob - .25f) / .75f);
        depth = knob < .25f ? .92f * (1 - 4 * knob) : .65f * upper * (1 + .55f * (1 - upper));
    }
    struct Node { float magnitude, current; };
    Node solve(float input) const noexcept {
        const float sensed = sense + senseStep * (input - sense);
        const float u = sensed - charge, magnitude = std::abs(u);
        int path = magnitude > onset[2] ? 2 : (magnitude > onset[1] ? 1 : (magnitude > onset[0] ? 0 : -1));
        if (path < 0) return {magnitude, 0};
        const float v = (magnitude + intercept[path]) * reciprocal[path];
        return {v, std::copysign(magnitude - v, u)};
    }
    float process(float input) noexcept {
        const float current = solve(input).current;
        sense += senseStep * (input - sense);
        charge = leak * charge + chargeStep * current;
        return input - depth * current;
    }
private:
    double highRate = 48000;
    float sense = 0, senseStep = 0, charge = 0, leak = 0, chargeStep = 0, depth = 0;
    std::array<float, 3> slope{}, threshold{}, onset{}, intercept{}, reciprocal{};
};

// One channel of the Codex Custom Drive (control units as in the source: % except level dB, mix 0..1).
class Lane {
public:
    struct Controls { float drive = 50, tone = 50, crunch = 50, headroom = 50, grain = 25, level = -6, mix = 1, tight = 50, midCharacter = 50, bias = 50, symmetry = 50; };
    void prepare(double rate, int factor) {
        rate = std::clamp(rate, 8000.0, 192000.0);
        os.prepare(factor); sr = rate; highRate = rate * os.factor(); rampSamples = std::max(1, int(std::round(rate * .020)));
        preSplit.prepare(rate, 1400); postSplit.prepare(rate, 1800); postLow.prepare(rate, std::min(10000., rate * .42));
        tightBand.prepare(rate, 220); dc.prepare(rate, 12); inputLow.prepare(rate, 70);
        memoryA = coefficient(highRate, .008); textureA = coefficient(highRate, .025);
        pickAttack = coefficient(highRate, .0002); pickRelease = coefficient(highRate, .012);
        interA = float(std::exp(-6.283185307179586 * std::min(11000., rate * .42) / highRate));
        midPre.prepare(rate); midPost.prepare(rate); feedback.prepare(highRate); cached = false; reset();
    }
    void reset() noexcept {
        midPre.reset(); midPost.reset(); mixInitialized = false; remaining = 0;
        os.reset(); dry.reset(os.latencySamples()); inputLow.reset(); tightBand.reset(); preSplit.reset(); postSplit.reset(); postLow.reset(); dc.reset();
        feedback.reset(); envelope = memory = texture = interState = pickEnvelope = 0;
    }
    int latencySamples() const noexcept { return os.latencySamples(); }
    float processSample(float input, const Controls& controls) noexcept {
        update(controls);
        const float x = std::isfinite(input) ? std::clamp(input, -64.f, 64.f) : 0.f; // abnormal overload guard (> 36 dBFS)
        const float aligned = dry.process(std::isfinite(input) ? input : 0.f);
        float wet = x - inputLow.process(x);
        const float low = preSplit.process(wet); wet = low + preEmphasis * (wet - low);
        const float excitationLF = tightBand.process(wet); // fixed 220 Hz shelf before saturation and sag detector
        wet += tightDelta * excitationLF;
        wet = midPre.process(wet, midCutPre, midFocusPre);
        wet = os.processSample(wet * driveGain, [this](float v) { return island(v); });
        wet = midPost.process(wet, midCutPost, midFocusPost);
        const float bass = postSplit.process(wet); wet = postLow.process(bass + postTilt * (wet - bass));
        wet -= dc.process(wet); wet *= outputGain;
        const float referenceDry = std::clamp(aligned, -64.f, 64.f);
        if (mix == 1.f) return referenceDry + 1.f * (wet - referenceDry);
        if (mix == 0.f) return aligned;
        return aligned + mix * (wet - aligned);
    }
private:
    struct MidBand { // unity-peak band-pass from a trapezoidal SVF
        double a1 = 0, a2 = 0, a3 = 0, damping = 1, s1 = 0, s2 = 0;
        void prepare(double rate, double center, double q) {
            const double g = std::tan(3.141592653589793 * center / rate);
            damping = 1 / q; a1 = 1 / (1 + g * (g + damping)); a2 = g * a1; a3 = g * a2;
        }
        double process(double x) noexcept {
            const double v3 = x - s2, v1 = a1 * s1 + a2 * v3, v2 = s2 + a2 * s1 + a3 * v3;
            s1 = 2 * v1 - s1; s2 = 2 * v2 - s2;
            return damping * v1;
        }
    };
    struct MidSection {
        MidBand scoop, focus;
        void prepare(double rate) { scoop.prepare(rate, 700, .85); focus.prepare(rate, 1050, 1.15); }
        void reset() { scoop.s1 = scoop.s2 = focus.s1 = focus.s2 = 0; }
        float process(float x, float cut, float lift) noexcept {
            const double low = scoop.process(x), high = focus.process(x);
            if (cut == 0 && lift == 0) return x;
            return float(x + cut * low + lift * high);
        }
    } midPre, midPost;
    float midCutPre = 0, midFocusPre = 0, midCutPost = 0, midFocusPost = 0;
    struct LowPass {
        double state = 0, a = 0;
        void prepare(double rate, double hz) { a = std::exp(-6.283185307179586 * hz / rate); state = 0; }
        void reset() { state = 0; }
        float process(float x) { state = x + a * (state - x); return float(state); }
    } tightBand, inputLow, preSplit, postSplit, postLow, dc;
    static float coefficient(double rate, double seconds) { return float(std::exp(-1 / (rate * seconds))); }
    // odd smooth knees with unity small-signal slope and unit rails; Crunch blends rounded p=2 and firm p=8
    static float curve(float x, float hardness) noexcept {
        const float squared = x * x;
        const float soft = x / std::sqrt(1 + squared);
        const float q = std::abs(x) > 1 ? 1 / std::abs(x) : std::abs(x);
        const float q2 = q * q, q4 = q2 * q2;
        const float denominator = std::sqrt(std::sqrt(std::sqrt(1 + q4 * q4)));
        const float firm = (std::abs(x) > 1 ? std::copysign(1.f, x) : x) / denominator;
        return soft + hardness * (firm - soft);
    }
    float island(float v) noexcept {
        const float detector = std::min(std::abs(v), 8.f);
        const float a = detector > envelope ? attack : release;
        envelope = detector + a * (envelope - detector);
        // stage-input compression (sag) + bounded pick-onset loading at low Headroom
        const float pickA = detector > pickEnvelope ? pickAttack : pickRelease;
        pickEnvelope = detector + pickA * (pickEnvelope - detector);
        const float onset = std::max(0.f, pickEnvelope - envelope) / baseHeadroom;
        const float loading = pickLoading * onset / (1.f + onset);
        const float conditioned = v / (1 + sag * envelope + loading);
        const float knee = baseHeadroom * (3.f - 2.f * hardness);
        const float sensed = conditioned / baseHeadroom;
        const float shaped = conditioned + baseHeadroom * (feedback.process(sensed) - sensed);
        const float stageA = knee * curve(shaped / knee, hardness);
        interState = stageA + interA * (interState - stageA);
        memory = interState + memoryA * (memory - interState);
        constexpr float grain = .25f; // legacy operating point shared by all Grain settings
        const float bias = grain * (.9f + .18f * envelope / (1 + envelope) + .4f * memory / (1 + std::abs(memory))) + biasOffset;
        const float rail = secondThreshold * (1 - .45f * .25f) * (1 + (interState < 0 ? -railSkew : railSkew));
        const float excitation = stageBGain * (1 + 1.05f * hardness);
        const float stageB = rail * (curve(interState * excitation / rail + bias, hardness) - curve(bias, hardness));
        const float rectified = stageB * stageB / (1 + stageB * stageB);
        texture = rectified + textureA * (texture - rectified);
        const float contribution = 1 - (1 - .85f * hardness) * (1 - .98f * .25f);
        const float interaction = stageB + .65f * grain * (rectified - texture);
        return .7f * (interState + contribution * (interaction - interState));
    }
    static float driveCompensationDb(float normalizedDrive) noexcept { return 10.f - 14.f * (1 - std::exp(-4.f * normalizedDrive)); }
    void update(const Controls& c) noexcept {
        const auto finite = [](float v, float fallback, float lo, float hi) { return std::isfinite(v) ? std::clamp(v, lo, hi) : fallback; };
        const Controls next{finite(c.drive, 50, 0, 100), finite(c.tone, 50, 0, 100), finite(c.crunch, 50, 0, 100), finite(c.headroom, 50, 0, 100), finite(c.grain, 25, 0, 100), finite(c.level, -6, -24, 12), finite(c.mix, 1, 0, 1), finite(c.tight, 50, 0, 100), finite(c.midCharacter, 50, 0, 100), finite(c.bias, 50, 0, 100), finite(c.symmetry, 50, 0, 100)};
        if (!cached || next.drive != last.drive || next.tone != last.tone || next.headroom != last.headroom || next.level != last.level || next.grain != last.grain || next.crunch != last.crunch) {
            const float d = next.drive * .01f, t = (next.tone - 50) / 50;
            driveGain = std::pow(10.f, (-6 + 42 * d) / 20); stageBGain = 1 + .6f * d;
            inputLow.a = std::exp(-6.283185307179586 * (70 + 80 * d) / sr);
            preEmphasis = std::pow(10.f, (4 * t - 10 * d * d) / 20); postTilt = std::pow(10.f, 12 * t / 20);
            interA = float(std::exp(-6.283185307179586 * std::min(11000. - 3500. * .25 - 3500. * next.crunch * .01, sr * .42) / highRate));
            feedback.configure(next.grain * .01f);
            const float openness = next.headroom * .01f; // both rails move together; Crunch owns the knee shape
            const float railScale = std::exp2(1.3f * (openness - .5f));
            baseHeadroom = .93f * railScale;
            secondThreshold = 1.25f * railScale;
            sag = .4f * (1.f - openness);
            const float closed = std::max(0.f, 1.f - 2.f * openness);
            pickLoading = 2.f * closed * closed;
            attack = coefficient(highRate, .0022 + .004 * openness);
            release = coefficient(highRate, .10 - .05 * openness);
            const float ramp = std::clamp((next.drive - 40.f) / 20.f, 0.f, 1.f); // approved trim between Drive 40 and 60
            const float trimWeight = ramp * ramp;
            outputGain = std::pow(10.f, (next.level + driveCompensationDb(d)) / 20) * std::pow(railScale, -trimWeight * (.55f + .29f * next.crunch * .01f));
            const float g = next.grain * .01f; // static compensation for feedback insertion loss
            const float fine = std::max(0.f, 1 - 4 * g);
            const float coarse = std::max(0.f, (g - .25f) / .75f);
            const float kneeTrim = 1 - .68f * next.crunch * .01f;
            outputGain *= 1 + kneeTrim * (.16f * fine + .57f * coarse * coarse);
        }
        if (!cached || next.tight != last.tight) {
            const float gainRoot = 1.f + (50.f - next.tight) * .01f;
            tightDelta = gainRoot * gainRoot - 1.f;
        }
        if (!cached || next.midCharacter != last.midCharacter) {
            const float position = (next.midCharacter - 50) * .02f;
            const float scoop = std::min(position, 0.f), focus = std::max(position, 0.f);
            midCutPre = .18f * scoop; midCutPost = .27f * scoop;
            midFocusPre = .2f * focus; midFocusPost = .3f * focus;
        }
        hardness = next.crunch * .01f;
        biasOffset = (next.bias - 50.f) * .006f;
        railSkew = (next.symmetry - 50.f) * .0048f;
        if (!mixInitialized) { mix = next.mix; mixInitialized = true; }
        else if (next.mix != last.mix) { remaining = rampSamples; step = (next.mix - mix) / rampSamples; }
        if (remaining > 0) mix = --remaining == 0 ? next.mix : mix + step;
        last = next; cached = true;
    }
    int rampSamples = 1, remaining = 0;
    float step = 0, tightDelta = 0;
    float biasOffset = 0, railSkew = 0;
    bool mixInitialized = false;
    Oversampler os; SampleDelay dry; Controls last; bool cached = false;
    double sr = 48000, highRate = 48000;
    float driveGain = 1, stageBGain = 1, preEmphasis = 1, postTilt = 1, baseHeadroom = 1, secondThreshold = 1, sag = 0, outputGain = 1, hardness = .5f, mix = 1;
    float envelope = 0, memory = 0, texture = 0, interState = 0;
    float pickEnvelope = 0, pickAttack = 0, pickRelease = 0, pickLoading = 0;
    float attack = 0, release = 0, memoryA = 0, textureA = 0, interA = 0;
    GrainFeedback feedback;
};

} // namespace mfx::codexdrive
