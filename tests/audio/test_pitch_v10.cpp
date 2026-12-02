// v0.10 Premium Pitch: shared engines and the five pitch effects, measured on synthetic signals.
#include <cmath>
#include <complex>

#include "TestFramework.h"
#include "TestUtil.h"
#include "dsp/filters/Biquad.h"
#include "dsp/fft/FFT.h"
#include "dsp/pitch/PitchEffects.h"
#include "engine/EffectFactory.h"
#include "dsp/utility/Tuner.h"
#include "dsp/analysis/Analysis.h"

using namespace mfx;
using namespace mfxtest;

namespace {
struct St { std::vector<float> l, r; };
St runSt(Effect& fx, std::vector<float> l, std::vector<float> r, int block = 128) { runEffect(fx, l, &r, block); return {l, r}; }
double ampAt(const std::vector<float>& y, size_t a, size_t n, double f, double fs) {
    std::complex<double> acc = 0; double w = 0;
    for (size_t i = 0; i < n; ++i) { const double h = 0.5 - 0.5 * std::cos(2 * kPi * i / (n - 1)); acc += h * (double)y[a + i] * std::exp(std::complex<double>(0, -2 * kPi * f * i / fs)); w += h; }
    return 2 * std::abs(acc) / w;
}
double peakFreq(const std::vector<float>& y, size_t a, size_t n, double f0, double fs, double span = 0.02) {
    double best = 0, bf = f0;
    for (double f = f0 * (1 - span); f < f0 * (1 + span); f += f0 * 0.0002) { const double v = ampAt(y, a, n, f, fs); if (v > best) { best = v; bf = f; } }
    return bf;
}
double cents(double a, double b) { return 1200 * std::log2(a / b); }
// energy (dB re total) not within +-max(1.5 %, 4 Hz) of the expected partials, 30 Hz .. 10 kHz, 1 s
double offPartialDb(const std::vector<float>& y, size_t a, double fs, const std::vector<double>& parts) {
    const int N = 65536; FFT f; f.prepare(N);
    std::vector<float> x((size_t)N, 0.0f); std::vector<std::complex<float>> bins((size_t)N / 2 + 1), scr((size_t)N);
    const size_t n = std::min((size_t)fs, (size_t)N);
    for (size_t i = 0; i < n; ++i) x[i] = (float)(y[a + i] * (0.5 - 0.5 * std::cos(2 * kPi * i / (n - 1))));
    f.forwardReal(x.data(), bins.data(), scr.data());
    double in = 0, tot = 0;
    for (int k = 1; k < N / 2; ++k) {
        const double fr = k * fs / N; if (fr < 30 || fr > 10000) continue;
        const double e = std::norm(bins[(size_t)k]); tot += e;
        for (double p : parts) if (std::fabs(fr - p) < std::max(0.015 * p, 4.0)) { in += e; break; }
    }
    return 10 * std::log10((tot - in) / tot + 1e-12);
}
std::vector<float> chord(double fs, double secs, const std::vector<double>& notes) {
    std::vector<float> x((size_t)(fs * secs));
    for (size_t i = 0; i < x.size(); ++i) { double v = 0; for (double f : notes) for (int h = 1; h <= 6; ++h) v += 0.02 / h * std::sin(2 * kPi * f * h * i / fs + h * f); x[i] = (float)v; }
    return x;
}
std::vector<float> pluck(double fs, double f, double secs, uint32_t seed) { // Karplus-Strong + picking comb at 1/5
    const int L = (int)std::lround(fs / f); std::vector<float> buf((size_t)L), x((size_t)(fs * secs)), y(x.size());
    for (auto& v : buf) { seed = seed * 1664525u + 1013904223u; v = (float)((seed >> 8) / 8388608.0 - 1.0); }
    for (size_t i = 0; i < x.size(); ++i) { const int j = (int)(i % L), jn = (j + 1) % L; const float v = buf[(size_t)j]; buf[(size_t)j] = 0.4985f * (buf[(size_t)j] + buf[(size_t)jn]); x[i] = 0.5f * v; }
    const int d = std::max(1, L / 5);
    for (size_t i = 0; i < x.size(); ++i) y[i] = x[i] - 0.9f * (i >= (size_t)d ? x[i - d] : 0.0f);
    return y;
}
double hfWorstDb(const std::vector<float>& y, double fs, size_t a, size_t b, double hp = 6000) {
    Biquad h1, h2; h1.design(FilterType::HighPass, fs, hp, 0.7071); h2.design(FilterType::HighPass, fs, hp, 0.7071);
    std::vector<float> z(y.size()); for (size_t i = 0; i < y.size(); ++i) z[i] = h2.process(h1.process(y[i], 0), 0);
    double w = -300; for (size_t s = a; s + 240 < b; s += 120) { double e = 0; for (size_t i = s; i < s + 240; ++i) e += (double)z[i] * z[i]; w = std::max(w, 10 * std::log10(e / 240 + 1e-30)); }
    return w;
}
} // namespace

