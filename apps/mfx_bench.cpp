// mfx_bench — real-time CPU benchmark through the Engine (v0.12).
// Mono guitar-like input (plucks, peak -12 dBFS) -> stereo output, host blocks timed individually.
// Reports per configuration / sample rate / block size: mean, p99 and max processing time as % of the block
// deadline (blockSize / fs) and the headroom left at the worst block. One process, one thread, no other load
// from this program; numbers depend on the machine (shared cloud VMs show scheduler spikes in "max").
//
// usage: mfx_bench [--secs 3] [--rates 44100,48000,96000] [--blocks 64,128,256,512] [--only NAME] [--csv]
#include "dsp/cabinet/Cabinet.h"
#include "engine/EffectFactory.h"
#include "engine/Engine.h"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <functional>
#include <memory>
#include <sstream>
#include <string>
#include <vector>

using namespace mfx;

namespace {

std::vector<double> parseList(const char* s) {
    std::vector<double> v; std::stringstream ss(s); std::string t;
    while (std::getline(ss, t, ',')) if (!t.empty()) v.push_back(std::atof(t.c_str()));
    return v;
}

std::vector<float> guitarInput(double fs, double secs) {
    std::vector<float> x((size_t)(fs * secs), 0.0f);
    uint32_t s = 12345;
    const double notes[] = {82.4, 110.0, 146.8, 196.0, 246.9, 329.6};
    const size_t step = (size_t)(0.5 * fs);
    for (size_t start = 0, k = 0; start < x.size(); start += step, ++k) {
        const int period = std::max(2, (int)(fs / notes[k % 6]));
        std::vector<float> line((size_t)period);
        for (auto& v : line) { s = s * 1664525u + 1013904223u; v = (float)((s >> 8) / 8388608.0 - 1.0); }
        size_t p = 0;
        for (size_t i = start; i < std::min(x.size(), start + step); ++i) {
            const size_t q = (p + 1) % line.size();
            const float y = line[p];
            line[p] = 0.996f * 0.5f * (line[p] + line[q]);
            p = q;
            x[i] += y;
        }
    }
    float pk = 0; for (float v : x) pk = std::max(pk, std::fabs(v));
    const float g = 0.2512f / std::max(pk, 1e-9f); // -12 dBFS peak
    for (auto& v : x) v *= g;
    return x;
}

std::vector<float> syntheticIr(double fs, double secs) {
    std::vector<float> h((size_t)(fs * secs));
    uint32_t s = 77;
    for (size_t i = 0; i < h.size(); ++i) { s = s * 1664525u + 1013904223u; h[i] = (float)(((s >> 8) / 8388608.0 - 1.0) * std::exp(-6.0 * i / fs)); }
    return h;
}

struct Config {
    std::string name;
    std::function<void(Engine&, double fs)> build;
};

std::unique_ptr<Effect> make(const char* type, std::initializer_list<std::pair<const char*, float>> p) {
    auto fx = createEffect(type);
    for (auto& kv : p) fx->setParam(kv.first, kv.second);
    return fx;
}

std::unique_ptr<Effect> irCab(double fs, double secs) {
    auto fx = make("cabinet", {{"source", 1.f}});
    static_cast<Cabinet*>(fx.get())->loadIR(syntheticIr(48000.0, secs), 48000.0, "bench");
    (void)fs;
    return fx;
}

std::vector<Config> configs() {
    std::vector<Config> c;
    c.push_back({"ab763_m1_2x", [](Engine& e, double) { e.addEffect(make("amp_ab763", {{"model", 0.f}, {"volume", 6.f}, {"oversampling", 1.f}})); }});
    for (int os = 0; os < 3; ++os)
        c.push_back({"ab763_m2_" + std::to_string(1 << os) + "x", [os](Engine& e, double) { e.addEffect(make("amp_ab763", {{"model", 1.f}, {"volume", 6.f}, {"oversampling", (float)os}})); }});
    for (int os = 0; os < 3; ++os)
        c.push_back({"cdrive_m3_" + std::to_string(1 << os) + "x", [os](Engine& e, double) { e.addEffect(make("custom_drive", {{"model", 3.f}, {"oversampling", (float)os}})); }});
    for (double s : {0.05, 0.2, 0.5, 2.0})
        c.push_back({"cab_ir_" + std::to_string((int)(s * 1000)) + "ms", [s](Engine& e, double fs) { e.addEffect(irCab(fs, s)); }});
    // IR hot swap: a new 2 s IR is loaded (message-thread work, not timed) every 0.25 s; the timed audio blocks
    // include the fade / kernel hand-over / convolver reset.
    c.push_back({"cab_ir_swap_2s", [](Engine& e, double fs) { e.addEffect(irCab(fs, 2.0)); }});
    c.push_back({"hall_premium", [](Engine& e, double) { e.addEffect(make("reverb_hall_premium", {})); }});
    c.push_back({"shimmer", [](Engine& e, double) { e.addEffect(make("reverb_shimmer", {})); }});
    c.push_back({"pitch_ll", [](Engine& e, double) { e.addEffect(make("pitch_shifter", {{"engine", 0.f}})); }});
    c.push_back({"pitch_hq", [](Engine& e, double) { e.addEffect(make("pitch_shifter", {{"engine", 1.f}})); }});
    c.push_back({"chain_full", [](Engine& e, double fs) { // gate -> drive m3 -> M2 -> cab IR 200 ms -> delay -> hall
        e.addEffect(make("gate_premium", {}));
        e.addEffect(make("custom_drive", {{"model", 3.f}}));
        e.addEffect(make("amp_ab763", {{"model", 1.f}, {"volume", 6.f}}));
        e.addEffect(irCab(fs, 0.2));
        e.addEffect(make("delay", {}));
        e.addEffect(make("reverb_hall_premium", {}));
    }});
    return c;
}

} // namespace

