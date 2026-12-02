# 통합 고도화 완료 보고서 (INTEGRATION_REPORT) — 2026-11-24

* 메인: MFX Claude v0.2.0, 브랜치 `integration/reference-project-review` (기준 태그 `baseline-v0.1`)
* 참고: Codex 버전 `~/multi_effects` (읽기 전용, 수정·복사 없음)
* 작업 환경: 클라우드 Linux x86_64(빌드·테스트·측정), 사용자 Mac 폴더는 브리지로 동기화만.
  **macOS 빌드·auval·Logic은 이 환경에서 실행할 수 없어 사용자 실행이 필요합니다.**

## A. 비교표 (요약 — 전체는 REFERENCE_PROJECT_COMPARISON.md)

| 기능 | Codex | Claude 기존 | 최종 | 이유 |
|---|---|---|---|---|
| Custom Drive 게인 구조 | D0 거의 클린 | D0부터 과포화 | v2 재설계 | 측정상 과포화·과압축 (REWRITE) |
| Headroom 의미 | 포화+레벨 | 포화만 | 50 % 보상 | 연주감 균형 (ADOPT 개념) |
| 클리핑 곡선 | 소프트 + 바이어스 | |z|^p | 해석적 니 + κ + β | 고차 배음·압축 감소 (REWRITE) |
| 오버샘플러 | 긴 Blackman, 지연 64 | 하프밴드, 지연 31–41 | 유지 | CPU 4배·지연 절반 (KEEP) |
| 호스트 파라미터 | 고정 | 동적, 수명 경쟁 | seqlock | RT 안전 (IMPROVE) |
| 테일 / 튜너 | — | 잘림 / 레이스 | 트레일 / atomic | (IMPROVE) |
| 앰프 저역 정밀도 | double | float | float | 오차 ≤ 0.17 dB (KEEP) |
| NAM SR | — | 바이패스 | 바이패스 | 리샘플러 (DEFER) |
| 시각화·Input System | 있음 | 없음 | 없음 | 이식 후보 (DEFER) |
| 플러그인 ID | Mefx/Mfx6 | Mfxp/Mfx1 | MfxL/McL1 | 덮어쓰기 방지 |

## B. 변경 사항 (커밋)
1. `RT stability` — SlotParameter seqlock 메타데이터(호스트 스레드에서 Effect* 미접근), 튜너 atomic 링버퍼,
   딜레이·리버브 트레일, 동시성 테스트 2종, ASan/UBSan/TSan 빌드 옵션(`MFX_SANITIZE`).
2. 빌드 식별 — 제품명 "MFX Claude", MfxL/McL1, com.mfxlab.mfxclaude, 창 우하단 버전·커밋, `mfx_render --version`.
3. `Custom Drive mapping v2` — 게인 스테이징, 해석적 니 곡선, κ 잔여 기울기, β 동작점, 클리핑 전 7.2 kHz LPF,
   엠퍼시스 축소, v1 보존(`customDriveMappingV1`), Python 미러·parity 갱신, 테스트 명세 갱신(D-018).
4. 진단 — `CustomDrive::readDiagnostics()`(입력 피크/RMS, 클리퍼 입력/Vth, 출력 피크, 게인 압축, 적용 값), 기본 off.
5. 공통 비교 하니스 `apps/mfx_compare_drive`, 그림 스크립트, 프리셋 영향 도구, 팩토리 프리셋 02/03/05 재조정.
6. 연구 — DDSP loss 설정 파일·Envelope loss·train/val/test·지연 정렬, 노브 매핑 방법 비교, SPICE 공차 스윕.
7. 문서 — PARAMETER_SPECIFICATION, REFERENCE_PROJECT_COMPARISON, KNOWN_ISSUES, INTEGRATION_REPORT 신규,
   DSP_SPECIFICATION·EXPERIMENT_LOG(E-012~018)·DECISION_LOG(D-016~029)·BUILD_GUIDE·USER_GUIDE·BENCHMARK_PROTOCOL·
   RESEARCH_PLAN·DEVELOPMENT_PLAN·README·CLAUDE.md·THIRD_PARTY_NOTICES 갱신. `scripts/macos_build_install_verify.sh` 추가.

## C. 성능표 (같은 Linux 기계, 같은 빌드)

| 항목 | Codex | Claude 전(v0.1) | Claude 후(v0.2) |
|---|---|---|---|
| Custom Drive CPU 1x/2x/4x (ns/샘플, 모노) | 157 / 668 / 1366 | 74 / 207 / 395 | 71 / 189 / 353 |
| Custom Drive 지연 2x/4x (샘플) | 64 / 64 | 31 / 39 | 31 / 39 |
| 앨리어싱 D50 H50 2x, 48 kHz | −74.4 dB | −22.8 dB | −51.3 dB |
| 앨리어싱 D0 H50 2x, 48 kHz | −83.6 dB | −51.8 dB | −92.9 dB |
| 전체 체인 실시간 배수 블록 32/128/512 | 측정 안 함(체인 구성 다름) | 14.9 / 14.9 / 15.1 | 15.1 / 15.0 / 14.7 |
| 오디오 스레드 힙 할당 | — | 0 | 0 |

## D. 상태