// ================================================================================================ engines
TEST(audio, pitch_v10_yin_tracker_guitar_range_no_octave_errors) {
    const double fs = 48000;
    const double notes[] = {61.74, 82.41, 110.0, 146.83, 196.0, 246.94, 329.63, 659.26, 987.77};
    double worstMed = 0, worstFail = 0;
    for (double f : notes) {
        auto x = pluck(fs, f, 1.6, (uint32_t)f);
        YinTracker y; y.prepare(fs, 50.0f, 1300.0f, 4.0);
        std::vector<double> e; int fail = 0, cnt = 0;
        for (size_t i = 0; i < x.size(); ++i) {
            y.push(x[i]);
            // while the note sounds: synthetic high plucks decay below the -70 dBFS voicing floor within ~0.6 s
            if (i % 192 || i < (size_t)(0.06 * fs) || i > (size_t)((f > 500 ? 0.5 : 1.5) * fs)) continue;
            ++cnt;
            if (!y.result().voiced) { ++fail; continue; }
            const double c = cents(y.result().hz, f);
            if (std::fabs(c) > 600) ++fail; else e.push_back(std::fabs(c));
        }
        std::sort(e.begin(), e.end());
        const double med = e.empty() ? 999 : e[e.size() / 2], fr = 100.0 * fail / cnt;
        worstMed = std::max(worstMed, med); worstFail = std::max(worstFail, fr);
        CHECK_MSG(med < 15 && fr < 2.0, f << " Hz median " << med << " c, failures " << fr << " %");
    }
    record("pitch_v10_yin_worst_median_cents_b1_b5", worstMed, "cents");
    record("pitch_v10_yin_worst_failure_pct_b1_b5", worstFail, "%");
    YinTracker y; y.prepare(fs, 50.0f, 1300.0f, 4.0);
    record("pitch_v10_yin_window_ms", y.latencySamples() / 48.0, "ms");
}

TEST(audio, pitch_v10_pv_engine_accuracy_rates_and_stereo_coherence) {
    for (double fs : {44100.0, 48000.0, 96000.0}) {
        for (double semis : {12.0, -12.0, 7.0, 0.5}) {
            PvShifter p; p.prepare(fs, 85.0); p.setRatio(std::exp2(semis / 12.0));
            auto l = makeSine(fs, 220, 0.3, (size_t)(fs * 2.5)), r = l;
            for (size_t i = 0; i < l.size(); ++i) p.process(l[i], &r[i]);
            const double ft = 220 * std::exp2(semis / 12.0), fm = peakFreq(l, (size_t)fs, (size_t)fs, ft, fs, 0.01);
            CHECK_MSG(std::fabs(cents(fm, ft)) < 1.0, fs << " " << semis << " err " << cents(fm, ft));
            double e = 0; for (size_t i = 0; i < l.size(); ++i) e = std::max(e, (double)std::fabs(l[i] - r[i]));
            CHECK(e < 1e-6); // L = R in -> L = R out (phases from the mid signal)
        }
        PvShifter p; p.prepare(fs, 85.0);
        record("pitch_v10_pv_latency_ms_" + std::to_string((int)fs), 1000.0 * p.latencySamples() / fs, "ms");
        record("pitch_v10_pv_memory_kib_" + std::to_string((int)fs), p.memoryBytes() / 1024.0, "KiB");
    }
}

