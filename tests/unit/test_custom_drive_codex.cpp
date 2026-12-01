// v0.9.2: Custom Drive model 3 = algorithm port of the Codex Custom Drive (D-082).
#include <cmath>

#include "TestFramework.h"
#include "TestUtil.h"
#include "../data/codex_drive_reference.h"
#include "dsp/drive/CustomDrive.h"
#include "engine/Engine.h"
#include "engine/EffectFactory.h"
#include "presets/Json.h"
#include "presets/Preset.h"

using namespace mfx;
using namespace mfxtest;

TEST(unit, custom_drive_model3_matches_codex_reference_render) {
    double worst = 0;
    for (const auto& k : codexref::kCases) {
        CustomDrive d;
        d.setParam("drive", k.drive); d.setParam("headroom", k.headroom); d.setParam("crunch", k.crunch); d.setParam("grain", k.grain);
        d.setParam("tone", k.tone); d.setParam("tight", k.tight); d.setParam("mid", k.mid); d.setParam("bias", k.bias);
        d.setParam("symmetry", k.symmetry); d.setParam("level", k.level); d.setParam("mix", k.mix);
        d.setParam("oversampling", k.factor == 1 ? 0.f : k.factor == 2 ? 1.f : 2.f); d.setParam("model", 3.f);
        d.prepare({48000, 128, 1});
        std::vector<float> x(10000);
        for (size_t i = 0; i < x.size(); ++i) { const double t = i / 48000.0; x[i] = (float)(0.4 * std::sin(2 * kPi * 196 * t) * std::exp(-2 * t) + 0.15 * std::sin(2 * kPi * 1250 * t)); }
        runEffect(d, x, nullptr, 128);
        double e = 0, ref = 0;
        for (int j = 0; j < 1000; ++j) { e = std::max(e, (double)std::fabs(x[2000 + 8 * j] - k.y[j])); ref = std::max(ref, (double)std::fabs(k.y[j])); }
        record(std::string("custom_drive_model3_vs_codex_max_abs_diff_") + k.name, e, "");
        worst = std::max(worst, e);
        CHECK_MSG(e < 1e-4 * std::max(1.0, ref), k.name << " diff " << e); // bit-exact on the generating platform; tolerance for FMA / libm differences
    }
    record("custom_drive_model3_vs_codex_worst", worst, "");
}

TEST(unit, custom_drive_model3_defaults_and_legacy_saves) {
    CustomDrive d;
    CHECK(d.params().getInt(CustomDrive::kModel) == CustomDrive::kModelCodex);
    CHECK(d.params().get(CustomDrive::kDrive) == 50.0f && d.params().get(CustomDrive::kGrain) == 25.0f);
    CHECK(d.params().get(CustomDrive::kBias) == 50.0f && d.params().get(CustomDrive::kSymmetry) == 50.0f);
    float v = -1;
    CHECK(d.legacyValueForMissingParam(CustomDrive::kModel, v) && v == (float)CustomDrive::kModelV2);
    CHECK(d.legacyValueForMissingParam(CustomDrive::kDrive, v) && v == 25.0f);
    CHECK(d.legacyValueForMissingParam(CustomDrive::kGrain, v) && v == 50.0f);
    // a preset written before v0.9.2 (no model / grain / bias / symmetry) opens as v2 with the old defaults
    Engine e; e.prepare(48000, 256);
    std::string err;
    Json j;
    CHECK(Json::parse(R"({"format":"mfx-preset","version":1,"name":"old","chain":[{"type":"custom_drive","params":{"headroom":60,"level":-6}}]})", j, &err));
    auto rep = presetFromJson(e, j);
    const Effect* fx = e.effect(e.allSlotsInOrder()[0]);
    CHECK(fx->params().getInt(CustomDrive::kModel) == CustomDrive::kModelV2);
    CHECK(fx->params().get(CustomDrive::kDrive) == 25.0f && fx->params().get(CustomDrive::kGrain) == 50.0f);
}

TEST(unit, custom_drive_model3_latency_switch_and_safety) {
    CustomDrive d; d.prepare({48000, 64, 2});
    CHECK(d.latencySamples() == 64);              // Codex oversampler: 64 base samples at 2x / 4x
    d.setParam("oversampling", 0.f); auto x = makeSine(48000, 220, 0.3, 64); runEffect(d, x, nullptr, 64);
    CHECK(d.latencySamples() == 0);               // 1x: exact bypass of the oversampler
    d.setParam("model", 1.f); runEffect(d, x, nullptr, 64);
    CHECK(d.latencySamples() == Oversampler::latencyFor(0));
    // model switches while running: no NaN, bounded, fade-in after a switch
    CustomDrive s; s.prepare({48000, 128, 2});
    auto l = makeNoise(48000 * 2, 0.5, 3), r = l;
    l[100] = NAN; r[300] = INFINITY;
    for (size_t p = 0; p < l.size(); p += 128) {
        if (p % 9600 == 0) s.setParam("model", (float)((p / 9600) % 4));
        AudioBlock b; b.numChannels = 2; b.numSamples = 128; b.ch[0] = l.data() + p; b.ch[1] = r.data() + p; s.process(b);
    }
    CHECK(allFinite(l) && allFinite(r));
    CHECK(analysis::peak(l.data(), l.size()) < 8.0);
}