| 항목 | 상태 | 근거 |
|---|---|---|
| 기준 보존(태그·브랜치·Mac 스냅샷), Codex 무수정 | PASS | baseline-v0.1, `_snapshots/` |
| C++ 테스트 70개 | PASS | `tests/results/cpp_tests.json` |
| ASan/UBSan, TSan | PASS (경고 0) | `tests/results/sanitizer_*.txt` |
| Python/C++ parity | PASS | `tests/results/parity_report.json` |
| pluginval strictness 7 + GUI (VST3, Linux) | PASS | `pluginval_vst3_linux_strict7_v2.txt` |
| 플러그인 ID 분리 | PASS(코드) / NOT TESTED(Mac 설치) | BUILD_GUIDE §2 |
| macOS arm64 AU/VST3/Standalone 빌드 | NOT TESTED (v0.1은 사용자 빌드 성공) | 사용자 실행 필요 |
| auval | BLOCKED | macOS 필요 — 스크립트 제공 |
| Logic Pro 체크리스트 | BLOCKED | 사용자 |
| Custom Drive 공통 벤치마크(동일 노브·매칭 동작점, 44.1/48/96 kHz) | PASS | E-013 |
| Custom Drive 게인 스테이징·클린업 | PASS(측정) / NOT TESTED(청취) | E-013 |
| Custom Drive 고게인 앨리어싱·어택 압축 | PARTIAL | K-001, K-002 |
| 진단 기능 | PARTIAL (코어 API PASS, UI NOT IMPLEMENTED) | K-006 |
| 프리셋 영향 문서화·재조정 | PASS(레벨) / NOT TESTED(청취) | PARAMETER_SPECIFICATION §2 |
| 트레일 / 튜너 레이스 / 파라미터 수명 | PASS | E-012 |
| NAM 리샘플링 | NOT IMPLEMENTED (DEFER) | K-005 |
| ADAA | NOT IMPLEMENTED (DEFER) | D-023 |
| ABX 청취 | NOT TESTED (세트 생성만) | K-010 |
| DDSP loss 설정·Envelope loss·분할·지연 정렬 | PASS(기능) / 정확도 개선 없음 | E-016 |
| 노브 매핑 방법 비교 | PASS | E-017 |
| SPICE 공차 스윕 | PASS(시뮬레이션) | E-018 |
| Gray-box / Architecture Search | NOT IMPLEMENTED (DEFER) | D-025 |
| Undo/Redo, Tap Tempo UI | NOT IMPLEMENTED | K-008 |
| Windows 빌드 | NOT TESTED | — |

## E. 실행 결과 (명령)
```
./build/mfx_tests                                   → 70 passed, 0 failed
build-asan / build-tsan mfx_tests                   → 경고 0
python3 tests/parity/run_parity.py                  → PASS
xvfb-run pluginval --strictness-level 7 (MFX Claude.vst3) → SUCCESS
./build/mfx_compare_drive <out> [--quick] [--fs] [--os] → tests/results/compare_drive/*
python3 tools/benchmark/preset_mapping_impact.py    → 프리셋 레벨 차 ≤ 0.2 dB
python3 research/ddsp/train_ddsp.py --loss-config … → E-016
python3 research/parameter_mapping/compare_mapping_methods.py → E-017
python3 research/spice/run_spice.py tolerance …     → E-018
```

## F. 사용자 확인 항목
1. Mac에서 `cd ~/multi_effects_claude && bash scripts/macos_build_install_verify.sh` 실행 → 출력된 로그 파일
   (`tests/results/macos_verify_*.txt`, `auval_*.txt`) 결과 알려주기.
2. Logic 체크리스트 10항목(BUILD_GUIDE §2).
3. 청취: `audio/compare_drive_v2/abx/trial_NN`의 A·B·X 중 X가 어느 쪽인지 기록한 뒤 정답 키 열기. 렌더는 합성 기타 신호입니다.
4. Custom Drive v2 감각: Drive 0–30에서 기타 볼륨을 줄였을 때의 클린업, Drive/Headroom 역할 구분, 고게인 fizz.
5. 프리셋 02/03/05가 의도한 느낌인지(레벨만 맞춤).
6. Headroom 부분 보상(D-019) 방향이 맞는지 — 완전 보상(v1식)과 Codex식 중 선호.

## G. 향후 계획
1. K-001/K-002: 1차 ADAA(해석적 곡선이라 적용 가능) → 같은 하니스로 Codex와 재비교. 
2. 실제 DI 녹음·Jan Ray 복각 루프백 측정으로 하니스·DDSP 재실행(합성 신호 한계 해소).
3. NAM 리샘플러, 진단 UI, Undo/Redo.
4. Codex 고유 기능 이식 검토(시각화, Input System, preset 내장 IR) — 재구현, 사용자 승인 후.
5. Gray-box / Architecture Search는 실측 데이터 확보 후.

---
# 추가: Codex 기능 격차 해소 v1 (2026-11-24, 기준 커밋 3f823fa, **미커밋**)

| 항목 | 상태 | 근거 |
|---|---|---|
| 분석 탭(SPSC) + 워커 | PASS | `integration.analysis_*` 5개, TSan/ASan 경고 0 |
| 분석 ON/OFF 출력 동일 | PASS | `analysis_tap_does_not_change_output`(비트 동일) |
| 콜백 할당/해제 0 (탭 ON, 큐 넘침, 토글) | PASS | `performance.no_heap_allocation_or_free_with_analysis_tap` |
| Waveform / Spectrum 계산 | PASS | 정렬 오차 < 1e-4, 빈 중심 사인 −6 dBFS ±0.2 dB |
| Waveform / Spectrum UI | PARTIAL | Linux 오프스크린 렌더 확인, pluginval GUI 통과 / Logic NOT TESTED |
| 입력 시스템 보완(원본 피크, HOT, 비유한 가드, 공칭 눈금) | PASS(코어) / NOT TESTED(Logic 표시) | `input_meters_source_peak_hot_and_nonfinite_guard` |
| 캐비닛 IR 참조·이동·누락·해시 | PASS | `cabinet_ir_reference_survives_moves_and_missing_files` |
| 팩토리 프리셋 5종 출력(골든 렌더) | PASS — 변경 전과 비트 동일 | `mfx_render` 렌더 cmp |
| Custom Drive v2 회귀 | PASS | audio custom_drive 13개 + 골든 렌더 |
| C++ 전체 | PASS 78개 | `tests/results/cpp_tests.json` |
| pluginval strictness 7 (VST3 Linux) | PASS | `pluginval_vst3_linux_strict7_v3_analysis.txt` (스펙트럼 표시점 미세 조정 전 빌드) |
| arm64(사용자 Mac의 Linux VM) 코어+테스트 | PASS 78/78 | `tests/results/arm64_linux_vm_tests.txt` |
| macOS AU 후보 빌드 / auval | NOT TESTED | macOS 툴체인 필요(K-026) |