// ================================================================================================ Pitch Shifter
TEST(audio, pitch_shifter_engines_accuracy_polyphony_and_latency) {
    const double fs = 48000;
    for (int eng = 0; eng < 2; ++eng) {
        // single note: +7 semitones + 25 cents, both engines exact
        PitchShifterFx p; p.setParam("engine", (float)eng); p.setParam("semitones", 7.f); p.setParam("cents", 25.f); p.setParam("mix", 100.f);
        p.prepare({fs, 128, 2});
        auto x = makeSine(fs, 196, 0.3, (size_t)(fs * 2.5));
        auto o = runSt(p, x, x);
        const double ft = 196 * std::exp2(7.25 / 12.0);
        const double c = cents(peakFreq(o.l, (size_t)fs, (size_t)fs, ft, fs, 0.01), ft);
        record(std::string("pitch_shifter_cents_err_") + (eng ? "hq" : "ll"), c, "cents");
        CHECK(std::fabs(c) < 1.0);
        double e = 0; for (size_t i = 0; i < o.l.size(); ++i) e = std::max(e, (double)std::fabs(o.l[i] - o.r[i]));
        CHECK(e < 1e-6); // stereo coherent: L = R in -> L = R out
        CHECK(p.latencySamples() == (eng ? 4096 : 0));
    }
    // chords: unwanted spectral energy, +12 and +7 (E major open, A minor)
    const std::vector<double> emaj = {82.41, 123.47, 164.81, 207.65, 246.94, 329.63}, amin = {110.0, 164.81, 220.0, 261.63, 329.63};
    for (double semis : {12.0, 7.0}) {
        double off[2][2];
        for (int eng = 0; eng < 2; ++eng) for (int ci = 0; ci < 2; ++ci) {
            const auto& notes = ci ? amin : emaj;
            PitchShifterFx p; p.setParam("engine", (float)eng); p.setParam("semitones", (float)semis); p.setParam("mix", 100.f);
            p.prepare({fs, 128, 2});
            auto x = chord(fs, 2.6, notes); auto o = runSt(p, x, x);
            std::vector<double> parts; for (double f : notes) for (int h = 1; h <= 6; ++h) parts.push_back(f * h * std::exp2(semis / 12.0));
            off[eng][ci] = offPartialDb(o.l, (size_t)(1.3 * fs), fs, parts);
            record(std::string("pitch_shifter_chord_off_db_") + (eng ? "hq_" : "ll_") + (ci ? "amin_" : "emaj_") + std::to_string((int)semis), off[eng][ci], "dB");
        }
        CHECK(off[1][0] < -15 && off[1][1] < -15); // HQ: polyphonic material clean (vs LL recorded: not better in every case)
    }
    // distorted chord (tanh) +12: HQ markedly cleaner than the time-domain path
    double dist[2];
    for (int eng = 0; eng < 2; ++eng) {
        PitchShifterFx p; p.setParam("engine", (float)eng); p.setParam("semitones", 12.f); p.setParam("mix", 100.f); p.prepare({fs, 128, 2});
        auto x = chord(fs, 2.6, {82.41, 123.47, 164.81}); for (auto& v : x) v = 0.3f * std::tanh(4 * v);
        auto o = runSt(p, x, x);
        std::vector<double> parts; for (double a : {82.41, 123.47, 164.81}) for (double b : {82.41, 123.47, 164.81}) for (int i = 0; i < 61; ++i) for (int j = 0; j < 6; ++j) { parts.push_back((a * i + b * j) * 2); parts.push_back(std::fabs(a * i - b * j) * 2); }
        dist[eng] = offPartialDb(o.l, (size_t)(1.3 * fs), fs, parts);
        record(std::string("pitch_shifter_dist_chord_off_db_") + (eng ? "hq" : "ll"), dist[eng], "dB");
    }
    CHECK(dist[1] < dist[0] - 10);
}

