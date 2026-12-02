#include "dsp/pitch/PitchCore.h"

#include <algorithm>
#include <cmath>

namespace mfx {

namespace {
constexpr double kTwoPi = 6.283185307179586;
inline double princarg(double p) { return p - kTwoPi * std::floor(p / kTwoPi + 0.5); }
}

// ================================================================================================ PvShifter
void PvShifter::prepare(double fs, double frameMs) {
    fs_ = fs;
    int n = 256;
    while (n < fs * frameMs * 0.001 * 0.75) n *= 2; // nearest power of two (2048 at 44.1 / 48 kHz, 4096 at 96 kHz)
    n_ = n; hop_ = n / 4; half_ = n / 2 + 1;
    fft_.prepare(n_);
    win_.assign((size_t)n_, 0.0f);
    double s = 0;
    for (int i = 0; i < n_; ++i) { win_[(size_t)i] = (float)(0.5 - 0.5 * std::cos(kTwoPi * i / n_)); s += (double)win_[(size_t)i] * win_[(size_t)i]; }
    olaGain_ = hop_ / s; // Hann analysis x Hann synthesis, hop N/4 -> constant 1.5 overlap -> normalise
    for (auto* v : {&inL_, &inR_, &outL_, &outR_, &frameBuf_}) v->assign((size_t)n_, 0.0f);
    for (auto* v : {&xl_, &xr_, &xm_, &yl_, &yr_}) v->assign((size_t)half_, {0.0f, 0.0f});
    scratch_.assign((size_t)n_, {0.0f, 0.0f});
    mag_.assign((size_t)half_, 0.0f); prevPhase_.assign((size_t)half_, 0.0f); instW_.assign((size_t)half_, 0.0f); lastMag_.assign((size_t)half_, 0.0f);
    peaks_.assign((size_t)half_, 0); prevPeaks_.assign((size_t)half_, 0);
    rot_.assign((size_t)half_, 0.0); prevRot_.assign((size_t)half_, 0.0);
    reset();
}

void PvShifter::reset() {
    std::fill(inL_.begin(), inL_.end(), 0.0f); std::fill(inR_.begin(), inR_.end(), 0.0f);
    std::fill(outL_.begin(), outL_.end(), 0.0f); std::fill(outR_.begin(), outR_.end(), 0.0f);
    std::fill(prevPhase_.begin(), prevPhase_.end(), 0.0f); std::fill(lastMag_.begin(), lastMag_.end(), 0.0f);
    std::fill(prevRot_.begin(), prevRot_.end(), 0.0);
    pos_ = 0; inCount_ = 0; prevFlux_ = fluxAvg_ = 0.0f; firstFrame_ = true;
    nPrevPeaks_ = 0;
}

size_t PvShifter::memoryBytes() const {
    return (inL_.size() * 5 + win_.size() + mag_.size() * 4) * sizeof(float) + (xl_.size() * 5 + scratch_.size()) * sizeof(std::complex<float>)
         + (peaks_.size() * 2) * sizeof(int) + (rot_.size() * 2) * sizeof(double);
}

void PvShifter::process(float& l, float* r) {
    const float xl = std::isfinite(l) ? l : 0.0f, xr = r ? (std::isfinite(*r) ? *r : 0.0f) : 0.0f;
    inL_[(size_t)pos_] = xl; inR_[(size_t)pos_] = xr;
    pos_ = (pos_ + 1) % n_;
    l = outL_[(size_t)inCount_];
    if (r) *r = outR_[(size_t)inCount_];
    if (++inCount_ == hop_) { inCount_ = 0; frame(); }
}

void PvShifter::frame() {
    const bool stereo = true;
    // ---- analysis (oldest sample first)
    for (int i = 0; i < n_; ++i) frameBuf_[(size_t)i] = inL_[(size_t)((pos_ + i) % n_)] * win_[(size_t)i];
    fft_.forwardReal(frameBuf_.data(), xl_.data(), scratch_.data());
    for (int i = 0; i < n_; ++i) frameBuf_[(size_t)i] = inR_[(size_t)((pos_ + i) % n_)] * win_[(size_t)i];
    fft_.forwardReal(frameBuf_.data(), xr_.data(), scratch_.data());
    (void)stereo;
    float mx = 0.0f; double flux = 0.0, tot = 0.0;
    for (int k = 0; k < half_; ++k) {
        xm_[(size_t)k] = xl_[(size_t)k] + xr_[(size_t)k];
        const float m = std::abs(xm_[(size_t)k]);
        mag_[(size_t)k] = m; mx = std::max(mx, m);
        flux += std::max(0.0f, m - lastMag_[(size_t)k]); tot += m;
        const double ph = std::arg(xm_[(size_t)k]);
        const double omega = kTwoPi * k / n_;
        instW_[(size_t)k] = (float)(omega + princarg(ph - prevPhase_[(size_t)k] - omega * hop_) / hop_);
        prevPhase_[(size_t)k] = (float)ph;
        lastMag_[(size_t)k] = m;
    }
    // ---- transient: relative positive spectral flux well above its running average
    const float fl = tot > 1e-9 ? (float)(flux / tot) : 0.0f;
    const bool onset = transient_ && !firstFrame_ && fl > 0.35f && fl > 2.5f * fluxAvg_;
    fluxAvg_ += 0.2f * (fl - fluxAvg_);
    firstFrame_ = false;

    std::fill(yl_.begin(), yl_.end(), std::complex<float>(0.0f, 0.0f));
    std::fill(yr_.begin(), yr_.end(), std::complex<float>(0.0f, 0.0f));
    const double r = ratio_;
    if (mx < 1e-9f || r == 1.0) { // silence or no shift: pass the spectrum through (same latency, exact reconstruction)
        if (mx >= 1e-9f) { yl_ = xl_; yr_ = xr_; }
        nPrevPeaks_ = 0;
    } else if (lock_) {
        // ---- peaks (local maxima over +-2 bins, within 80 dB of the frame maximum)
        int np = 0;
        const float floorMag = mx * 1e-4f;
        for (int k = 2; k < half_ - 2; ++k) {
            const float m = mag_[(size_t)k];
            if (m > floorMag && m > mag_[(size_t)k - 1] && m >= mag_[(size_t)k + 1] && m > mag_[(size_t)k - 2] && m >= mag_[(size_t)k + 2])
                peaks_[(size_t)np++] = k;
        }
        int j = 0; // walk previous peaks in parallel (both sorted)
        for (int p = 0; p < np; ++p) {
            const int kp = peaks_[(size_t)p];
            // region of influence: from the minimum after the previous peak to the minimum before the next one
            int a = p == 0 ? 0 : peaks_[(size_t)p - 1], b = p + 1 < np ? peaks_[(size_t)p + 1] : half_ - 1;
            if (p > 0) { int mn = a; for (int k = a; k < kp; ++k) if (mag_[(size_t)k] < mag_[(size_t)mn]) mn = k; a = mn + 1; }
            if (p + 1 < np) { int mn = kp; for (int k = kp; k < b; ++k) if (mag_[(size_t)k] < mag_[(size_t)mn]) mn = k; b = mn; }
            else b = half_ - 1;
            const double w = instW_[(size_t)kp];
            const double dw = w * (r - 1.0);
            const int dk = (int)std::lround(dw * n_ / kTwoPi);
            // phase continuity: nearest previous peak (within 3 bins) carries the accumulated rotation
            while (j + 1 < nPrevPeaks_ && std::abs(prevPeaks_[(size_t)j + 1] - kp) <= std::abs(prevPeaks_[(size_t)j] - kp)) ++j;
            double rot = 0.0;
            if (!onset && nPrevPeaks_ > 0 && std::abs(prevPeaks_[(size_t)j] - kp) <= 3) rot = prevRot_[(size_t)j];
            rot = princarg(rot + dw * hop_);
            if (onset) rot = 0.0; // transient: keep the analysis phases (sharp attack, no smearing)
            rot_[(size_t)p] = rot;
            const std::complex<float> e((float)std::cos(rot), (float)std::sin(rot));
            for (int k = a; k <= b; ++k) {
                const int kk = k + dk;
                if (kk < 1 || kk >= half_ - 1) continue;
                yl_[(size_t)kk] += xl_[(size_t)k] * e;
                yr_[(size_t)kk] += xr_[(size_t)k] * e;
            }
        }
        for (int p = 0; p < np; ++p) { prevPeaks_[(size_t)p] = peaks_[(size_t)p]; prevRot_[(size_t)p] = rot_[(size_t)p]; }
        nPrevPeaks_ = np;
    } else {
        // ---- reference: no phase locking - every bin moved and rotated on its own (classic phase vocoder)
        for (int k = 1; k < half_ - 1; ++k) {
            const double dw = instW_[(size_t)k] * (r - 1.0);
            const int kk = k + (int)std::lround(dw * n_ / kTwoPi);
            if (kk < 1 || kk >= half_ - 1) continue;
            const double rot = onset ? 0.0 : princarg(prevRot_[(size_t)k] + dw * hop_);
            prevRot_[(size_t)k] = rot;
            const std::complex<float> e((float)std::cos(rot), (float)std::sin(rot));
            yl_[(size_t)kk] += xl_[(size_t)k] * e;
            yr_[(size_t)kk] += xr_[(size_t)k] * e;
        }
    }
    // ---- synthesis + overlap-add (output buffer advances by one hop)
    std::move(outL_.begin() + hop_, outL_.end(), outL_.begin()); std::fill(outL_.end() - hop_, outL_.end(), 0.0f);
    std::move(outR_.begin() + hop_, outR_.end(), outR_.begin()); std::fill(outR_.end() - hop_, outR_.end(), 0.0f);
    const float g = (float)olaGain_;
    fft_.inverseReal(yl_.data(), frameBuf_.data(), scratch_.data());
    for (int i = 0; i < n_; ++i) outL_[(size_t)i] += frameBuf_[(size_t)i] * win_[(size_t)i] * g;
    fft_.inverseReal(yr_.data(), frameBuf_.data(), scratch_.data());
    for (int i = 0; i < n_; ++i) outR_[(size_t)i] += frameBuf_[(size_t)i] * win_[(size_t)i] * g;
}

// ================================================================================================ YinTracker
void YinTracker::prepare(double fs, float minHz, float maxHz, double hopMs) {
    dec_ = std::max(1, (int)std::lround(fs / 12000.0));
    fsd_ = fs / dec_;
    minHz = std::max(40.0f, minHz); maxHz = std::min(1600.0f, maxHz);
    tauMax_ = (int)std::ceil(fsd_ / minHz) + 2;
    tauMin_ = std::max(2, (int)std::floor(fsd_ / maxHz));
    win_ = tauMax_;
    hop_ = std::max(8, (int)std::lround(hopMs * 0.001 * fsd_));
    lpA_ = (float)std::exp(-kTwoPi * 0.42 * fsd_ * 0.5 / fs); // anti-alias before decimation (two poles)
    ring_.assign((size_t)(win_ + tauMax_), 0.0f);
    frame_.assign((size_t)(win_ + tauMax_), 0.0f);
    d_.assign((size_t)tauMax_ + 2, 0.0f); cmnd_.assign((size_t)tauMax_ + 2, 1.0f);
    reset();
}

void YinTracker::reset() {
    std::fill(ring_.begin(), ring_.end(), 0.0f);
    decCount_ = 0; hopCount_ = 0; w_ = 0; acc_ = lp1_ = lp2_ = 0.0f;
    res_ = Result{}; lastHz_ = 0.0f; unvoicedRun_ = 0; unconfirmed_ = 0; stable_ = 0; prevEnergy_ = 0.0;
}

bool YinTracker::push(float x) {
    if (!std::isfinite(x)) x = 0.0f;
    lp1_ = x + lpA_ * (lp1_ - x);
    lp2_ = lp1_ + lpA_ * (lp2_ - lp1_);
    if (++decCount_ < dec_) return false;
    decCount_ = 0;
    ring_[(size_t)w_] = lp2_;
    w_ = (w_ + 1) % (int)ring_.size();
    if (++hopCount_ < hop_) return false;
    hopCount_ = 0;
    analyse();
    return true;
}

void YinTracker::analyse() {
    const int L = (int)ring_.size();
    double e = 0;
    for (int i = 0; i < L; ++i) { const float v = ring_[(size_t)((w_ + i) % L)]; frame_[(size_t)i] = v; e += (double)v * v; }
    Result r;
    // new pick attack (energy up > 2.5x since the previous analysis): no octave continuity across notes
    if (e > 2.5 * prevEnergy_) { lastHz_ = 0.0f; stable_ = 0; }
    prevEnergy_ = e;
    if (e / L < 1e-7) { // below about -70 dBFS: unvoiced
        if (++unvoicedRun_ > 2) { res_ = r; lastHz_ = 0.0f; }
        return;
    }
    // difference function over a window of win_ samples, cumulative mean normalised
    double run = 0;
    cmnd_[0] = 1.0f;
    for (int tau = 1; tau <= tauMax_; ++tau) {
        double s = 0;
        for (int j = 0; j < win_; ++j) { const double dd = (double)frame_[(size_t)j] - frame_[(size_t)(j + tau)]; s += dd * dd; }
        d_[(size_t)tau] = (float)s; run += s;
        cmnd_[(size_t)tau] = run > 0 ? (float)(s * tau / run) : 1.0f;
    }
    int best = -1;
    for (int tau = tauMin_; tau < tauMax_; ++tau)
        if (cmnd_[(size_t)tau] < thr_) { while (tau + 1 < tauMax_ && cmnd_[(size_t)tau + 1] < cmnd_[(size_t)tau]) ++tau; best = tau; break; }
    if (best < 0) {
        if (++unvoicedRun_ > 2) { res_ = r; lastHz_ = 0.0f; }
        return;
    }
    double t = best;
    if (best > 1 && best < tauMax_) {
        const double a = cmnd_[(size_t)best - 1], b = cmnd_[(size_t)best], c = cmnd_[(size_t)best + 1], den = a - 2 * b + c;
        if (std::fabs(den) > 1e-12) t += 0.5 * (a - c) / den;
    }
    float hz = (float)(fsd_ / t);
    // octave continuity: a periodic signal also dips at multiples of its period, and a decaying note can dip at
    // the half period too. If the estimate jumped to ~2x the previous pitch while the previous period still shows
    // a dip, stay on the previous octave (the guitar string did not change).
    if (lastHz_ > 0.0f && stable_ >= 4 && std::fabs(hz / lastHz_ - 2.0f) < 0.06f) {
        const int lt = (int)std::lround(fsd_ / lastHz_);
        int bt = -1; float bv = 2.0f;
        for (int k = std::max(tauMin_, lt - 2); k <= std::min(tauMax_ - 1, lt + 2); ++k) if (cmnd_[(size_t)k] < bv) { bv = cmnd_[(size_t)k]; bt = k; }
        if (bt > 0 && bv < 1.5f * thr_ + 0.05f) {
            double tt = bt;
            const double a = cmnd_[(size_t)bt - 1], b = cmnd_[(size_t)bt], c = cmnd_[(size_t)bt + 1], den = a - 2 * b + c;
            if (std::fabs(den) > 1e-12) tt += 0.5 * (a - c) / den;
            hz = (float)(fsd_ / tt); best = bt;
        }
    }
    // octave-jump guard: a sudden x2 / x0.5 jump must be confirmed by the next analysis
    if (lastHz_ > 0.0f) {
        const float q = hz / lastHz_;
        const bool octJump = std::fabs(q - 2.0f) < 0.06f || std::fabs(q - 0.5f) < 0.015f;
        if (octJump && unconfirmed_ == 0) { unconfirmed_ = 1; return; }
    }
    unconfirmed_ = 0;
    unvoicedRun_ = 0;
    stable_ = (lastHz_ > 0.0f && std::fabs(hz / lastHz_ - 1.0f) < 0.03f) ? stable_ + 1 : 0;
    r.voiced = true; r.hz = hz; r.clarity = 1.0f - cmnd_[(size_t)best];
    res_ = r; lastHz_ = hz;
}

} // namespace mfx