---
# 추가: v0.4 Sound Engine Expansion (2026-11-25)

| 항목 | 상태 | 근거 |
|---|---|---|
| 플러그인 ID 확인·고정 (MfxL/McL1), 구형·Codex AU 보존 | PASS | Mac `auval -a`: 3개 공존 (`macos_verify_20261124-174619.txt`) |
| Custom Drive v1 = v0.1 출력 | PASS (비트 동일 4설정) | `/tmp` v0.1 빌드(e1515b2) vs `--set model=0` cmp |
| Custom Drive v2 = 기존 출력 | PASS (팩토리 01–05 비트 동일) | 골든 렌더 cmp |
| v2 + ADAA 앨리어싱 개선 | PASS (2x D75/D100 −20 dB) | `custom_drive_model_parameter_and_versions`, `mfx_compare_drive --claude-model 2` |
| AB763 톤스택 디지털 = 아날로그 | PASS (±0.35 dB) | `ab763_tone_stack_*` |
| AB763 동작점·볼륨 브레이크업·SR 독립 | PASS | `ab763_*` 4개 |
| 프리셋 저장·복원 (amp + cabinet, model 없는 프리셋 → v2) | PASS | `ab763_preset_roundtrip_with_cabinet`, `custom_drive_preset_without_model_loads_v2`, 팩토리 06 로드 |
| 콜백 할당/해제 0 (ADAA, 모델 전환, AB763) | PASS | `no_heap_allocation_or_free_ab763_and_custom_drive_adaa` |
| C++ 전체 | PASS 86/86 | `tests/results/cpp_tests.json` |
| ASan/UBSan (audio) | PASS 0건 | `sanitizer_asan_v04_audio.txt` |
| pluginval strictness 7 (VST3 Linux) | PASS | `pluginval_vst3_linux_strict7_v04.txt` |
| arm64 (사용자 Mac의 Linux VM) 코어+테스트 | PASS 86/86 | `tests/results/arm64_linux_vm_tests_v04.txt` |
| macOS AU 빌드·auval·Logic | NOT TESTED | 사용자 Mac 1회 검증 대기(K-031) |

---
# 추가: v0.5 Premium Audio Engine (2026-11-25)

| 항목 | 상태 | 근거 |
|---|---|---|
| v0.4 Mac 네이티브(사용자 실행) | PASS: 빌드, 86/86, auval | `tests/results/macos_verify_20261125-092920.txt` |
| 설치 AU 식별 확인(읽기 전용) | DONE | BUILD_GUIDE §2-1 |
| 팩토리 01–06 = v0.4 출력 | PASS (비트 동일) | v0.4 빌드(0518cc3) vs 후보 cmp |
| Custom Drive v1/v2/v2+ADAA(보정 Off) = v0.4 | PASS (비트 동일) | cmp |
| AB763 M1 = v0.4 | PASS (비트 동일) | cmp |
| Legacy reverb = v0.4 | PASS (비트 동일) | cmp |
| AB763 M2 (구조·NFB·부하·Sag·SR 독립·극단 입력) | PASS | `ab763_m2_*` 6개 |
| Custom Drive ADAA 보정·수치 안정성 | PASS | `custom_drive_adaa_*` 2개 |
| Premium Plate (RT60, 주파수별 감쇠, NED, 상관, 안정성, 트레일, 메모리) | PASS | `premium_plate_*` 4개 |
| 콜백 할당/해제 0 (M2 + Plate + ADAA + 모델 전환) | PASS | performance |
| C++ 전체 | PASS 97/97 | `cpp_tests.json` |
| ASan/UBSan (audio) | PASS 0건 | `sanitizer_asan_v05_audio.txt` |
| pluginval strictness 7 (VST3 Linux) | PASS | `pluginval_vst3_linux_strict7_v05.txt` |
| Linux arm64 VM (사용자 Mac, g++ 11.4) | PASS 97/97 | `arm64_linux_vm_tests_v05.txt` |
| macOS v0.5 빌드·auval·Logic | NOT TESTED | K-037 |

---
# 추가: v0.6 Premium Delay & Dynamics (2026-11-25)

| 항목 | 상태 | 근거 |
|---|---|---|
| 팩토리 01–07, `delay` 3모드×3라우팅, compressor, limiter, Premium Plate = v0.5 | PASS (비트 동일) | v0.5 빌드(5b32e1a) vs 후보 `mfx_render` cmp |
| Tape Echo (시간·헤드, 반복 어두워짐, 자기 발진 제한, Wow/Flutter 대역, 시간 변경, 주파수별 포화, 메모리) | PASS | `tape_echo_*` 5개 |
| BBD (시간·대역·앨리어싱, 컴팬더, 피드백·시간 변경·변조, 스테레오·메모리) | PASS | `bbd_*` 4개 |
| FET (정적 곡선, 어택·프로그램 의존 릴리즈, THD/IMD·Character·Mix, 극단 입력 44.1–192 kHz) | PASS | `fet_comp_*` 4개 |
| Delay 스테레오 보강, 새 블록 바이패스 트레일 | PASS | `stereo_delay_v06_*`, `v06_new_blocks_keep_trails_on_bypass` |
| 일반 테스트(유한·경계 44.1/48/96 kHz × 블록 1/17/512, 블록 크기 불변) | PASS | 자동 포함 |
| 콜백 할당/해제 0 (FET + Tape + BBD + Delay, 실행 중 파라미터 변경) | PASS | performance |
| C++ 전체 | PASS 113/113 | `cpp_tests.json` |
| ASan (v0.6 관련 테스트) | PASS 0건 | `sanitizer_asan_v06.txt` |
| pluginval strictness 7 (VST3 Linux, GUI 테스트 제외) | PASS | `pluginval_vst3_linux_strict7_v06.txt` |
| Linux arm64 VM (사용자 Mac, g++ 11.4) | PASS 113/113 | `arm64_linux_vm_tests_v06.txt` |
| macOS v0.6 빌드·auval·Logic, 청취 | NOT TESTED | K-045 |