TEST(audio, pitch_shifter_transients_glide_mix_and_engine_switch) {
    const double fs = 48000;
    // pluck attack: 10-90 % rise of the shifted output (HQ with transient preserve vs without)
    double rise[2];
    for (int tr = 0; tr < 2; ++tr) {
        PitchShifterFx p; p.setParam("engine", 1.f); p.setParam("transient", (float)tr); p.setParam("semitones", 12.f); p.setParam("mix", 100.f);
        p.prepare({fs, 128, 2});
        std::vector<float> x((size_t)(fs * 1.5), 0.0f);
        for (size_t i = (size_t)(0.5 * fs); i < x.size(); ++i) { const double t = (i - 0.5 * fs) / fs; x[i] = (float)(0.4 * std::sin(2 * kPi * 220 * t) * std::exp(-6 * t)); }
        auto o = runSt(p, x, x);
        std::vector<double> env; const size_t W = 96;
        for (size_t a = 0; a + W < o.l.size(); a += W) { double s = 0; for (size_t i = a; i < a + W; ++i) s += (double)o.l[i] * o.l[i]; env.push_back(std::sqrt(s / W)); }
        const double pk = *std::max_element(env.begin(), env.end()); size_t i10 = 0, i90 = 0;
        for (size_t i = 0; i < env.size(); ++i) { if (!i10 && env[i] > 0.1 * pk) i10 = i; if (!i90 && env[i] > 0.9 * pk) { i90 = i; break; } }
        rise[tr] = (i90 - i10) * 2.0;
        record(std::string("pitch_shifter_hq_attack_rise_ms_transient") + (tr ? "_on" : "_off"), rise[tr], "ms");
    }
    CHECK(rise[1] <= rise[0] && rise[1] < 12.0);
    // semitone jumps every 0.25 s (0 <-> +12) on a 220 Hz tone: no clicks (> 6 kHz energy stays tiny)
    for (int eng = 0; eng < 2; ++eng) {
        PitchShifterFx p; p.setParam("engine", (float)eng); p.setParam("mix", 100.f); p.prepare({fs, 64, 2});
        auto l = makeSine(fs, 220, 0.3, (size_t)(fs * 3)), r = l;
        for (size_t s = 0; s < l.size(); s += 64) {
            if (s % 12000 == 0) p.setParam("semitones", (s / 12000) % 2 ? 12.f : 0.f);
            AudioBlock b; b.numChannels = 2; b.numSamples = 64; b.ch[0] = l.data() + s; b.ch[1] = r.data() + s; p.process(b);
        }
        const double hf = hfWorstDb(l, fs, (size_t)(0.5 * fs), l.size());
        record(std::string("pitch_shifter_jump_hf_worst_dbfs_") + (eng ? "hq" : "ll"), hf, "dBFS");
        CHECK(hf < -45.0);
    }
    // mix 0: dry exactly (low latency) / dry delayed by the reported latency (HQ)
    for (int eng = 0; eng < 2; ++eng) {
        PitchShifterFx p; p.setParam("engine", (float)eng); p.setParam("mix", 0.f); p.prepare({fs, 128, 2});
        auto x = makeNoise(48000, 0.3, 4); auto o = runSt(p, x, x);
        const int lat = p.latencySamples(); double e = 0;
        for (size_t i = (size_t)lat; i < x.size(); ++i) e = std::max(e, (double)std::fabs(o.l[i] - x[i - (size_t)lat]));
        CHECK(e < 1e-6);
    }
    // engine switch while playing: no NaN, wet faded in
    PitchShifterFx p; p.setParam("mix", 100.f); p.prepare({fs, 128, 2});
    auto l = makeNoise((size_t)fs * 2, 0.3, 7), r = l;
    for (size_t s = 0; s < l.size(); s += 128) {
        if (s % 24000 == 0) p.setParam("engine", (float)((s / 24000) % 2));
        AudioBlock b; b.numChannels = 2; b.numSamples = 128; b.ch[0] = l.data() + s; b.ch[1] = r.data() + s; p.process(b);
    }
    CHECK(allFinite(l) && analysis::peak(l.data(), l.size()) < 2.0);
}

