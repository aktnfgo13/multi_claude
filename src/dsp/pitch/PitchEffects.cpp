#include "dsp/pitch/PitchEffects.h"

#include <algorithm>
#include <cmath>

namespace mfx {

namespace {
inline float finiteOr0(float x) { return std::isfinite(x) ? x : 0.0f; }
inline double semisToRatio(double s) { return std::exp2(s / 12.0); }
inline float coef(double fs, double ms) { return (float)std::exp(-1.0 / (fs * ms * 0.001)); }
} // namespace

// ================================================================================================ Pitch Shifter
PitchShifterFx::PitchShifterFx() {
    params_.add({"semitones", "Pitch", -24, 24, 7, ParamUnit::Semitones});
    params_.add({"cents", "Fine (cents)", -100, 100, 0, ParamUnit::None});
    static const char* kEng[] = {"Low Latency", "Polyphonic HQ"};
    ParamInfo e{"engine", "Engine", 0, 1, 0, ParamUnit::Choice}; e.choices = kEng; e.numChoices = 2; params_.add(e);
    params_.add({"transient", "Transient Preserve", 0, 1, 1, ParamUnit::Toggle});
    params_.add({"mix", "Mix", 0, 100, 50, ParamUnit::Percent});
    params_.add({"level_db", "Output Level", -24, 12, 0, ParamUnit::Decibels});
    params_.add({"glide_ms", "Glide", 0, 500, 20, ParamUnit::Milliseconds});
}
void PitchShifterFx::onPrepare(const ProcessSpec& s) {
    td_.prepare(s.sampleRate, 50.0); td_.setMode(PitchShifter::kV2Aligned); td_.setPhaseOffset(0.0);
    pv_.prepare(s.sampleRate, 85.0);
    dry_.prepare(pv_.latencySamples() + 8);
    mix_.reset(s.sampleRate, 0.02); level_.reset(s.sampleRate, 0.02);
    xfadeLen_ = std::max(1, (int)(0.02 * s.sampleRate));
}
void PitchShifterFx::onReset() { td_.reset(); pv_.reset(); dry_.reset(); xfade_ = 0; }
void PitchShifterFx::onParametersChanged(bool imm) {
    const double target = std::round(params_.get(kSemis)) + params_.get(kCents) / 100.0;
    semi_.setTime(spec_.sampleRate, params_.get(kGlide));
    if (imm) semi_.snap(target); else semi_.target = target;
    const int eng = params_.getInt(kEngine);
    if (eng != engine_) { engine_ = eng; td_.reset(); pv_.reset(); dry_.reset(); xfade_ = xfadeLen_; }
    pv_.setTransientReset(params_.getInt(kTransient) != 0);
    const float m = params_.get(kMix) / 100.0f, lv = dbToGain(params_.get(kLevel));
    if (imm) { mix_.setImmediate(m); level_.setImmediate(lv); } else { mix_.setTarget(m); level_.setTarget(lv); }
}
void PitchShifterFx::onProcess(AudioBlock& b) {
    float* L = b.ch[0];
    float* R = b.numChannels > 1 ? b.ch[1] : nullptr;
    const int lat = pv_.latencySamples();
    for (int i = 0; i < b.numSamples; ++i) {
        const double ratio = semisToRatio(semi_.next());
        const float xl = finiteOr0(L[i]), xr = R ? finiteOr0(R[i]) : xl;
        float wl, wr, dl = xl, dr = xr;
        if (engine_ == kPolyHq) {
            pv_.setRatio(ratio);
            wl = xl; wr = xr; pv_.process(wl, &wr);
            dry_.push(xl, 0); dry_.push(xr, 1);
            dl = dry_.readInt(lat, 0); dr = dry_.readInt(lat, 1); dry_.advance();
        } else {
            td_.setRatio(ratio);
            wl = td_.process(xl, 0); wr = td_.process(xr, 1); td_.advance();
        }
        float fade = 1.0f;
        if (xfade_ > 0) { fade = 1.0f - (float)xfade_ / (float)xfadeLen_; --xfade_; }
        const float m = mix_.next(), g = level_.next();
        L[i] = g * ((1.0f - m) * dl + fade * m * wl);
        if (R) R[i] = g * ((1.0f - m) * dr + fade * m * wr);
    }
}

// ================================================================================================ Octaver
OctaverFx::OctaverFx() {
    params_.add({"sub2", "Sub Octave 2", 0, 100, 0, ParamUnit::Percent});
    params_.add({"sub1", "Sub Octave 1", 0, 100, 70, ParamUnit::Percent});
    params_.add({"up1", "Octave Up", 0, 100, 0, ParamUnit::Percent});
    params_.add({"dry", "Dry", 0, 100, 80, ParamUnit::Percent});
    params_.add({"tracking", "Tracking", 0, 100, 50, ParamUnit::Percent});
    params_.add({"tone_hz", "Tone", 200, 8000, 2500, ParamUnit::Hertz, ParamScale::Log});
    static const char* kCh[] = {"Clean", "Vintage"};
    ParamInfo c{"character", "Character", 0, 1, 0, ParamUnit::Choice}; c.choices = kCh; c.numChoices = 2; params_.add(c);
    params_.add({"level_db", "Output Level", -24, 12, 0, ParamUnit::Decibels});
}
void OctaverFx::onPrepare(const ProcessSpec& s) {
    const double fs = s.sampleRate;
    const double ratios[3] = {0.25, 0.5, 2.0};
    for (int i = 0; i < 3; ++i) { sh_[i].prepare(fs, 40.0); sh_[i].setMode(PitchShifter::kV2Aligned); sh_[i].setPhaseOffset(0.0); sh_[i].setRatio(ratios[i]); }
    yin_.prepare(fs, 50.0f, 1300.0f, 4.0);
    for (auto* sm : {&sub2_, &sub1_, &up1_, &dry_, &level_}) sm->reset(fs, 0.02);
    holdSamples_ = (int)(0.06 * fs);
    slowA_ = coef(fs, 150.0);
    gateA_ = coef(fs, 5.0); gateR_ = coef(fs, 80.0);
    envA_ = coef(fs, 2.0); envR_ = coef(fs, 60.0);
    lpA_ = (float)std::exp(-2.0 * kPi * 350.0 / fs);
    upHp_.design(FilterType::HighPass, fs, 90.0, 0.7071);
    trackHz_ = 300.0f;
    trackLp_[0].design(FilterType::LowPass, fs, 390.0, 0.5412); trackLp_[1].design(FilterType::LowPass, fs, 390.0, 1.3066);
    sub_.design(FilterType::LowPass, fs, 900.0, 0.7071);
}
void OctaverFx::onReset() {
    for (auto& s : sh_) s.reset();
    yin_.reset(); tone_.reset(); sub_.reset(); upHp_.reset(); trackLp_[0].reset(); trackLp_[1].reset();
    gate_ = 1.0f; env_ = lpState_ = slow_ = lpEnv_ = 0.0f; high_ = ff1_ = ff2_ = false; unvoiced_ = 0;
}
void OctaverFx::onParametersChanged(bool imm) {
    auto set = [imm](LinearSmoothed& s, float v) { if (imm) s.setImmediate(v); else s.setTarget(v); };
    set(sub2_, params_.get(kSub2) / 100.0f); set(sub1_, params_.get(kSub1) / 100.0f); set(up1_, params_.get(kUp1) / 100.0f);
    set(dry_, params_.get(kDry) / 100.0f); set(level_, dbToGain(params_.get(kLevel)));
    yin_.setThreshold(0.06f + 0.0022f * params_.get(kTracking)); // 0.06 (strict) .. 0.28 (loose)
    const float t = params_.get(kTone);
    if (imm || t != toneHz_) { toneHz_ = t; tone_.design(FilterType::LowPass, spec_.sampleRate, t, 0.7071); }
    character_ = params_.getInt(kCharacter);
}
void OctaverFx::onProcess(AudioBlock& b) {
    for (int i = 0; i < b.numSamples; ++i) {
        float x = finiteOr0(b.ch[0][i]);
        if (b.numChannels > 1) x = 0.5f * (x + finiteOr0(b.ch[1][i]));
        yin_.push(x);
        // the voices play immediately (no wait for the 37 ms tracker); only a sustained "no pitch" (chords, noise,
        // silence) for > 60 ms fades them, so sub-octave garbage on chords is suppressed
        const float a = std::fabs(x);
        env_ = a + (a > env_ ? envA_ : envR_) * (env_ - a);
        slow_ = a + slowA_ * (slow_ - a);
        const bool onset = env_ > 2.5f * slow_ + 1e-4f; // new pick attack: open at once, the tracker confirms later
        if (yin_.result().voiced || onset) unvoiced_ = 0; else if (unvoiced_ < holdSamples_ + 1) ++unvoiced_;
        const float target = unvoiced_ > holdSamples_ ? 0.0f : 1.0f;
        gate_ = target + (target > gate_ ? gateA_ : gateR_) * (gate_ - target);
        float s2, s1, u1;
        if (character_ == kClean) {
            s2 = sh_[0].process(x, 0); s1 = sh_[1].process(x, 0); u1 = sh_[2].process(x, 0);
            for (auto& s : sh_) s.advance();
        } else {
            // Schmitt trigger on the low-passed input; each rising edge toggles the /2 flip-flop, its rising edge the /4.
            // The divider's low-pass follows the tracked pitch (1.3 x f0, 4th order) so the 2nd harmonic cannot
            // double-trigger it - the classic analog octaver failure on notes with a strong 2nd harmonic.
            if (yin_.result().voiced && std::fabs(yin_.result().hz - trackHz_) > 0.02f * trackHz_) {
                trackHz_ = yin_.result().hz;
                const double fc = std::clamp(1.3 * trackHz_, 40.0, 0.2 * spec_.sampleRate);
                trackLp_[0].design(FilterType::LowPass, spec_.sampleRate, fc, 0.5412); trackLp_[1].design(FilterType::LowPass, spec_.sampleRate, fc, 1.3066);
            }
            lpState_ = trackLp_[1].process(trackLp_[0].process(x, 0), 0);
            const float la = std::fabs(lpState_);
            lpEnv_ = la + (la > lpEnv_ ? envA_ : envR_) * (lpEnv_ - la); // hysteresis relative to the filtered level
            const float h = 0.3f * lpEnv_;
            if (!high_ && lpState_ > h) { high_ = true; const bool was = ff1_; ff1_ = !ff1_; if (!was) ff2_ = !ff2_; }
            else if (high_ && lpState_ < -h) high_ = false;
            s1 = sub_.process((ff1_ ? 1.0f : -1.0f) * env_, 0);
            s2 = sub_.process((ff2_ ? 1.0f : -1.0f) * env_, 1);
            u1 = upHp_.process(std::fabs(x), 0) * 1.4f;
            for (auto& s : sh_) { s.process(x, 0); s.advance(); } // keep the clean voices warm for a click-free switch
        }
        const float voices = tone_.process(gate_ * (sub2_.next() * s2 + sub1_.next() * s1 + up1_.next() * u1), 0);
        const float y = level_.next() * (dry_.next() * x + voices);
        for (int c = 0; c < b.numChannels; ++c) b.ch[c][i] = y;
    }
}

// ================================================================================================ Harmonizer
namespace {
const int kScaleNotes[HarmonizerFx::kNumScales][12] = {
    {0, 2, 4, 5, 7, 9, 11}, {0, 2, 3, 5, 7, 8, 10}, {0, 2, 3, 5, 7, 8, 11}, {0, 2, 4, 7, 9}, {0, 3, 5, 7, 10},
    {0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11}};
const int kScaleLen[HarmonizerFx::kNumScales] = {7, 7, 7, 5, 5, 12};
inline int floorDiv(int a, int n) { return a >= 0 ? a / n : -((-a + n - 1) / n); }
} // namespace

int HarmonizerFx::harmonySemis(int key, int scale, int steps, int midiNote) {
    scale = std::clamp(scale, 0, kNumScales - 1);
    const int n = kScaleLen[scale];
    const int pc = ((midiNote - key) % 12 + 12) % 12;
    int deg = 0, best = 99; // nearest scale degree (ties -> lower); an off-scale note harmonises like its neighbour
    for (int d = 0; d < n; ++d) {
        const int dist = std::min(std::abs(pc - kScaleNotes[scale][d]), 12 - std::abs(pc - kScaleNotes[scale][d]));
        if (dist < best) { best = dist; deg = d; }
    }
    const int t = deg + steps;
    const int oct = floorDiv(t, n), td = t - oct * n;
    return kScaleNotes[scale][td] + 12 * oct - kScaleNotes[scale][deg];
}

HarmonizerFx::HarmonizerFx() {
    static const char* kKeys[] = {"C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B"};
    ParamInfo k{"key", "Key", 0, 11, 0, ParamUnit::Choice}; k.choices = kKeys; k.numChoices = 12; params_.add(k);
    static const char* kSc[] = {"Major", "Natural Minor", "Harmonic Minor", "Major Pentatonic", "Minor Pentatonic", "Chromatic"};
    ParamInfo s{"scale", "Scale", 0, 5, 0, ParamUnit::Choice}; s.choices = kSc; s.numChoices = 6; params_.add(s);
    static const char* kSteps[] = {"-7", "-6", "-5", "-4", "-3", "-2", "-1", "Off", "+1", "+2", "+3", "+4", "+5", "+6", "+7"};
    ParamInfo i1{"interval1", "Voice 1 (scale steps)", 0, 14, 9, ParamUnit::Choice}; i1.choices = kSteps; i1.numChoices = 15; params_.add(i1);
    ParamInfo i2{"interval2", "Voice 2 (scale steps)", 0, 14, 7, ParamUnit::Choice}; i2.choices = kSteps; i2.numChoices = 15; params_.add(i2);
    params_.add({"level1", "Voice 1 Level", 0, 100, 80, ParamUnit::Percent});
    params_.add({"level2", "Voice 2 Level", 0, 100, 80, ParamUnit::Percent});
    params_.add({"pan1", "Voice 1 Pan", -100, 100, -40, ParamUnit::Percent});
    params_.add({"pan2", "Voice 2 Pan", -100, 100, 40, ParamUnit::Percent});
    params_.add({"mix", "Mix", 0, 100, 50, ParamUnit::Percent});
    params_.add({"glide_ms", "Glide", 0, 200, 25, ParamUnit::Milliseconds});
    params_.add({"tracking", "Tracking", 0, 100, 50, ParamUnit::Percent});
    params_.add({"level_db", "Output Level", -24, 12, 0, ParamUnit::Decibels});
}
void HarmonizerFx::onPrepare(const ProcessSpec& s) {
    for (auto& v : sh_) { v.prepare(s.sampleRate, 40.0); v.setMode(PitchShifter::kV2Aligned); v.setPhaseOffset(0.0); }
    yin_.prepare(s.sampleRate, 60.0f, 1300.0f, 4.0);
    for (auto* sm : {&lv_[0], &lv_[1], &mix_, &level_}) sm->reset(s.sampleRate, 0.02);
    gateA_ = coef(s.sampleRate, 5.0); gateR_ = coef(s.sampleRate, 120.0);
}
void HarmonizerFx::onReset() { for (auto& v : sh_) v.reset(); yin_.reset(); lastNote_ = -1; gate_ = 0.0f; for (auto& g : glide_) g.snap(0); }
void HarmonizerFx::onParametersChanged(bool imm) {
    key_ = params_.getInt(kKey); scale_ = params_.getInt(kScale);
    steps_[0] = params_.getInt(kInterval1) - 7; steps_[1] = params_.getInt(kInterval2) - 7;
    for (int v = 0; v < 2; ++v) {
        glide_[v].setTime(spec_.sampleRate, params_.get(kGlide));
        const float pan = params_.get(v ? kPan2 : kPan1) / 100.0f, a = (pan + 1.0f) * 0.25f * (float)kPi;
        panL_[v] = std::cos(a); panR_[v] = std::sin(a);
        const float l = steps_[v] == 0 ? 0.0f : params_.get(v ? kLevel2 : kLevel1) / 100.0f;
        if (imm) lv_[v].setImmediate(l); else lv_[v].setTarget(l);
        if (lastNote_ >= 0) glide_[v].target = harmonySemis(key_, scale_, steps_[v], lastNote_);
    }
    yin_.setThreshold(0.06f + 0.0022f * params_.get(kTracking));
    const float m = params_.get(kMix) / 100.0f, g = dbToGain(params_.get(kLevel));
    if (imm) { mix_.setImmediate(m); level_.setImmediate(g); } else { mix_.setTarget(m); level_.setTarget(g); }
}
void HarmonizerFx::onProcess(AudioBlock& b) {
    float* L = b.ch[0];
    float* R = b.numChannels > 1 ? b.ch[1] : nullptr;
    for (int i = 0; i < b.numSamples; ++i) {
        const float xl = finiteOr0(L[i]), xr = R ? finiteOr0(R[i]) : xl, x = 0.5f * (xl + xr);
        if (yin_.push(x) && yin_.result().voiced) {
            const int note = (int)std::lround(69.0 + 12.0 * std::log2(yin_.result().hz / 440.0));
            if (note != lastNote_) {
                const bool first = lastNote_ < 0;
                lastNote_ = note;
                for (int v = 0; v < 2; ++v) {
                    const double t = harmonySemis(key_, scale_, steps_[v], note);
                    if (first) glide_[v].snap(t); else glide_[v].target = t;
                }
            }
        }
        const float target = yin_.result().voiced ? 1.0f : 0.0f;
        gate_ = target + (target > gate_ ? gateA_ : gateR_) * (gate_ - target);
        float hl = 0.0f, hr = 0.0f;
        for (int v = 0; v < 2; ++v) {
            sh_[v].setRatio(semisToRatio(glide_[v].next()));
            const float y = sh_[v].process(x, 0) * lv_[v].next() * gate_;
            sh_[v].advance();
            hl += panL_[v] * y; hr += panR_[v] * y;
        }
        const float m = mix_.next(), g = level_.next();
        const float dg = std::min(1.0f, 2.0f * (1.0f - m)), wg = std::min(1.0f, 2.0f * m);
        L[i] = g * (dg * xl + wg * hl);
        if (R) R[i] = g * (dg * xr + wg * hr);
    }
}

// ================================================================================================ Whammy
namespace { const double kWhammySemis[] = {12, 24, -12, -24, 7, 5, -5, -7}; }
double WhammyFx::rangeSemis(int c) { return kWhammySemis[std::clamp(c, 0, 7)]; }
WhammyFx::WhammyFx() {
    params_.add({"expression", "Expression", 0, 100, 0, ParamUnit::Percent});
    static const char* kR[] = {"+1 Oct", "+2 Oct", "-1 Oct", "-2 Oct", "+5th", "+4th", "-4th", "-5th"};
    ParamInfo r{"range", "Range", 0, 7, 0, ParamUnit::Choice}; r.choices = kR; r.numChoices = 8; params_.add(r);
    params_.add({"glide_ms", "Glide", 0, 500, 30, ParamUnit::Milliseconds});
    params_.add({"mix", "Mix", 0, 100, 100, ParamUnit::Percent});
    params_.add({"level_db", "Output Level", -24, 12, 0, ParamUnit::Decibels});
}
void WhammyFx::onPrepare(const ProcessSpec& s) {
    td_.prepare(s.sampleRate, 40.0); td_.setMode(PitchShifter::kV2Aligned); td_.setPhaseOffset(0.0);
    mix_.reset(s.sampleRate, 0.02); level_.reset(s.sampleRate, 0.02);
}
void WhammyFx::onReset() { td_.reset(); }
void WhammyFx::onParametersChanged(bool imm) {
    const double t = rangeSemis(params_.getInt(kRange)) * params_.get(kExpression) / 100.0;
    semi_.setTime(spec_.sampleRate, std::max(1.0f, params_.get(kGlide))); // >= 1 ms: never a step in pitch
    if (imm) semi_.snap(t); else semi_.target = t;
    const float m = params_.get(kMix) / 100.0f, g = dbToGain(params_.get(kLevel));
    if (imm) { mix_.setImmediate(m); level_.setImmediate(g); } else { mix_.setTarget(m); level_.setTarget(g); }
}
void WhammyFx::onProcess(AudioBlock& b) {
    float* L = b.ch[0];
    float* R = b.numChannels > 1 ? b.ch[1] : nullptr;
    for (int i = 0; i < b.numSamples; ++i) {
        td_.setRatio(semisToRatio(semi_.next()));
        const float xl = finiteOr0(L[i]), xr = R ? finiteOr0(R[i]) : xl;
        const float wl = td_.process(xl, 0), wr = td_.process(xr, 1);
        td_.advance();
        const float m = mix_.next(), g = level_.next();
        L[i] = g * ((1.0f - m) * xl + m * wl);
        if (R) R[i] = g * ((1.0f - m) * xr + m * wr);
    }
}

// ================================================================================================ Micro Pitch
MicroPitchFx::MicroPitchFx() {
    params_.add({"detune_cents", "Detune (cents)", 0, 50, 9, ParamUnit::None});
    params_.add({"delay_ms", "Delay", 0, 30, 10, ParamUnit::Milliseconds});
    params_.add({"mod_depth", "Mod Depth (cents)", 0, 20, 3, ParamUnit::None});
    params_.add({"mod_rate_hz", "Mod Rate", 0.05f, 3.0f, 0.4f, ParamUnit::Hertz, ParamScale::Log});
    params_.add({"width", "Width", 0, 100, 100, ParamUnit::Percent});
    params_.add({"mix", "Mix", 0, 100, 50, ParamUnit::Percent});
    params_.add({"level_db", "Output Level", -24, 12, 0, ParamUnit::Decibels});
}
void MicroPitchFx::onPrepare(const ProcessSpec& s) {
    for (auto& v : sh_) { v.prepare(s.sampleRate, 25.0); v.setMode(PitchShifter::kV2Aligned); v.setPhaseOffset(0.0); }
    pre_.prepare((int)(0.032 * s.sampleRate) + 8);
    for (auto* sm : {&detune_, &delay_, &depth_, &width_, &mix_, &level_}) sm->reset(s.sampleRate, 0.05);
}
void MicroPitchFx::onReset() { for (auto& v : sh_) v.reset(); pre_.reset(); lfo_ = 0.0; }
void MicroPitchFx::onParametersChanged(bool imm) {
    auto set = [imm](LinearSmoothed& s, float v) { if (imm) s.setImmediate(v); else s.setTarget(v); };
    set(detune_, params_.get(kDetune)); set(delay_, params_.get(kDelayMs) * 0.001f * (float)spec_.sampleRate);
    set(depth_, params_.get(kModDepth)); set(width_, params_.get(kWidth) / 100.0f);
    set(mix_, params_.get(kMix) / 100.0f); set(level_, dbToGain(params_.get(kLevel)));
    lfoInc_ = params_.get(kModRate) / spec_.sampleRate;
}
void MicroPitchFx::onProcess(AudioBlock& b) {
    float* L = b.ch[0];
    float* R = b.numChannels > 1 ? b.ch[1] : nullptr;
    for (int i = 0; i < b.numSamples; ++i) {
        const float xl = finiteOr0(L[i]), xr = R ? finiteOr0(R[i]) : xl;
        lfo_ += lfoInc_; lfo_ -= std::floor(lfo_);
        const double m = depth_.next() * std::sin(2.0 * kPi * lfo_), d = detune_.next();
        sh_[0].setRatio(std::exp2(-(d + m) / 1200.0));
        sh_[1].setRatio(std::exp2((d + m) / 1200.0));
        // short pre-delay (L full, R 70 %) before the detuned voices: Haas-style width without static combs
        const float dly = delay_.next();
        pre_.push(xl, 0); pre_.push(xr, 1);
        const float pl = dly > 0.5f ? pre_.read(dly, 0) : xl, pr = dly > 0.5f ? pre_.read(0.7f * dly, 1) : xr;
        pre_.advance();
        float wl = sh_[0].process(pl, 0), wr = sh_[1].process(pr, 0);
        sh_[0].advance(); sh_[1].advance();
        const float w = width_.next(), mid = 0.5f * (wl + wr), side = 0.5f * (wl - wr) * w;
        wl = mid + side; wr = mid - side;
        const float mx = mix_.next(), g = level_.next();
        const float dg = std::min(1.0f, 2.0f * (1.0f - mx)), wg = std::min(1.0f, 2.0f * mx);
        L[i] = g * (dg * xl + wg * wl);
        if (R) R[i] = g * (dg * xr + wg * wr);
    }
}

} // namespace mfx