---
# 추가: v0.6.1 AB763 M2 DI 히스 진단 (2026-11-25)
| 항목 | 결과 | 근거 |
|---|---|---|
| 원본 DI(026.wav, 44.1 kHz/16 bit) 조용한 구간 | RMS −63.3 dBFS(저역 위주), 1–22 kHz 백색 바닥 약 −74.5 dBFS RMS(16 bit 양자화보다 27 dB 높음), 피크 −16.6 dBFS | `tools/benchmark/di_noise_analysis.py` |
| 조용한 구간 출력 = 선형 증폭된 원본 잡음 | 실제/예측(|H|²×입력) 200 Hz 이상 ±0.1 dB, 코히어런스 ≥ 0.994 | 동 |
| 디지털 무음 입력(44.1/48/96 kHz) | M1·M2 출력 정확히 0, 발진 없음 | 동, 새 테스트 |
| DSP 자체 잡음(−120 dBFS 사인 입력) | 출력 잡음 바닥 M1 −116 / M2 −108 dBFS(float 연산 잡음) — 원본 잡음보다 약 50 dB 낮음 | 동 |
| 결함 | M2 피드백 경로 LPF → 10–20 kHz 피크(샘플레이트 의존). 수정 후 M2 10–20 kHz 잡음 −5 dB, 조용한 구간 SNR 23.9 → 26.2 dB(M1 29.8) | K-046, D-059 |
| 회귀 | 팩토리 01–06 비트 동일, M1 비트 동일, 07–09(M2 포함) 캐비닛 후 대역 차 ≤ 0.5 dB, C++ 114/114 | |

---
# 추가: v0.7 Premium Gate / EQ / BBD Refinement (2026-11-25)
| 항목 | 상태 | 근거 |
|---|---|---|
| 기준 확인: `ef6c9da`, C++ 114/114 | PASS | 작업 전 실행 |
| 팩토리 01–09, BBD v1(20/300/800 ms × FB 40/105), noise_gate, parametric_eq, graphic_eq, filter = v0.6.1 | PASS (비트 동일) | v0.6.1 빌드 vs 후보 cmp |
| Premium Gate (임계·히스테리시스·익스팬더·어택/서스테인·적응 릴리즈·SC HPF·링크·안전성) | PASS | `gate_premium_*` 6개 |
| Premium EQ (응답·위상·대역·스윕·타입 전환·Nyquist·디노멀·투명성) | PASS | `eq_premium_*` 4개 |
| BBD v2 (다중 칩 비교, 기본값·레거시·발진, 컴팬더 저레벨, 시간·변화) | PASS | `bbd_v2_*` 4개 |
| 전체 체인(Gate→Comp→Drive→Amp→Cab→EQ→BBD→Plate) 44.1/48/96 kHz: 피크 −16…−14 dBFS, 트레일 유지(게이트 닫힘 후 꼬리 −46 dBFS vs 바닥 −96), 지연 62샘플 보고, 자동화·프리셋 왕복·전환 | PASS | `v07_full_chain_*` |
| 026.wav(실제 DI, 저장소 외부): 조용한 구간 감쇠 Premium Gate −49.5 dB / 기존 −10.1 dB(임계 −52), 어택·연주 RMS 변화 0.00 dB | 측정 | 아래 표 |
| 콜백 할당 0 (타입 크로스페이드·칩 변경·모델 변경 포함) | PASS | performance |
| C++ 전체 | PASS 130/130 | `cpp_tests.json` |
| ASan (v0.7 관련) | PASS 0건 | `sanitizer_asan_v07.txt` |
| pluginval strictness 7 (VST3 Linux, GUI 테스트 제외) | PASS | `pluginval_vst3_linux_strict7_v07.txt` |
| Linux arm64 VM (사용자 Mac, g++ 11.4, macOS 네이티브 아님) | PASS 130/130 | `arm64_linux_vm_tests_v07.txt` |
| EQ 응답 곡선 화면, macOS·auval·Logic, 청취 | NOT TESTED | K-051 |

026.wav 게이트 비교(게이트 단독, 임계 −52 dBFS / −46 dBFS):
| 게이트 | 조용한 구간 감쇠 | 1–20 kHz 히스 감쇠 | 연주 RMS 변화 | 어택(10 ms) | 저레벨 꼬리 평균 이득 | 개폐 횟수 |
|---|---|---|---|---|---|---|
| noise_gate(기존) −52 | 10.1 dB | 22.6 dB | 0.00 | 0.00 | −3.5 dB | 3 |
| gate_premium Gate −52 | 49.5 dB | 60.0 dB | 0.00 | 0.00 | −4.1 dB | 4 |
| gate_premium SC HPF 끔 −52 | 2.7 dB | 12.7 dB | 0.00 | 0.00 | −2.0 dB | 8 |
| gate_premium Expander −52 | 8.9 dB | 23.1 dB | 0.00 | 0.00 | −1.4 dB | 10 |
| noise_gate(기존) −46 | 19.2 dB | 42.7 dB | 0.00 | −0.08 | −5.8 dB | 3 |
| gate_premium Gate −46 | 52.6 dB | 60.0 dB | 0.00 | 0.00 | −5.2 dB | 4 |
| gate_premium Expander −46 | 26.3 dB | 39.9 dB | 0.00 | 0.00 | −3.0 dB | 4 |

