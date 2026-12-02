// v0.10 Premium Pitch effects. All use the shared engines:
//   * Low-latency time-domain path: PitchShifter v2 (correlation-aligned dual tap, src/dsp/reverb/PremiumSpace.h),
//     channels in phase (offset 0) so L = R input stays L = R.
//   * Polyphonic path: PvShifter (phase vocoder, peak locking, transient phase reset, 85 ms frame, latency reported).
//   * YinTracker for the monophonic effects (octaver gate, harmonizer intervals).
#pragma once

#include "core/Effect.h"
#include "dsp/filters/Biquad.h"
#include "dsp/pitch/PitchCore.h"
#include "dsp/reverb/PremiumSpace.h"
#include "dsp/utility/DelayLine.h"

namespace mfx {

/// Log-domain glide for a pitch ratio (semitones), one-pole per sample.
struct SemiGlide {
    double cur = 0, target = 0, a = 0;
    void setTime(double fs, double ms) { a = ms <= 0 ? 0.0 : std::exp(-1.0 / (fs * ms * 0.001)); }
    void snap(double s) { cur = target = s; }
    double next() { cur = target + a * (cur - target); return cur; }
};

class PitchShifterFx : public Effect {
public:
    enum P { kSemis, kCents, kEngine, kTransient, kMix, kLevel, kGlide, kNumParams };
    enum Engine { kLowLatency, kPolyHq };
    PitchShifterFx();
    const char* typeId() const override { return "pitch_shifter"; }
    const char* displayName() const override { return "Premium Pitch Shifter"; }
    const char* category() const override { return "Pitch"; }
    bool createsStereo() const override { return true; }
    int latencySamples() const override { return engine_ == kPolyHq ? pv_.latencySamples() : 0; }
    size_t memoryBytes() const { return pv_.memoryBytes(); }
protected:
    void onPrepare(const ProcessSpec& spec) override;
    void onReset() override;
    void onParametersChanged(bool immediate) override;
    void onProcess(AudioBlock& b) override;
private:
    PitchShifter td_;
    PvShifter pv_;
    DelayLine dry_;           // aligns the dry signal with the polyphonic path (its latency)
    SemiGlide semi_;
    LinearSmoothed mix_, level_;
    int engine_ = kLowLatency, xfade_ = 0, xfadeLen_ = 1;
};

class OctaverFx : public Effect {
public:
    enum P { kSub2, kSub1, kUp1, kDry, kTracking, kTone, kCharacter, kLevel, kNumParams };
    enum Character { kClean, kVintage };
    OctaverFx();
    const char* typeId() const override { return "octaver"; }
    const char* displayName() const override { return "Premium Octaver"; }
    const char* category() const override { return "Pitch"; }
    const YinTracker& tracker() const { return yin_; }
    float voicedGain() const { return gate_; }
protected:
    void onPrepare(const ProcessSpec& spec) override;
    void onReset() override;
    void onParametersChanged(bool immediate) override;
    void onProcess(AudioBlock& b) override;
private:
    PitchShifter sh_[3];      // -2, -1, +1 octave (clean character)
    YinTracker yin_;
    Biquad tone_, sub_, upHp_;
    LinearSmoothed sub2_, sub1_, up1_, dry_, level_;
    float gate_ = 0.0f, gateA_ = 0.0f, gateR_ = 0.0f, toneHz_ = 2000.0f;
    int character_ = kClean;
    // vintage: Schmitt-triggered flip-flop dividers (f/2, f/4) following the input envelope, rectifier octave up
    float env_ = 0.0f, envA_ = 0.0f, envR_ = 0.0f, lpState_ = 0.0f, lpA_ = 0.0f, hyst_ = 0.0f;
    bool high_ = false, ff1_ = false, ff2_ = false;
    int unvoiced_ = 0, holdSamples_ = 2880;
    float slow_ = 0.0f, slowA_ = 0.0f, trackHz_ = 300.0f, lpEnv_ = 0.0f;
    Biquad trackLp_[2];
};

class HarmonizerFx : public Effect {
public:
    enum P { kKey, kScale, kInterval1, kInterval2, kLevel1, kLevel2, kPan1, kPan2, kMix, kGlide, kTracking, kLevel, kNumParams };
    enum Scale { kMajor, kNaturalMinor, kHarmonicMinor, kMajorPenta, kMinorPenta, kChromatic, kNumScales };
    HarmonizerFx();
    const char* typeId() const override { return "harmonizer"; }
    const char* displayName() const override { return "Premium Harmonizer"; }
    const char* category() const override { return "Pitch"; }
    bool createsStereo() const override { return true; }
    /// Semitone offset of voice v for an input MIDI note (exposed for tests).
    static int harmonySemis(int key, int scale, int steps, int midiNote);
    double voiceSemis(int v) const { return glide_[v].cur; }
    const YinTracker& tracker() const { return yin_; }
protected:
    void onPrepare(const ProcessSpec& spec) override;
    void onReset() override;
    void onParametersChanged(bool immediate) override;
    void onProcess(AudioBlock& b) override;
private:
    PitchShifter sh_[2];
    YinTracker yin_;
    SemiGlide glide_[2];
    LinearSmoothed lv_[2], mix_, level_;
    float panL_[2] = {}, panR_[2] = {};
    int key_ = 0, scale_ = 0, steps_[2] = {2, 0}, lastNote_ = -1;
    float gate_ = 0.0f, gateA_ = 0.0f, gateR_ = 0.0f;
};

class WhammyFx : public Effect {
public:
    enum P { kExpression, kRange, kGlide, kMix, kLevel, kNumParams };
    WhammyFx();
    const char* typeId() const override { return "whammy"; }
    const char* displayName() const override { return "Premium Whammy"; }
    const char* category() const override { return "Pitch"; }
    bool createsStereo() const override { return true; }
    static double rangeSemis(int choice);
    double currentSemis() const { return semi_.cur; }
protected:
    void onPrepare(const ProcessSpec& spec) override;
    void onReset() override;
    void onParametersChanged(bool immediate) override;
    void onProcess(AudioBlock& b) override;
private:
    PitchShifter td_;
    SemiGlide semi_;
    LinearSmoothed mix_, level_;
};

class MicroPitchFx : public Effect {
public:
    enum P { kDetune, kDelayMs, kModDepth, kModRate, kWidth, kMix, kLevel, kNumParams };
    MicroPitchFx();
    const char* typeId() const override { return "micro_pitch"; }
    const char* displayName() const override { return "Premium Micro Pitch"; }
    const char* category() const override { return "Pitch"; }
    bool createsStereo() const override { return true; }
protected:
    void onPrepare(const ProcessSpec& spec) override;
    void onReset() override;
    void onParametersChanged(bool immediate) override;
    void onProcess(AudioBlock& b) override;
private:
    PitchShifter sh_[2];
    DelayLine pre_;
    LinearSmoothed detune_, delay_, depth_, width_, mix_, level_;
    double lfo_ = 0.0, lfoInc_ = 0.0;
};

} // namespace mfx
