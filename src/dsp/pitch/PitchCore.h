// Shared pitch building blocks (v0.10). Real-time safe: all memory is sized in prepare().
//
//  * PvShifter   - phase-vocoder pitch shifter for polyphonic material (Laroche & Dolson 1999 peak shifting):
//                  per frame the spectral peaks are found, each peak's region of influence is moved to the
//                  shifted frequency and rotated so its phase advances at the new frequency ("identity phase
//                  locking": every bin of a region gets the same rotation, keeping the partial's shape).
//                  Peaks / instantaneous frequencies are taken from the mid signal and the same rotations are
//                  applied to both channels, so the inter-channel phase is preserved. Optional transient
//                  handling resets the accumulated rotations on onset frames (sharper attacks, no phasiness).
//                  Latency: frame length N (about 43 ms at 48 kHz) - reported by the effects.
//  * YinTracker  - real-time YIN on a decimated signal (about 12 kHz), absolute threshold + parabolic refinement,
//                  octave-jump guard and hysteresis. Fixed buffers, one analysis per hop.
//  * The low-latency time-domain path is the existing PitchShifter (v2 aligned, src/dsp/reverb/PremiumSpace.h).
#pragma once

#include <complex>
#include <vector>

#include "dsp/fft/FFT.h"

namespace mfx {

class PvShifter {
public:
    /// frameMs ~ 43 -> N = 2048 at 48 kHz (power of two nearest to frameMs). hop = N / 4.
    void prepare(double fs, double frameMs = 43.0);
    void reset();
    void setRatio(double r) { ratio_ = r; }
    void setTransientReset(bool on) { transient_ = on; }
    void setPhaseLocking(bool on) { lock_ = on; }
    /// Processes one stereo (or mono: r == nullptr) sample pair in place.
    void process(float& l, float* r);
    int latencySamples() const { return n_; }
    int frameSize() const { return n_; }
    size_t memoryBytes() const;
private:
    void frame();
    double fs_ = 48000, ratio_ = 1.0;
    bool transient_ = true, lock_ = true;
    int n_ = 2048, hop_ = 512, pos_ = 0, half_ = 1025;
    FFT fft_;
    std::vector<float> win_, inL_, inR_, outL_, outR_, frameBuf_;
    std::vector<std::complex<float>> xl_, xr_, xm_, yl_, yr_, scratch_;
    std::vector<float> mag_, prevPhase_, instW_;
    std::vector<int> peaks_, prevPeaks_;
    std::vector<double> rot_, prevRot_;
    std::vector<float> lastMag_;
    int inCount_ = 0, nPrevPeaks_ = 0;
    double olaGain_ = 1.0;
    float prevFlux_ = 0.0f, fluxAvg_ = 0.0f;
    bool firstFrame_ = true;
};

class YinTracker {
public:
    struct Result { bool voiced = false; float hz = 0.0f; float clarity = 0.0f; };
    /// minHz >= 40, maxHz <= 1600. Analyses every hopMs.
    void prepare(double fs, float minHz = 60.0f, float maxHz = 1200.0f, double hopMs = 5.0);
    void reset();
    void setThreshold(float t) { thr_ = t; }
    /// Feed one sample; returns true when a new estimate was produced.
    bool push(float x);
    const Result& result() const { return res_; }
    /// Analysis latency: window length (samples at the input rate).
    int latencySamples() const { return win_ * dec_; }
private:
    void analyse();
    int dec_ = 4, decCount_ = 0, win_ = 400, tauMin_ = 10, tauMax_ = 200, hop_ = 60, hopCount_ = 0, w_ = 0;
    double fsd_ = 12000;
    float acc_ = 0.0f, thr_ = 0.15f, lp1_ = 0.0f, lp2_ = 0.0f, lpA_ = 0.5f;
    std::vector<float> ring_, frame_, d_, cmnd_;
    Result res_;
    float lastHz_ = 0.0f;
    int unvoicedRun_ = 0, unconfirmed_ = 0, stable_ = 0;
    double prevEnergy_ = 0.0;
};

} // namespace mfx