---
# 추가: v0.8 Premium Modulation & Host Automation (2026-11-25)
| 항목 | 상태 | 근거 |
|---|---|---|
| 기준 확인: `20e85e4`, 130/130 | PASS | 작업 전 |
| 팩토리 01–10, 기존 chorus/flanger/phaser/tremolo/vibrato, Gate/EQ/BBD/Tape/FET/AB763/Custom Drive/Plate = v0.7 | PASS (비트 동일) | v0.7 빌드 vs 후보 cmp |
| 새 모듈레이션 7종 측정 테스트(보간 비교 포함) | PASS | `test_modulation_v08.cpp` 9개 |
| 일반 테스트(44.1/48/96 kHz × 블록 1/17/512 유한·경계, 블록 크기 불변), 극단 파라미터·NaN·무음(44.1–192 kHz) | PASS | 자동 + `premium_modulation_extremes_*` |
| 콜백 할당 0 (모드·스테이지·속도 변경 포함) | PASS | performance |
| C++ 전체 | PASS 141/141 | `cpp_tests.json` |
| ASan (v0.8 관련) | PASS 0건 | `sanitizer_asan_v08.txt` |
| 호스트 파라미터 레이아웃(실제 Processor, 헤드리스) | PASS | `plugin_host_params_v08.txt` |
| pluginval strictness 7 (VST3 Linux, GUI 제외, `--timeout-ms` 연장) | PASS | `pluginval_vst3_linux_strict7_v08.txt`, K-054 |
| Linux arm64 VM (사용자 Mac, g++ 11.4, macOS 네이티브 아님) | PASS 141/141 | `arm64_linux_vm_tests_v08.txt` |
| macOS·auval·Logic(오토메이션·로딩), 청취 | NOT TESTED | K-053, K-058 |

---
# 추가: v0.9 Premium Reverb & Ambient Engine (2026-11-26)
| 항목 | 상태 | 근거 |
|---|---|---|
| 기준 확인: `dccc7ec`, 141/141, 작업 트리 깨끗 | PASS | 작업 전 |
| 팩토리 01–12, 구형 `reverb` 5모드, Premium Plate v1, v0.8 모든 이펙트(블록 64/256) = v0.8 | PASS (비트 동일 107/107) | v0.8 빌드 vs 후보 `cmp` |
| Premium Spring 분산·RT60·Drive·Width | PASS | `spring_premium_dispersion_decay_and_drive` |
| Premium Hall 대역 RT60·ER·스테레오·Size 무클릭·변조 음정·바닥 | PASS | `hall_premium_*` 3개 |
| Shimmer 시프트 정확도·구조 비교·장시간 안정 | PASS | `shimmer_*` 2개 |
| Freeze(Hall·Shimmer) 전환·유지·해제 | PASS (드리프트 −2.6/−3.3 dB/분, K-059) | `freeze_captures_holds_and_releases` |
| Ducking 웻 전용·복귀·무클릭 | PASS | `ducking_is_wet_only_recovers_and_keeps_tails` |
| 44.1/48/96/192 kHz × 블록 1/17/128/512, 전 파라미터 최대·NaN/Inf·무음 | PASS | `premium_reverb_extremes_*` + 일반 테스트 |
| 콜백 할당 0 (Size·Freeze·Interval·Structure·Character 변경 포함) | PASS | `no_heap_allocation_or_free_v09_reverbs` |
| Plate v2 | 구현 안 함(측정 혼재) | DECISION_LOG D-072 |
| C++ 전체 | PASS 151/151 (141 + 10) | `cpp_tests.json` |
| ASan (v0.9 관련) | PASS 0건 | `sanitizer_asan_v09.txt` |
| 호스트 파라미터 레이아웃(헤드리스 Processor) | PASS | host test |
| pluginval strictness 7 (VST3 Linux, GUI 제외, `--timeout-ms` 연장) | PASS | `pluginval_vst3_linux_strict7_v09.txt` |
| Linux arm64 VM (사용자 Mac, macOS 네이티브 아님) | 아래 결과 파일 참조 | `arm64_linux_vm_tests_v09.txt` |
| macOS·auval·Logic, 청취 | NOT TESTED | K-053, K-062, K-060, K-061 |

리버브 지표(48 kHz IR, mix 100, `tests/results/reverb_metrics_v09.json`):
| 타입 | RT60 125/500/2k/8k (s) | NED 50/150 ms | L/R 상관 | 꼬리 피키니스 |
|---|---|---|---|---|
| Premium Hall T=3 (ER 0) | 3.69 / 3.16 / 2.54 / 1.49 | 0.34 / 0.97 | −0.05 | 7.97 dB |
| Premium Spring 기본 | 2.53 / 2.57 / 1.54 / 1.15 | 0.67 / 0.63 | 0.45 | 14.3 dB |
| Shimmer T=8 | 8.06 / 8.13 / 8.09 / 4.97 | 0.12 / 0.93 | −0.04 | 9.45 dB |
| Plate v1 (참고) | 3.10 / 2.85 / 2.51 / 1.87 | 0.56 / 0.75 | −0.01 | 8.89 dB |
| 구형 Hall T=3 (참고) | 3.01 / 2.85 / 1.94 / 0.57 | 0.53 / 0.96 | −0.05 | 7.37 dB |
| 구형 Spring (참고) | 2.10 / 1.85 / 0.92 / 0.30 | 0.58 / 0.33 | −0.01 | 13.4 dB |