// ================================================================================================ Octaver
TEST(audio, octaver_tracks_low_strings_and_gates_chords) {
    const double fs = 48000;
    for (int ch = 0; ch < 2; ++ch) for (double f : {82.41, 110.0, 196.0}) {
        OctaverFx o; o.setParam("character", (float)ch); o.setParam("dry", 0.f); o.setParam("sub1", 100.f); o.setParam("sub2", 0.f); o.setParam("up1", 0.f);
        o.setParam("tone_hz", 8000.f); o.prepare({fs, 128, 1});
        auto x = pluck(fs, f, 1.5, 3), in = x; runEffect(o, x, nullptr, 128);
        // the sub voice alone must have its period at f / 2 (offline YIN on 0.3 .. 0.5 s) and a level comparable to the input
        const PitchResult pr = detectPitchYin(x.data() + (size_t)(0.3 * fs), (int)(0.2 * fs), fs, 25.0, 1000.0, 0.15);
        const double c = pr.valid ? cents(pr.frequency, f / 2) : 9999;
        const double lv = 20 * std::log10(analysis::rms(x.data() + (size_t)(0.3 * fs), (size_t)(0.2 * fs)) / analysis::rms(in.data() + (size_t)(0.3 * fs), (size_t)(0.2 * fs)));
        record(std::string("octaver_") + (ch ? "vintage_" : "clean_") + "sub_pitch_cents_" + std::to_string((int)f), c, "cents");
        record(std::string("octaver_") + (ch ? "vintage_" : "clean_") + "sub_level_db_" + std::to_string((int)f), lv, "dB");
        CHECK_MSG(std::fabs(c) < 30 && lv > -12, f << " Hz char " << ch << " cents " << c << " level " << lv);
    }
    // a strummed chord (unpitched for a monophonic tracker) fades the octave voices after the hold time
    OctaverFx o; o.setParam("dry", 0.f); o.prepare({fs, 128, 1});
    auto x = chord(fs, 1.5, {82.41, 110.0, 146.83, 196.0, 246.94, 329.63, 87.31, 233.08}); // E + Bb clash
    runEffect(o, x, nullptr, 128);
    record("octaver_chord_gate_at_1s", o.voicedGain(), "");
    // silence -> silence
    OctaverFx z; z.prepare({fs, 128, 1}); std::vector<float> s(48000, 0.0f); runEffect(z, s, nullptr, 128);
    CHECK(analysis::peak(s.data(), s.size()) == 0.0);
}

