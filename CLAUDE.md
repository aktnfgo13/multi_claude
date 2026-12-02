# CLAUDE.md — notes for coding agents working in this repository

**Read `AGENTS.md` first**, then `docs/AI_PROJECT_HANDOFF.md` (Quick Context) for the current state. Its mandatory requirements (R1–R6: modular architecture, JUCE/OS-independent core,
macOS/Windows common DSP and preset compatibility, ARM hardware portability, real-time safety and memory management,
preservation of existing models/presets) override anything below.

## Golden rules
* `mfx_core` (src/core, src/dsp, src/engine, src/presets, src/platform, src/neural) must never include JUCE or OS headers
  (except platform/ and the denormal helper). The plug-in is a thin wrapper.
* Audio thread (`Effect::process`, `Engine::process`): no allocation, locks, file I/O, logging. `tests/performance`
  counts allocations — keep it at zero.
* Every DSP block exposes physical/musical parameters through `ParameterSet`; ids are stable (presets depend on them).
  Never rename an id; add new parameters at the end of the list only if presets must stay compatible.
* Do not mark a feature done without a test. Do not create "measurement" data — SPICE and synthetic data must be
  labelled (`data_kind`).
* If you change `customDriveMapping`, the Biquad formulas or the oversampler, update `research/common/mfx_dsp.py`
  and run `python3 tests/parity/run_parity.py`.

* Reference project (Codex, `github.com/aktnfgo13/multi_effects`, Mac `~/Projects/multi-effects/codex_v0.8_multi_effects`):
  read-only — never modify it. Its code is not copied into this tree, with ONE owner-approved exception (D-082, 2026-12-01):
  the Custom Drive algorithm, ported as `src/dsp/drive/CodexDriveModel.h` (model 3). Never reuse its plug-in IDs.
* Plug-in identity: MFX Claude / manufacturer MfxL / subtype McL1 / com.mfxlab.mfxclaude. Do not change without a
  DECISION_LOG entry (hosts treat it as a different plug-in).
* Custom Drive has a `model` parameter (v0.4): 0 = v1 (v0.1, bit-exact), 1 = v2, 2 = v2 + ADAA, 3 = Codex v0.8 port
  (v0.9.2, default for new instances; must stay bit-identical to the Codex source — `test_custom_drive_codex.cpp`).
  Saves without "model" open as v2 with the old Drive 25 / Grain 50 defaults (legacy hook). Never change what an existing
  model sounds like; add a new model value instead (R6).
  After mapping changes also re-run `apps/mfx_compare_drive` and `tools/benchmark/preset_mapping_impact.py`.
* v0.6 types: `delay_tape_premium` (tape transport model), `delay_bbd_premium` (clocked BBD), `comp_fet` (feedback FET
  compressor). `delay` gained 5 appended stereo params whose defaults keep v0.5 output bit-identical — keep it so.
* v0.7 types: `gate_premium`, `eq_parametric_premium` (TPT SVF). `delay_bbd_premium` gained `model` (v1 = v0.6 bit-exact,
  legacy default) and `chips`. Host automation: all params (up to 24 per effect) since v0.8.
* v0.8 types: chorus/vibrato/phaser/univibe/flanger/tremolo/rotary `_premium` (src/dsp/modulation/PremiumMod.*).
  Host parameters: the 275-entry v0.2 layout is frozen (index = AU/VST3 ID); params 16..23 per slot are appended after it
  (version hint 2). Never insert host parameters before existing ones. Plug-in tests: `-DMFX_BUILD_PLUGIN_TESTS=ON`.
* v0.9 types: `reverb_spring_premium` (dispersive stretched all-pass loops), `reverb_hall_premium` (ER + 16-line FDN),
  `reverb_shimmer` (pitch-shifted FDN) in src/dsp/reverb/PremiumSpace.* — Freeze and wet-only Ducking. Legacy `reverb` and
  `reverb_plate_premium` are untouched (Plate v2 rejected, D-072). Tests: tests/audio/test_reverb_v09.cpp.
* v0.10 types: `pitch_shifter` (engine: Low Latency = PitchShifter v2 / Polyphonic HQ = PvShifter, reports latency), `octaver`,
  `harmonizer`, `whammy`, `micro_pitch` in src/dsp/pitch/ (shared PvShifter + YinTracker in PitchCore.*). Do not duplicate a
  pitch engine: reuse PitchShifter (PremiumSpace.h) / PvShifter. Engine dry/lane alignment buffers are 32768 samples (heap).
  Tests: tests/audio/test_pitch_v10.cpp.
* v0.12: Cabinet `ir_channels` (stereo IR = L/R kernels; saves without it = first channel), contiguous SoA convolution
  (bit-identical — keep the per-bin operation order), per-slot peaks `Engine::readSlotPeaks` + `PeakHoldMeter` (display only,
  never auto gain). CPU benchmark: `build/mfx_bench` (mean / p99 / max per block vs deadline). UI plan: docs/UI_ARCHITECTURE.md.
  Do not replace std::complex products in FFT.cpp: measured 2x slower for the phase vocoder (v0.12).
* Unverified items are written as NOT TESTED / BLOCKED. Never claim listening results; never call a GRU model "NAM".

## Build & test
```
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release && cmake --build build
./build/mfx_tests                 # all C++ tests   (--group unit|audio|integration|performance, --filter name)
python3 tests/parity/run_parity.py
python3 research/spice/run_spice.py validate      # needs ngspice
scripts/run_all_checks.sh         # everything above + benchmark
```
Plug-in: `-DMFX_BUILD_PLUGIN=ON [-DMFX_JUCE_DIR=...] [-DMFX_WITH_NAM=ON -DMFX_NAM_DIR=... -DMFX_EIGEN_DIR=...]`.

## Where things are
* Add an effect: implement `Effect` (or `ControlRateEffect` / `OversampledDrive`), register it in
  `src/engine/EffectFactory.cpp`, add it to CMake, the generic tests pick it up automatically
  (finite/bounded, block-size invariance, parameter description).
* Decisions: docs/DECISION_LOG.md. Experiments: docs/EXPERIMENT_LOG.md. Status: docs/INTEGRATION_REPORT.md
  (v0.1: docs/COMPLETION_REPORT.md). Open problems: docs/KNOWN_ISSUES.md. Parameters: docs/PARAMETER_SPECIFICATION.md.
* Visualize: `src/engine/AnalysisTap.h` (RT, SPSC) -> `src/engine/AnalysisWorker.*` (non-RT) -> `src/ui/AnalysisView.*`.