---
# 추가: v0.9.1 Reverb Stability & Freeze Refinement (2026-12-01)
| 항목 | 상태 | 근거 |
|---|---|---|
| 기준: `7335c38`, Mac 사본 = 같은 커밋(미커밋 Mac 로그 3개 보존 후 커밋) | 확인 | `tests/results/*_20261126-130556.txt` |
| K-059 Freeze 드리프트 (노이즈 60 s: v0.9.0 Hall −3.09 / Shimmer −3.58 dB, 8 kHz −19.2/−19.6 dB → v0.9.1 +0.03/+0.07 dB, 8 kHz +0.07/+0.13 dB) | PASS | `freeze_v091_long_hold_level_spectrum_and_stereo`, 개발 측정 300 s 0.035 dB |
| 멀티톤 60 s ±0.5 dB, 코드 2분 추세 ≤ 0.03 dB, L/R 상관 ≈ 0, 44.1/96 kHz | PASS | 동 테스트 + 개발 측정 |
| 프리즈 중 Size 변경 보류(출력 동일), 전환·해제 무클릭 | PASS | `freeze_v091_size_change_while_frozen_is_held`, `freeze_captures_holds_and_releases`(드리프트 < 0.5 dB로 강화) |
| Bypass 시 Freeze 해제 → 감쇠 (−36 dBFS → 5 s 뒤 −143 dBFS), 무클릭 | PASS | `freeze_v091_bypass_releases_freeze_and_tail_decays` |
| Shimmer v2 시프터: 최대 리플 v1 9.1–21.6 dB → 0.61 dB (4간격 × 3 SR), 음정 < 1 cent, 장시간 안정(5간격) | PASS | `shimmer_v091_*` |
| 빠른 Freeze 토글(60 ms), Freeze+Ducking, 모노 입력, 바이패스 꼬리 | PASS (개발 측정, 엔진 경로) | `/tmp` 하니스 — 수치는 DSP_SPECIFICATION v0.9.1 절 |
| 프리셋 전환 | 3 ms 페이드 후 교체(클릭 없음), 꼬리 스필오버 없음 | K-064 |
| v0.9.0 비트 동일: 프리셋 01–14(2신호), 기존 이펙트 전부(블록 64/256), Hall 비기본 3, Shimmer v1 4, 구형 reverb 5 | PASS 122/122 | v0.9.0 빌드 vs 후보 `cmp` |
| Shimmer 새 인스턴스 기본(v2) 소리 변화 | 의도된 변화 | D-079 |
| C++ 전체 | PASS 156/156 | `cpp_tests.json` |
| ASan+UBSan (변경 영역) | PASS 0건 | `sanitizer_asan_v091.txt` |
| CPU (48 kHz 스테레오, 같은 머신 교대 2회): Hall 3.47–3.57 → 3.61 %, Shimmer 3.13–3.27 → 3.71–3.96 %, Spring·Plate 변화 없음 | 측정 | `per_effect_cost` |
| Linux arm64 VM (사용자 Mac, macOS 네이티브 아님): 변경 영역 + 일반 테스트 17개 PASS | PASS | `arm64_linux_vm_tests_v091.txt` |
| Mac 작업 폴더 동기화 7335c38 → f76c16c (fast-forward, Mac 로그 3개 내용 동일 확인 후 보존) | 완료 | — |
| macOS v0.9.1 AU 빌드·auval (설치된 AU는 여전히 0.9.0+7335c38) / Logic 청취 | NOT TESTED (사용자 실행 필요) | K-062 |

---
# 추가: v0.9.2 Custom Drive = Codex 기준 (2026-12-01)
| 항목 | 상태 | 근거 |
|---|---|---|
| 감사: Claude v0.9.1 vs Codex b02124c (Headroom/Crunch/Drive 스윕, CPU, 기능 목록, DI 블라인드 A/B 7세트) | 완료 | `docs/CUSTOM_DRIVE_AUDIT_2026-12.md` |
| model 3 = Codex 알고리즘 이식, 원본과 비트 동일 135/135 조합 | PASS | 감사 하니스(저장소 밖) |
| 저장소 테스트: 원본 기준 렌더 4종 비교, 기본값·legacy, 지연·모델 전환·NaN | PASS | `test_custom_drive_codex.cpp` |
| v2 전용 기존 테스트는 model 1을 명시(의도 유지), 엔진 지연 테스트 2개도 v2 명시 | 수정 | `test_custom_drive.cpp`, `test_engine.cpp`, `test_amp_ab763.cpp` |
| v0.9.1 대비 비트 동일: 프리셋 01–14(2신호), 다른 이펙트 전부, Custom Drive v1/v2/ADAA 9설정 | PASS 119/119 | 렌더 `cmp` |
| 새 Custom Drive 기본 소리(model 3) | 의도된 변화 | D-082 |
| Custom Drive NaN 입력 가드(직접 호출 경로) | 추가 | K-067 |
| macOS arm64 네이티브 v0.10(7aba33f, 사용자 실행 12-02 15:10·15:14) | PASS: 빌드·C++ 170/170·auval | `tests/results/macos_*_20261202-151054/151440.txt` |
| macOS v0.11 빌드·auval·Logic 청취 | NOT TESTED | 사용자 실행 필요 |