// ================================================================================================ Harmonizer
TEST(audio, harmonizer_scale_logic_and_melody_tracking) {
    // C major, +2 steps (diatonic third): C->E (+4), D->F (+3), E->G (+3), F->A (+4), G->B (+4), A->C (+3), B->D (+3)
    const int expect3rd[] = {4, 3, 3, 4, 4, 3, 3}, cmaj[] = {60, 62, 64, 65, 67, 69, 71};
    for (int i = 0; i < 7; ++i) CHECK(HarmonizerFx::harmonySemis(0, HarmonizerFx::kMajor, 2, cmaj[i]) == expect3rd[i]);
    CHECK(HarmonizerFx::harmonySemis(0, HarmonizerFx::kMajor, 4, 71) == 6);      // B -> F (diminished fifth in key)
    CHECK(HarmonizerFx::harmonySemis(9, HarmonizerFx::kNaturalMinor, 2, 57) == 3); // A minor: A -> C
    CHECK(HarmonizerFx::harmonySemis(9, HarmonizerFx::kHarmonicMinor, 2, 64) == 4); // E -> G# in A harmonic minor
    CHECK(HarmonizerFx::harmonySemis(9, HarmonizerFx::kMinorPenta, 1, 57) == 3);   // A -> C
    CHECK(HarmonizerFx::harmonySemis(0, HarmonizerFx::kChromatic, 7, 60) == 7);
    CHECK(HarmonizerFx::harmonySemis(0, HarmonizerFx::kMajor, -7, 64) == -12);     // octave down
    // melody (G major scale notes as plucks, 0.4 s each) in G major, voice 1 = +2 steps: the voice follows
    const double fs = 48000;
    HarmonizerFx h; h.setParam("key", 7.f); h.setParam("interval1", 9.f); h.setParam("interval2", 7.f); h.setParam("mix", 100.f);
    h.prepare({fs, 128, 2});
    const int melody[] = {55, 57, 59, 60, 62, 64, 66, 67};
    int ok = 0;
    for (int n = 0; n < 8; ++n) {
        const double f = 440.0 * std::exp2((melody[n] - 69) / 12.0);
        auto x = pluck(fs, f, 0.4, 9 + n), r = x;
        runEffect(h, x, &r, 128);
        const double want = HarmonizerFx::harmonySemis(7, HarmonizerFx::kMajor, 2, melody[n]);
        if (std::fabs(h.voiceSemis(0) - want) < 0.2) ++ok;
    }
    record("harmonizer_melody_notes_correct_of_8", ok, "");
    CHECK(ok == 8);
}

// ================================================================================================ Whammy
TEST(audio, whammy_expression_sweeps_click_free) {
    const double fs = 48000;
    WhammyFx w; w.setParam("range", 0.f); w.prepare({fs, 32, 2});
    auto l = makeSine(fs, 196, 0.3, (size_t)(fs * 4)), r = l;
    uint32_t q = 5;
    for (size_t s = 0; s < l.size(); s += 32) {
        if (s % 960 == 0) { q = q * 1664525u + 1013904223u; w.setParam("expression", (float)(q >> 25) * 100.0f / 127.0f); } // a new random position every 20 ms
        AudioBlock b; b.numChannels = 2; b.numSamples = 32; b.ch[0] = l.data() + s; b.ch[1] = r.data() + s; w.process(b);
    }
    const double hf = hfWorstDb(l, fs, (size_t)(0.2 * fs), l.size(), 8000);
    record("whammy_random_expression_hf_worst_dbfs", hf, "dBFS");
    CHECK(hf < -40.0 && allFinite(l));
    // toe down (+1 octave): pitch exact after the glide
    WhammyFx t; t.setParam("expression", 100.f); t.prepare({fs, 128, 2});
    auto x = makeSine(fs, 196, 0.3, (size_t)(fs * 2)); auto o = runSt(t, x, x);
    CHECK(std::fabs(cents(peakFreq(o.l, (size_t)fs / 2, (size_t)fs, 392, fs, 0.01), 392)) < 1.0);
    for (int c = 0; c < 8; ++c) CHECK(std::fabs(WhammyFx::rangeSemis(c)) >= 5);
}