int main(int argc, char** argv) {
    double secs = 3.0;
    std::vector<double> rates = {44100, 48000, 96000}, blocks = {64, 128, 256, 512};
    std::string only;
    bool csv = false;
    for (int i = 1; i < argc; ++i) {
        if (!std::strcmp(argv[i], "--secs") && i + 1 < argc) secs = std::atof(argv[++i]);
        else if (!std::strcmp(argv[i], "--rates") && i + 1 < argc) rates = parseList(argv[++i]);
        else if (!std::strcmp(argv[i], "--blocks") && i + 1 < argc) blocks = parseList(argv[++i]);
        else if (!std::strcmp(argv[i], "--only") && i + 1 < argc) only = argv[++i];
        else if (!std::strcmp(argv[i], "--csv")) csv = true;
    }
    if (csv) std::printf("config,fs,block,mean_pct,p99_pct,max_pct,headroom_pct\n");
    else std::printf("%-16s %6s %5s %8s %8s %8s %9s\n", "config", "fs", "block", "mean%", "p99%", "max%", "headroom%");
    for (const auto& cfg : configs()) {
        if (!only.empty() && cfg.name.find(only) == std::string::npos) continue;
        for (double fs : rates) {
            const auto in = guitarInput(fs, secs + 0.5);
            for (double bd : blocks) {
                const int bs = (int)bd;
                Engine e;
                e.prepare(fs, bs);
                cfg.build(e, fs);
                e.collectGarbage();
                std::vector<float> l((size_t)bs), r((size_t)bs);
                std::vector<double> t;
                t.reserve(in.size() / (size_t)bs + 1);
                const size_t warm = (size_t)(0.5 * fs);
                for (size_t p = 0; p + (size_t)bs <= in.size(); p += (size_t)bs) {
                    const float* ins[1] = {in.data() + p};
                    float* outs[2] = {l.data(), r.data()};
                    const auto a = std::chrono::steady_clock::now();
                    e.process(ins, 1, outs, 2, bs);
                    const auto b = std::chrono::steady_clock::now();
                    if (p >= warm) t.push_back(std::chrono::duration<double>(b - a).count());
                    if (p < warm && (p / (size_t)bs) % 64 == 0) e.collectGarbage(); // kernel hand-over during warm-up
                    if (cfg.name == "cab_ir_swap_2s" && p >= warm && ((p / (size_t)bs) % (size_t)(0.25 * fs / bs)) == 0) {
                        e.collectGarbage();
                        static_cast<Cabinet*>(e.effect(e.allSlotsInOrder()[0]))->loadIR(syntheticIr(48000.0, 2.0), 48000.0, "swap");
                    }
                }
                const double dl = bs / fs;
                double sum = 0; for (double v : t) sum += v;
                std::vector<double> s = t; std::sort(s.begin(), s.end());
                const double mean = 100.0 * sum / (double)t.size() / dl;
                const double p99 = 100.0 * s[(size_t)(0.99 * (double)(s.size() - 1))] / dl;
                const double mx = 100.0 * s.back() / dl;
                if (csv) std::printf("%s,%g,%d,%.3f,%.3f,%.3f,%.3f\n", cfg.name.c_str(), fs, bs, mean, p99, mx, 100.0 - mx);
                else std::printf("%-16s %6g %5d %8.2f %8.2f %8.2f %9.1f\n", cfg.name.c_str(), fs, bs, mean, p99, mx, 100.0 - mx);
                std::fflush(stdout);
            }
        }
    }
    return 0;
}