---
# 추가: v0.10 Premium Pitch Engine (2026-12-02)
| 항목 | 상태 | 근거 |
|---|---|---|
| 기준 `80d7565`, Mac 사본 동일 커밋 + 미커밋 Mac 로그 3개(v0.9.2 빌드·159/159·auval PASS) 보존·커밋 | 확인 | `tests/results/*_20261201-115645.txt` |
| 기존 피치 감사 / 경로 A·B·C 비교 / F0 검출 3방식 비교 | 완료 | `DSP_SPECIFICATION.md` Premium Pitch 절 |
| `pitch_shifter` 음정(< 1 c, 두 엔진), 코드·디스토션 코드, 지연 보고(HQ 4096), L=R 일관, 반음 점프 무클릭, mix 0 = 드라이(정렬), 엔진 전환 | PASS | `pitch_shifter_*` |
| PV 44.1/48/96 kHz 음정·스테레오, YIN B1–B5 | PASS | `pitch_v10_*` |
| `octaver` Clean/Vintage 82/110/196 Hz 서브 음정(< 3.5 c)·레벨, 무음 | PASS | `octaver_*` |
| `octaver` 코드 입력 시 보이스 차단 | 동작 안 함(기록) | K-071 |
| `harmonizer` 스케일 논리, G 메이저 멜로디 8/8 | PASS | `harmonizer_*` |
| `whammy` 20 ms 무작위 익스프레션 무클릭, 토 다운 음정, CC 11 매핑 | PASS | `whammy_*`, `pitch_v10_whammy_midi_*` |
| `micro_pitch` 디튠 ±9 c(±1), 모노 합산 대역 편차 1.8 dB | PASS | `micro_pitch_*` |
| 44.1/96/192 kHz × 블록 1/17/512, 최대 설정, NaN/Inf | PASS | `pitch_v10_extremes_*` + 일반 테스트 |
| 콜백 할당 0(엔진 전환·키·익스프레션·캐릭터 변경 포함) | PASS | `pitch_v10_no_heap_allocation_in_callback` |
| v0.9.2 비트 동일: 프리셋 01–14(2신호), 기존 이펙트 전부(블록 64/256), Custom Drive 4모델 8x | PASS 116/116 | 렌더 `cmp` |
| C++ 전체 | PASS 170/170 | `cpp_tests.json` |
| ASan+UBSan | PASS 0건 | `sanitizer_asan_v10.txt` |
| CPU(스테레오 48 kHz, 전체 테스트 중): pitch_shifter LL 0.66 %, HQ ≈ 1.8 %(하니스), octaver 2.41 %, harmonizer 1.60 %, whammy 0.57 %, micro_pitch 0.72 % | 측정 | `per_effect_cost` |
| Linux arm64 VM(사용자 Mac, macOS 네이티브 아님): Pitch 7종 + extremes + Custom Drive model 3 기준 렌더 + 프리셋·블록·바이패스·병렬 13개 PASS | PASS | `arm64_linux_vm_tests_v10.txt` |
| Mac 작업 폴더 80d7565 → 3591708(fast-forward, Mac 로그 보존) | 완료 | — |
| 플러그인 빌드(Pitch 카테고리 색상 추가) | Linux 미빌드 — Mac 스크립트로 확인 필요 | — |
| macOS·auval·Logic 청취 | NOT TESTED | K-068 |

---
# 추가: v0.11 Premium Amp / Drive / Cabinet Quality (2026-12-02)
측정은 Linux x86_64 클라우드(Release, 2코어 공유 VM). 청취 결과 아님. 세부 수치 `tests/results/v011_measurements.txt`.

