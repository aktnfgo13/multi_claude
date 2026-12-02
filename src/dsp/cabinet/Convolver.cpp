#include "dsp/cabinet/Convolver.h"

#include <cstring>

namespace mfx {

std::unique_ptr<ConvolutionKernel> ConvolutionKernel::build(const float* ir, int len) {
    auto k = std::make_unique<ConvolutionKernel>();
    k->length = len;
    k->head.assign(kHead, 0.0f);
    for (int i = 0; i < std::min(len, kHead); ++i) k->head[(size_t)i] = ir[i];
    const int numParts = len > kHead ? (len - kHead + kHead - 1) / kHead : 0;
    k->numParts = numParts;
    k->partsRe.assign((size_t)numParts * kBins, 0.0f);
    k->partsIm.assign((size_t)numParts * kBins, 0.0f);
    FFT fft(kFFT);
    std::vector<std::complex<float>> scratch(kFFT);
    std::vector<float> buf(kFFT);
    for (int j = 1; j <= numParts; ++j) {
        std::fill(buf.begin(), buf.end(), 0.0f);
        for (int i = 0; i < kHead; ++i) {
            const int idx = j * kHead + i;
            if (idx < len) buf[(size_t)i] = ir[idx];
        }
        std::vector<std::complex<float>> bins(kBins);
        fft.forwardReal(buf.data(), bins.data(), scratch.data());
        for (int b = 0; b < kBins; ++b) {
            k->partsRe[(size_t)(j - 1) * kBins + (size_t)b] = bins[(size_t)b].real();
            k->partsIm[(size_t)(j - 1) * kBins + (size_t)b] = bins[(size_t)b].imag();
        }
    }
    return k;
}

void Convolver::prepare(int maxIrLength) {
    constexpr int B = ConvolutionKernel::kHead;
    maxParts_ = std::max(1, (maxIrLength + B - 1) / B);
    ringParts_ = std::min(ringParts_, maxParts_);
    fft_.prepare(ConvolutionKernel::kFFT);
    inHist_.assign(2 * B, 0.0f);
    inBlock_.assign(B, 0.0f);
    prevBlock_.assign(B, 0.0f);
    fdlRe_.assign((size_t)maxParts_ * ConvolutionKernel::kBins, 0.0f);
    fdlIm_.assign((size_t)maxParts_ * ConvolutionKernel::kBins, 0.0f);
    accRe_.assign(ConvolutionKernel::kBins, 0.0f);
    accIm_.assign(ConvolutionKernel::kBins, 0.0f);
    outAcc_.assign(B, 0.0f);
    acc_.assign(ConvolutionKernel::kFFT / 2 + 1, {});
    scratch_.assign(ConvolutionKernel::kFFT, {});
    timeBuf_.assign(ConvolutionKernel::kFFT, 0.0f);
    reset();
}

void Convolver::reset() {
    std::fill(inHist_.begin(), inHist_.end(), 0.0f);
    std::fill(inBlock_.begin(), inBlock_.end(), 0.0f);
    std::fill(prevBlock_.begin(), prevBlock_.end(), 0.0f);
    const size_t used = (size_t)ringParts_ * ConvolutionKernel::kBins;
    std::fill(fdlRe_.begin(), fdlRe_.begin() + (std::ptrdiff_t)used, 0.0f);
    std::fill(fdlIm_.begin(), fdlIm_.begin() + (std::ptrdiff_t)used, 0.0f);
    std::fill(outAcc_.begin(), outAcc_.end(), 0.0f);
    histPos_ = inCount_ = fdlPos_ = outPos_ = 0;
}

float Convolver::process(float x) {
    constexpr int B = ConvolutionKernel::kHead;
    if (!kernel_) return 0.0f;
    // head (direct form)
    histPos_ = (histPos_ == 0) ? B - 1 : histPos_ - 1;
    inHist_[(size_t)histPos_] = inHist_[(size_t)(histPos_ + B)] = x;
    const float* hx = inHist_.data() + histPos_;
    const float* h = kernel_->head.data();
    float y = 0.0f;
    for (int m = 0; m < B; ++m) y += h[m] * hx[m];
    // tail (computed at the previous block boundary)
    y += outAcc_[(size_t)inCount_];
    inBlock_[(size_t)inCount_] = x;
    if (++inCount_ == B) { processBlock(); inCount_ = 0; }
    return y;
}

void Convolver::processBlock() {
    constexpr int B = ConvolutionKernel::kHead;
    constexpr int nb = ConvolutionKernel::kBins;
    const int P = std::min(kernel_->numParts, maxParts_);
    if (P == 0) { std::fill(outAcc_.begin(), outAcc_.end(), 0.0f); return; }
    // spectrum of newest input block
    fdlPos_ = (fdlPos_ + 1) % ringParts_;
    std::fill(timeBuf_.begin(), timeBuf_.end(), 0.0f);
    std::memcpy(timeBuf_.data(), inBlock_.data(), sizeof(float) * B);
    fft_.forwardReal(timeBuf_.data(), acc_.data(), scratch_.data());
    float* nr = fdlRe_.data() + (size_t)fdlPos_ * nb;
    float* ni = fdlIm_.data() + (size_t)fdlPos_ * nb;
    for (int b = 0; b < nb; ++b) { nr[b] = acc_[(size_t)b].real(); ni[b] = acc_[(size_t)b].imag(); }
    // S_k = sum_{j=1..P} X_{k+1-j} H_j  (same order of operations per bin as v0.11 -> identical output).
    // Products are separate statements so clang (-ffp-contract=on) does not fuse them (see FFT.cpp).
    float* __restrict ar = accRe_.data();
    float* __restrict ai = accIm_.data();
    std::fill(accRe_.begin(), accRe_.end(), 0.0f);
    std::fill(accIm_.begin(), accIm_.end(), 0.0f);
    int idx = fdlPos_;
    for (int j = 0; j < P; ++j) {
        const float* __restrict xr = fdlRe_.data() + (size_t)idx * nb;
        const float* __restrict xi = fdlIm_.data() + (size_t)idx * nb;
        const float* __restrict hr = kernel_->partsRe.data() + (size_t)j * nb;
        const float* __restrict hi = kernel_->partsIm.data() + (size_t)j * nb;
        for (int b = 0; b < nb; ++b) {
            const float rr = xr[b] * hr[b], ii = xi[b] * hi[b], ri = xr[b] * hi[b], ir = xi[b] * hr[b];
            ar[b] += rr - ii;
            ai[b] += ri + ir;
        }
        if (--idx < 0) idx += ringParts_;
    }
    for (int b = 0; b < nb; ++b) acc_[(size_t)b] = std::complex<float>(ar[b], ai[b]);
    fft_.inverseReal(acc_.data(), timeBuf_.data(), scratch_.data());
    for (int i = 0; i < B; ++i) {
        outAcc_[(size_t)i] = timeBuf_[(size_t)i] + prevBlock_[(size_t)i];
        prevBlock_[(size_t)i] = timeBuf_[(size_t)(i + B)];
    }
}

} // namespace mfx
