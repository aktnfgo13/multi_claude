#include "dsp/cabinet/Cabinet.h"

#include "dsp/utility/Resample.h"
#include "platform/WavFile.h"

#include <cstdio>
#include <cstdlib>

namespace mfx {

static const char* kSources[] = {"Built-in Sim", "User IR"};
static const char* kSimModels[] = {"4x12 Closed", "2x12 Open", "1x12 Combo"};

Cabinet::Cabinet() {
    for (auto& r : retired_) r.store(nullptr);
    ParamInfo s{"source", "Source", 0, 1, 0, ParamUnit::Choice}; s.choices = kSources; s.numChoices = 2;
    params_.add(s);
    ParamInfo m{"sim_model", "Sim Model", 0, 2, 0, ParamUnit::Choice}; m.choices = kSimModels; m.numChoices = 3;
    params_.add(m);
    params_.add({"low_cut_hz", "Low Cut", 20, 500, 60, ParamUnit::Hertz, ParamScale::Log});
    params_.add({"high_cut_hz", "High Cut", 2000, 20000, 12000, ParamUnit::Hertz, ParamScale::Log});
    params_.add({"ir_level_db", "IR Level", -24, 24, 0, ParamUnit::Decibels});
    params_.add({"mix", "IR Mix", 0, 100, 100, ParamUnit::Percent});
    params_.add({"normalize", "Normalize", 0, 1, 1, ParamUnit::Toggle});
    static const char* const kIrModes[] = {"Legacy (v0.10)", "Rate-consistent (v0.11)"};
    ParamInfo im{"ir_mode", "IR Processing", 0, 1, 1, ParamUnit::Choice}; im.choices = kIrModes; im.numChoices = 2;
    params_.add(im); // appended (R6): saves without it load as Legacy -> unchanged sound
    static const char* const kIrCh[] = {"First channel (v0.11)", "Stereo L/R (v0.12)"};
    ParamInfo ic{"ir_channels", "IR Channels", 0, 1, 1, ParamUnit::Choice}; ic.choices = kIrCh; ic.numChoices = 2;
    params_.add(ic); // appended: saves without it use the first channel only (as before); mono IRs are unaffected
}

Cabinet::~Cabinet() {
    delete active_;
    delete pending_.load();
    for (auto& r : retired_) delete r.load();
}

void Cabinet::freeRetired() {
    for (auto& r : retired_) delete r.exchange(nullptr);
}

void Cabinet::collectGarbage() { // message thread (plug-in timer / engine housekeeping)
    freeRetired();
    // v0.11: Normalize / IR Processing changes take effect without reloading the IR (kernel rebuilt here,
    // never on the audio thread). Before, a changed Normalize switch only applied at the next IR load.
    if (prepared_ && !rawIr_.empty() && (params_.getInt(kNormalize) != pubNormalize_ || params_.getInt(kIrMode) != pubMode_
                                         || (!rawIrR_.empty() && params_.getInt(kIrChannels) != pubChannels_)))
        publishKernel();
}

bool Cabinet::loadIR(const std::vector<float>& ir, double irSampleRate, const std::string& name) {
    if (ir.empty() || irSampleRate <= 0) return false;
    rawIr_ = ir;
    rawIrR_.clear(); // mono IR (loadIRStereo / loadIRFile set the second channel after this)
    rawSr_ = irSampleRate;
    irName_ = name;
    irPath_.clear(); // in-memory IR: no file reference (loadIRFile sets path and hash after this)
    irHash_ = 0;
    if (prepared_) publishKernel();
    return true;
}

bool Cabinet::loadIRStereo(const std::vector<float>& left, const std::vector<float>& right, double irSampleRate,
                           const std::string& name) {
    if (left.empty() || right.size() != left.size() || irSampleRate <= 0) return false;
    rawIr_ = left;
    rawIrR_ = right;
    rawSr_ = irSampleRate;
    irName_ = name;
    irPath_.clear();
    irHash_ = 0;
    if (prepared_) publishKernel();
    return true;
}

bool Cabinet::loadIRFile(const std::string& path, std::string* error) {
    WavData w;
    if (!readWav(path, w, error)) return false;
    if (w.numFrames() == 0) { if (error) *error = "empty IR"; return false; }
    const auto slash = path.find_last_of("/\\");
    const std::string shortName = slash == std::string::npos ? path : path.substr(slash + 1);
    const bool stereo = w.channels.size() >= 2 && w.channels[1].size() == w.channels[0].size() && w.channels[1] != w.channels[0];
    if (!(stereo ? loadIRStereo(w.channels[0], w.channels[1], w.sampleRate, shortName) : loadIR(w.channels[0], w.sampleRate, shortName))) {
        if (error) *error = "invalid IR";
        return false;
    }
    irPath_ = path;
    irHash_ = hashSamples(w.channels[0]);
    unresolvedState_.clear();
    return true;
}

uint64_t Cabinet::hashSamples(const std::vector<float>& x) {
    uint64_t h = 1469598103934665603ull;
    const auto* b = reinterpret_cast<const unsigned char*>(x.data());
    for (size_t i = 0; i < x.size() * sizeof(float); ++i) { h ^= b[i]; h *= 1099511628211ull; }
    return h;
}

std::string Cabinet::getExtraState() const {
    if (irPath_.empty()) return unresolvedState_; // nothing loaded from a file (keep an unresolved reference)
    char hash[17];
    std::snprintf(hash, sizeof(hash), "%016llx", (unsigned long long)irHash_);
    char sr[32];
    std::snprintf(sr, sizeof(sr), "%.17g", rawSr_);
    return std::string("mfx-ir:1\npath=") + irPath_ + "\nfile=" + irName_ + "\nfnv64=" + hash + "\nsample_rate=" + sr +
           "\nframes=" + std::to_string(rawIr_.size());
}

bool Cabinet::setExtraState(const std::string& state, std::string* error) {
    return setExtraStateWithContext(state, StateContext{}, error);
}

namespace {
struct IrRef { std::string path, file; uint64_t hash = 0; bool hasHash = false; };
IrRef parseIrRef(const std::string& state) {
    IrRef r;
    if (state.rfind("mfx-ir:", 0) != 0) { // legacy: plain path
        r.path = state;
    } else {
        size_t pos = 0;
        while (pos < state.size()) {
            size_t e = state.find('\n', pos);
            if (e == std::string::npos) e = state.size();
            const std::string line = state.substr(pos, e - pos);
            const size_t eq = line.find('=');
            if (eq != std::string::npos) {
                const std::string k = line.substr(0, eq), v = line.substr(eq + 1);
                if (k == "path") r.path = v;
                else if (k == "file") r.file = v;
                else if (k == "fnv64") { r.hash = std::strtoull(v.c_str(), nullptr, 16); r.hasHash = true; }
            }
            pos = e + 1;
        }
    }
    if (r.file.empty()) {
        const auto slash = r.path.find_last_of("/\\");
        r.file = slash == std::string::npos ? r.path : r.path.substr(slash + 1);
    }
    return r;
}
} // namespace

bool Cabinet::setExtraStateWithContext(const std::string& state, const StateContext& ctx, std::string* error) {
    if (state.empty()) return true;
    const IrRef ref = parseIrRef(state);
    // candidates: saved path, then <dir>/<file>, <dir>/ir/<file>, <dir>/IR/<file> for every search dir
    std::vector<std::string> cands;
    if (!ref.path.empty()) cands.push_back(ref.path);
    for (const auto& d : ctx.searchDirs) {
        if (d.empty() || ref.file.empty()) continue;
        const std::string base = (d.back() == '/' || d.back() == '\\') ? d : d + "/";
        cands.push_back(base + ref.file);
        cands.push_back(base + "ir/" + ref.file);
        cands.push_back(base + "IR/" + ref.file);
    }
    std::string firstMismatch;
    for (const auto& c : cands) {
        WavData w;
        if (!readWav(c, w, nullptr) || w.numFrames() == 0) continue;
        if (!ref.hasHash || hashSamples(w.channels[0]) == ref.hash) return loadIRFile(c, error);
        if (firstMismatch.empty()) firstMismatch = c;
    }
    if (!firstMismatch.empty()) { // same name but different content: load it, but say so
        if (ctx.warnings) ctx.warnings->push_back("cabinet: IR '" + ref.file + "' found at '" + firstMismatch +
                                                  "' but its content differs from the saved IR");
        return loadIRFile(firstMismatch, error);
    }
    // not found: keep the reference (re-saving keeps it), fall back to the built-in cabinet simulation
    unresolvedState_ = state;
    if (error) *error = "IR file not found: '" + ref.file + "' (built-in cabinet simulation is used until it is found)";
    return false;
}

void Cabinet::publishKernel() {
    freeRetired();
    const size_t maxLen = (size_t)(kMaxIrSeconds * spec_.sampleRate);
    pubNormalize_ = params_.getInt(kNormalize);
    pubMode_ = params_.getInt(kIrMode);
    pubChannels_ = params_.getInt(kIrChannels);
    const bool v11 = pubMode_ == kIrRateConsistent;
    const bool stereo = pubChannels_ == kIrStereo && !rawIrR_.empty();
    auto prepareChannel = [&](const std::vector<float>& raw) {
        std::vector<float> ir = resampleOffline(raw, rawSr_, spec_.sampleRate);
        if (ir.size() > maxLen) {
            ir.resize(maxLen);
            if (v11) { // 10 ms raised-cosine fade at the 2 s cut (Legacy: hard cut, a step in long tails)
                const size_t f = std::min(maxLen, (size_t)(0.01 * spec_.sampleRate));
                for (size_t i = 0; i < f; ++i) ir[maxLen - f + i] *= (float)(0.5 + 0.5 * std::cos(3.14159265358979323846 * (i + 1) / (double)f));
            }
        }
        if (v11 && rawSr_ != spec_.sampleRate) {
            // Rate-consistent: a resampled IR keeps its sample values, so its convolution gain scales with srOut/srIn
            // (Legacy: +0.74 dB for a 44.1 kHz IR in a 48 kHz session, -6.02 dB for a 96 kHz IR). Compensate.
            const float g = (float)(rawSr_ / spec_.sampleRate);
            for (auto& v : ir) v *= g;
        }
        return ir;
    };
    auto energy = [](const std::vector<float>& x) { double e = 0.0; for (float v : x) e += (double)v * v; return e; };
    std::vector<float> ir = prepareChannel(rawIr_), irR;
    if (stereo) irR = prepareChannel(rawIrR_);
    if (pubNormalize_) {
        // Legacy: unit energy at the session rate -> in-band gain grows with sqrt(fs) (+3 dB at 96 vs 48 kHz).
        // Rate-consistent: energy 48000 / fs, i.e. the same in-band gain at every session rate (48 kHz unchanged).
        // Stereo: one gain for both channels from the mean energy (keeps the L/R balance of the file).
        const double target = v11 ? 48000.0 / spec_.sampleRate : 1.0;
        const double e = stereo ? 0.5 * (energy(ir) + energy(irR)) : energy(ir);
        if (e > 0.0) {
            const float s = (float)std::sqrt(target / e);
            for (auto& v : ir) v *= s;
            for (auto& v : irR) v *= s;
        }
    }
    auto k = ConvolutionKernel::build(ir.data(), (int)ir.size());
    if (stereo) k->right = ConvolutionKernel::build(irR.data(), (int)irR.size());
    delete pending_.exchange(k.release()); // replaces a not-yet-consumed kernel (message thread owns it)
}

void Cabinet::bindKernel(const ConvolutionKernel* k) { // audio thread (or not running)
    conv_[0].setKernel(k);
    for (int c = 1; c < kMaxChannels; ++c) conv_[c].setKernel(k && k->right ? k->right.get() : k);
    stereoActive_.store(k != nullptr && k->right != nullptr, std::memory_order_relaxed);
}

void Cabinet::prepareDsp(const ProcessSpec& spec) {
    for (auto& c : conv_) c.prepare((int)(kMaxIrSeconds * spec.sampleRate));
    fadeStep_ = (float)(1.0 / (0.005 * spec.sampleRate));
    // re-prepare with a new sample rate: rebuild the kernel synchronously (not running)
    delete active_; active_ = nullptr;
    bindKernel(nullptr);
    delete pending_.exchange(nullptr);
    prepared_ = true;
    if (!rawIr_.empty()) {
        publishKernel();
        active_ = pending_.exchange(nullptr);
        bindKernel(active_);
    }
}

void Cabinet::resetDsp() {
    for (auto& c : conv_) c.reset();
    lowCut_.reset(); highCut_.reset();
    for (auto& s : sim_) s.reset();
    fadeState_ = 0; fade_ = 1.0f;
}

void Cabinet::updateDsp() {
    const double fs = spec_.sampleRate;
    lowCut_.design(FilterType::HighPass, fs, p(kLowCut), 0.7071);
    highCut_.design(FilterType::LowPass, fs, std::min((double)p(kHighCut), 0.45 * fs), 0.7071);
    level_ = dbToGain(p(kIrLevel));
    mix_ = p(kMix) / 100.0f;
    // Built-in cabinet: speaker resonance, cone break-up peaks, enclosure notch, steep top roll-off
    const int m = pi(kSimModel);
    simCount_ = 6;
    if (m == 0) {        // closed back 4x12: tight low resonance, strong low-mids, presence peak
        sim_[0].design(FilterType::HighPass, fs, 75, 1.1);
        sim_[1].design(FilterType::Peak, fs, 110, 1.4, 4.0);
        sim_[2].design(FilterType::Peak, fs, 420, 1.2, -4.5);
        sim_[3].design(FilterType::Peak, fs, 2400, 1.6, 5.0);
        sim_[4].design(FilterType::LowPass, fs, 5200, 0.9);
        sim_[5].design(FilterType::LowPass, fs, 7000, 0.6);
    } else if (m == 1) { // open back 2x12: less low end, airier upper mids
        sim_[0].design(FilterType::HighPass, fs, 95, 0.7);
        sim_[1].design(FilterType::Peak, fs, 140, 1.0, 2.0);
        sim_[2].design(FilterType::Peak, fs, 600, 1.0, -2.5);
        sim_[3].design(FilterType::Peak, fs, 3000, 1.4, 4.0);
        sim_[4].design(FilterType::LowPass, fs, 6200, 0.8);
        sim_[5].design(FilterType::LowPass, fs, 8500, 0.6);
    } else {             // 1x12 combo: boxy mids, earlier roll-off
        sim_[0].design(FilterType::HighPass, fs, 110, 0.8);
        sim_[1].design(FilterType::Peak, fs, 180, 1.2, 2.5);
        sim_[2].design(FilterType::Peak, fs, 900, 1.0, 2.0);
        sim_[3].design(FilterType::Peak, fs, 2000, 1.8, 3.0);
        sim_[4].design(FilterType::LowPass, fs, 4800, 0.9);
        sim_[5].design(FilterType::LowPass, fs, 6500, 0.6);
    }
}

void Cabinet::processSub(AudioBlock& b) {
    // kernel hand-over (lock free)
    if (fadeState_ == 0 && pending_.load(std::memory_order_acquire) != nullptr) fadeState_ = 1;
    const bool useIr = pi(kSource) == 1;
    const bool lowCutOn = p(kLowCut) > 20.5f, highCutOn = p(kHighCut) < 19900.0f;
    for (int i = 0; i < b.numSamples; ++i) {
        if (fadeState_ == 1) {
            fade_ -= fadeStep_;
            if (fade_ <= 0.0f) {
                fade_ = 0.0f;
                ConvolutionKernel* k = pending_.exchange(nullptr, std::memory_order_acq_rel);
                if (k) {
                    ConvolutionKernel* old = active_;
                    active_ = k;
                    bindKernel(active_);
                    if (old) {
                        bool stored = false;
                        for (auto& r : retired_) {
                            ConvolutionKernel* expected = nullptr;
                            if (r.compare_exchange_strong(expected, old)) { stored = true; break; }
                        }
                        if (!stored) { // retire list full (GC not run): undo swap, retry next block
                            active_ = old;
                            bindKernel(old);
                            ConvolutionKernel* expected = nullptr;
                            if (!pending_.compare_exchange_strong(expected, k)) retired_[kRetired - 1].store(k); // never freed on audio thread
                        }
                    }
                }
                fadeState_ = 2;
            }
        } else if (fadeState_ == 2) {
            fade_ += fadeStep_;
            if (fade_ >= 1.0f) { fade_ = 1.0f; fadeState_ = 0; }
        }
        for (int c = 0; c < b.numChannels; ++c) {
            const float x = b.ch[c][i];
            float w;
            if (useIr && active_) w = conv_[c].process(x) * level_;
            else {
                w = x;
                for (int s = 0; s < simCount_; ++s) w = sim_[s].process(w, c);
                w *= level_;
            }
            if (lowCutOn) w = lowCut_.process(w, c);   // extreme positions = true bypass
            if (highCutOn) w = highCut_.process(w, c);
            const float y = x + mix_ * (w - x);
            b.ch[c][i] = y * (useIr ? fade_ : 1.0f);
        }
    }
}

} // namespace mfx