| 항목 | 상태 | 근거 |
|---|---|---|
| AB763 M1/M2 클린·응답·노이즈 이득 | 측정, 결함 없음 | M2 vol 2–10 소신호 이득 −11.5…24.8 dB, 1 kHz 기준 50 Hz +4.8 / 500 Hz −5.4 / 12–19 kHz 약 +13 dB, 노이즈 이득이 응답을 따름(K-046 유지) |
| AB763 레이트·OS 일관성 | 측정, 결함 없음 | 44.1/48/96 kHz × 1/2/4x 응답 편차 < 0.6 dB(K-033 재발 없음), 강한 구동 레벨 ±0.13 dB·THD 10.6–11.0 % |
| AB763 브레이크업·다이내믹스 | 측정 | M2 1 dB 압축 시작 vol 4/6/8/10 = −4/−12/−22/−30 dBFS, 18 dB 입력 차 → 17.9/16.8/13.1 dB(vol 4/6/8), 볼륨 클린업 THD 10.7 → 1.1 % |
| AB763 IMD·Sag | 측정 | SMPTE IMD M2 vol 4 3.2 %, vol 8 34.7 %; B+ 419.5 V 무신호, 음 엔벨로프 따라 약 12.8 V 강하 |
| AB763 M2 앨리어싱/비주기 성분 | OPEN K-075 | 하모닉 톤 2–20 kHz 비하모닉 −17 dB(2x)/−26 dB(8x), M1 −56 dB(바닥). M3 실험 2–4 dB 개선 → 기각(D-091) |
| Custom Drive model 3 | 측정, 결함 없음 | 기본값 g0 6.5 dB, THD 0.34 %, 앨리어싱 −91.5 dB(2x)/−55.9 dB(1x), IMD 0.4/6.6/49.6 %(drive 30/60/90), 18 dB 입력 차 → 17.6/15.7/10.3 dB, Codex 출력과 비트 동일 유지 |
| Cabinet IR 응답·레이트 | FIXED K-077 | 합성 IR(자체 설계, 라이선스 무관): 48 kHz 0.00 dB/0°, 44.1 kHz IR +0.74 → 0.00, 96 kHz IR −6.02 → 0.00 dB, Normalize 4.34/4.71/7.72 → 4.71 dB, 지연 0 |
| Cabinet 누락 IR·실시간 교체·프리셋 | PASS(기존 테스트) | `integration.cabinet_ir_reference_survives_moves_and_missing_files`, 동시성 테스트, `ab763_preset_roundtrip_with_cabinet` |
| 게인 스테이징(체인) | 측정, K-034 | 입력 피크 −6/−12/−18 dBFS → Custom Drive m3 → M2 → Cabinet: vol 4 출력 피크 −0.1/−3.2/−7.8, vol 6–10 +0.9…+8.0 dBFS. DC ≤ −77 dBFS |
| CPU(x86, 모노 48 kHz, 128블록 평균) | 측정 | M2 1x/2x/4x 2.1/4.7/9.6 %, M1 2x 1.3 %, Model 3 1x/2x/4x 2.1/8.7/12.5 %, v2 2x 1.6 %, 캐비닛 심 0.13 %, IR 0.2/0.5/2 s 2.1/4.2/16.6 %(수정 전 3.3/7.6/32.4 %) |
| v0.10 비트 동일 | PASS 126/126 + Cabinet IR 렌더(x86, arm64 VM 모두) | `/tmp/reg/run11.sh`(v0.10 = 7aba33f) — 프리셋·전 이펙트·블록 64/256·Custom Drive 0–3 |
| Linux arm64 VM(사용자 Mac, macOS 네이티브 아님) | PASS: cabinet·custom_drive·ab763·preset·block·bypass·parallel 60개, Cabinet IR 출력 v0.10과 비트 동일 | `tests/results/arm64_linux_vm_tests_v11.txt` |
| 실제 DI 분석 | NOT TESTED | 지정 경로 `~/Documents/ChatGPT/기타` 없음(연결된 `ChatGPT` 폴더에는 `멀티` 링크만) |
| 상용 기준(UAFX Dream '65, Fractal, Jan Ray) | NOT VERIFIED | 기준 데이터 없음 |
| macOS arm64 네이티브 v0.10(7aba33f, 사용자 실행 12-02 15:10·15:14) | PASS: 빌드·C++ 170/170·auval | `tests/results/macos_*_20261202-151054/151440.txt` |
| macOS v0.11 빌드·auval·Logic 청취 | NOT TESTED | 사용자 실행 필요 |

---
# 추가: v0.12 Performance Optimization & Product Stabilization (2026-12-02)
측정: Linux x86_64 클라우드 VM(2코어 공유, Release). 시간 측정은 잡음이 커서(바뀌지 않은 코드도 ±30 %) 확정 비교는 callgrind 명령어 수로 함. 청취 아님.

| 항목 | 상태 | 근거 |
|---|---|---|
| macOS arm64 네이티브 v0.11(c3c2ba3, 사용자 12-02 16:41) | PASS: 빌드·C++ 171/171·auval | `tests/results/macos_*_20261202-164107.txt` |
| CPU 기준 측정 도구 | 추가 | `apps/mfx_bench`(44.1/48/96 kHz × 64/128/256/512, 평균·p99·최대·여유), `tests/results/bench_v012_baseline_x86.csv` / `bench_v012_x86.csv` |
| Cabinet 컨볼루션 최적화(SoA·링 축소) | PASS, 비트 동일 | callgrind: 200 ms IR 97.3 → 74.0 M(−24 %), 2 s IR 648.9 → 410.1 M(−37 %). 시간: 2 s IR 48 kHz/128 9.6 → 4.2 %, 96 kHz/64 34.5 → 17.8 %, 500 ms 2.7 → 1.3 % |
| 비균일 분할 컨볼루션 | 보류 | 합산 순서 변경 → 비트 동일 불가, 일반 캐비닛 IR(≤ 200 ms)은 이미 ≤ 1 %(48 kHz) |
| FFT `std::complex` 곱 명시화 | 기각 | 위상 보코더 약 2배 느려짐(A/B 측정) → 되돌림 |
| AB763 M2 CPU | 검토, 변경 없음 | callgrind: 출력관 `tetrodeCurrent`(powf·log1pf·expf·atanf) 53 %, 오버샘플러 21 %. 비트 동일한 단축 없음, 근사는 음색 변경 → 기각 |
| Custom Drive model 3 CPU | 검토, 변경 없음 | 처리 전부가 Codex 알고리즘 본체(인라인). parity 유지 위해 보류 |
| K-075 원인 | 확인(미수정) | 플레이트 전압 한 샘플 지연 결합 + 시컨트. 주기 잔차 −29.7 dB → 결합 제거 시 −88.7 dB. 수정 시제품은 IMD 34.7 → 64.9 % 등 음색 변화 → 새 모델 과제 |
| Stereo Cabinet IR | PASS | `integration.cabinet_stereo_ir_lr_kernels_engine_and_preset`: L/R 탭 오차 < 1e−5, First channel = 모노 경로 비트 동일, 프리셋 왕복, L/R 비 유지 Normalize |
| Gain staging 표시 | PASS(코어) / 화면 NOT TESTED | 블록별 피크·Peak Hold·OVER 래치 테스트(신호 불변 오차 < 1e−5). 플러그인 빌드(Linux VST3·Standalone)·호스트 레이아웃 테스트 PASS, 화면 확인은 사용자 |
| 실시간 안정성 | PASS / K-079 | 할당 0(no_heap 8개), 동시성, 블록·바이패스·프리셋 ASan 0건. Pitch HQ 96 kHz·64/128 블록 p99 데드라인 초과(K-079) |
| v0.11 비트 동일 | PASS 166/166 | 프리셋 14×2, 전 이펙트×블록 64/256, Custom Drive 0–3, AB763 M1/M2 1/2/4x, Pitch HQ, 모노 IR 44.1/48 kHz·2.5 s × 48/96 kHz × Legacy/Rate × Normalize, 스테레오 IR 파일(First channel) 8, 체인. 새 기본 Stereo는 의도된 차이 |
| C++ 테스트 | PASS 173/173 | `tests/results/cpp_tests_v012.txt`, ASan `sanitizer_asan_v012.txt` |
| Linux arm64 VM(사용자 Mac, macOS 네이티브 아님) | PASS: 집중 테스트 72개, Cabinet IR v0.11과 비트 동일, 벤치(48 kHz/128: M2 2x 1.1 %, Model 3 2x 1.3 %, 2 s IR 4.4 %, 전체 체인 4.2 %; Pitch HQ 96 kHz/64 p99 51 %) | `arm64_linux_vm_tests_v12.txt`, `bench_v012_arm64_linux_vm.csv` |
| 실제 DI | NOT TESTED | DI 폴더 위치 미확인 |
| macOS v0.12 빌드·Logic | NOT TESTED | 사용자 실행 필요 |