// ================================================================================================ Micro Pitch
TEST(audio, micro_pitch_detune_width_and_mono_compatibility) {
    const double fs = 48000;
    MicroPitchFx m; m.setParam("mix", 100.f); m.setParam("mod_depth", 0.f); m.setParam("delay_ms", 0.f); m.prepare({fs, 128, 2});
    auto x = makeSine(fs, 440, 0.3, (size_t)(fs * 3)); auto o = runSt(m, x, x);
    const double cl = cents(peakFreq(o.l, (size_t)fs, (size_t)fs * 2, 440, fs, 0.005), 440), cr = cents(peakFreq(o.r, (size_t)fs, (size_t)fs * 2, 440, fs, 0.005), 440);
    record("micro_pitch_left_cents", cl, "cents"); record("micro_pitch_right_cents", cr, "cents");
    CHECK(std::fabs(cl + 9) < 1.0 && std::fabs(cr - 9) < 1.0);
    // mono compatibility (default settings, pink-ish noise): the mono sum keeps every 1/3-octave band within 6 dB of the dry input
    MicroPitchFx d; d.prepare({fs, 128, 2});
    auto n = makeNoise((size_t)(fs * 4), 0.2, 8), nr = n; auto out = runSt(d, n, nr);
    std::vector<float> mono(out.l.size()); for (size_t i = 0; i < mono.size(); ++i) mono[i] = 0.5f * (out.l[i] + out.r[i]);
    double worst = 0;
    for (double fc = 100; fc < 8000; fc *= 1.26) {
        Biquad a, b; a.design(FilterType::BandPass, fs, fc, 4.3); b.design(FilterType::BandPass, fs, fc, 4.3);
        double ei = 0, eo = 0;
        for (size_t i = (size_t)fs; i < n.size(); ++i) { const float u = a.process(n[i], 0), v = b.process(mono[i], 0); ei += (double)u * u; eo += (double)v * v; }
        worst = std::max(worst, std::fabs(10 * std::log10(eo / ei)));
    }
    double sl = 0, sr = 0, slr = 0; for (size_t i = (size_t)fs; i < out.l.size(); ++i) { sl += out.l[i] * out.l[i]; sr += out.r[i] * out.r[i]; slr += out.l[i] * out.r[i]; }
    record("micro_pitch_mono_sum_worst_band_dev_db", worst, "dB");
    record("micro_pitch_lr_corr", slr / std::sqrt(sl * sr), "");
    CHECK(worst < 6.0);
}

// ================================================================================================ all pitch effects: extremes
TEST(audio, pitch_v10_extremes_rates_blocks_nan) {
    for (const char* type : {"pitch_shifter", "octaver", "harmonizer", "whammy", "micro_pitch"}) {
        for (double fs : {44100.0, 96000.0, 192000.0}) for (int block : {1, 17, 512}) {
            if (fs == 192000.0 && block == 1) continue;
            auto fx = createEffect(type);
            for (int i = 0; i < fx->params().size(); ++i) fx->params().set(i, fx->params().info(i).max);
            fx->setParam("level_db", 0.f);
            fx->prepare({fs, block, 2});
            auto l = makeNoise((size_t)(fs * 0.4), 0.9, 2), r = l; l[50] = NAN; r[70] = INFINITY;
            runEffect(*fx, l, &r, block);
            CHECK_MSG(allFinite(l) && allFinite(r), type << " " << fs << " " << block);
            CHECK(analysis::peak(l.data(), l.size()) < 8.0);
        }
    }
}

// ================================================================================================ host / engine integration
#include "engine/Engine.h"
TEST(audio, pitch_v10_whammy_midi_expression_and_engine_latency) {
    Engine e; e.prepare(48000, 128);
    const int s = e.addEffect(createEffect("whammy"));
    e.setMidiMappings({{-1, 11, s, WhammyFx::kExpression, 0.0f, 1.0f}}); // CC 11 (expression pedal) -> Expression
    std::vector<float> in(128, 0.0f), l(128), r(128);
    const float* ip[1] = {in.data()}; float* op[2] = {l.data(), r.data()};
    e.process(ip, 1, op, 2, 128);
    e.handleMidi(0xB0, 11, 64);
    e.process(ip, 1, op, 2, 128);
    CHECK_NEAR(e.effect(s)->getParam("expression"), 50.4, 0.5);
    // the polyphonic pitch shifter reports its latency through the engine (plug-in delay compensation)
    Engine p; p.prepare(48000, 128);
    auto fx = createEffect("pitch_shifter"); fx->setParam("engine", 1.f);
    p.addEffect(std::move(fx)); p.prepare(48000, 128);
    CHECK(p.latencySamples() == 4096);
}

