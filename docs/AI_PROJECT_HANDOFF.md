# AI 프로젝트 인수인계 (MFX Claude)

- 갱신일: 2026-12-02 · GitHub `aktnfgo13/multi_claude` `main` · 버전 **0.12.0** (구현 커밋은 `git log`, v0.9.2 = `80d7565`)
- 대상: ChatGPT / Claude / Codex 등 후속 개발 AI. 추측하지 말고 이 문서와 링크된 파일을 근거로 진행하세요.

## Quick Context
- **v0.12 Performance & Stabilization**: `apps/mfx_bench`(평균·p99·최대 블록 시간 대 데드라인). Cabinet: 스테레오 IR L/R 커널(`ir_channels`, 저장값 = First channel), 컨볼루션 SoA(비트 동일, 2 s IR 약 2배). Engine `readSlotPeaks` + `PeakHoldMeter` + 에디터 블록 레벨 스트립·출력 Peak Hold/OVER(소리 불변). K-075 원인 = 출력관 플레이트 전압의 한 샘플 지연 결합(수정은 새 모델로). FFT 복소 곱 명시화는 2배 느려 기각. v0.11 대비 비트 동일 166/166, C++ 173/173. UI 설계 `docs/UI_ARCHITECTURE.md`. 미해결 K-079(Pitch HQ 96 kHz 소블록 버스트).
- **v0.11 Premium Amp / Drive / Cabinet Quality (측정 감사, 신규 이펙트 없음)**:
  - Cabinet `ir_mode` 추가(맨 뒤, Rate-consistent 새 인스턴스 기본 / 저장값·프리셋 Legacy): IR 레벨이 IR·세션 샘플레이트와 무관(+0.74/−6.02 dB → 0.00), Normalize 레벨 일정(44.1/48/96 kHz 4.34/4.71/7.72 → 4.71 dB), 2 s 초과 IR 10 ms 페이드, Normalize 변경 즉시 반영(`collectGarbage`에서 커널 재생성). K-077, D-090.
  - 컨볼루션 복소 곱 명시화(`__mulsc3` 제거): 2 s IR 32.4 → 16.6 %, 비트 동일(D-092). AB763 표시 이름 "AB763 Normal".
  - 측정만(변경 없음): AB763 M2 광대역 비주기 성분 K-075(M3 실험 기각 D-091), M2 체인 출력 > 0 dBFS(K-034), Custom Drive model 3 결함 없음.
  - v0.10 대비 비트 동일 126/126(프리셋·전 이펙트·블록 64/256·Custom Drive 모델 0–3) + Cabinet IR 렌더. 실제 DI 분석 NOT TESTED(지정 경로 없음).
- 제품: 기타 멀티이펙터 **MFX Claude 0.12.0** (AU/VST3/Standalone, JUCE 8, 코어 JUCE·OS 독립 C++20). 필수 규칙 `AGENTS.md` R1–R6.
- **v0.10 Premium Pitch (`src/dsp/pitch/`, 새 타입 5종)**:
  - 공통 엔진: TD(기존 PitchShifter v2 재사용, 채널 오프셋 0) / `PvShifter`(위상 보코더, 피크 시프트 + identity locking, mid 기반 스테레오 동일 회전, 온셋 리셋, 85 ms) / `YinTracker`(실시간 YIN). Hybrid는 측정상 이점 없어 미채택(D-085), Shimmer v3 보류(D-086).
  - `pitch_shifter`(Low Latency / Polyphonic HQ, 지연 보고), `octaver`(Clean / Vintage 피치 추종 분주), `harmonizer`(키·스케일 6종·2보이스, 단음 전용), `whammy`(익스프레션, CC 매핑 가능), `micro_pitch`(L/R 디튠·딜레이·변조·폭).
  - 측정: 음정 < 1 c, HQ 디스토션 코드 −37.6 dB(LL −19.5), YIN B1–B5 실패 0 %, 클릭 성분 < −125 dBFS, Micro 모노 편차 1.8 dB. 청취 미검증(K-068).
  - 엔진 정렬 버퍼 32768(힙, D-088) — PV 지연 보고 정확. v0.9.2 대비 비트 동일 116/116. C++ 170/170.
- **v0.9.2 Custom Drive = Codex 기준 (사용자 결정, D-082)**:
  - 감사(`docs/CUSTOM_DRIVE_AUDIT_2026-12.md`): Headroom은 두 구현 모두 "높을수록 깨끗"(Codex 반전은 11-09 후보였고 최신 코드엔 없음). 차이는 범위·동작(Claude 정적 18 dB / Codex 동적 sag·로딩), Crunch 역할(니 모양 / 왜곡 양).
  - `model` 3 = Codex `b02124c` 알고리즘 충실 이식(`src/dsp/drive/CodexDriveModel.h`), 원본과 비트 동일(135조합), 저장소 안 기준 렌더 테스트. 새 인스턴스 기본, `bias`·`symmetry` 파라미터 추가(맨 뒤).
  - 기존 저장·프리셋은 v2 + 옛 기본값(Drive 25, Grain 50)으로 열림 → v0.9.1 대비 비트 동일 119/119.
- **v0.9.1 안정화 (신규 이펙트 없음)**:
  - K-059 해결: Freeze 중 변조 0 + 정수 샘플 읽기 → 무손실 루프. 60 s 노이즈 변화 v0.9.0 −3.1/−3.6 dB(8 kHz −19 dB) → +0.03/+0.07 dB, 300 s 0.035 dB.
  - Shimmer `pitch_engine` 파라미터 추가(맨 뒤, v2 상관 정렬이 새 인스턴스 기본, 저장값·프리셋 14는 v1): 크로스페이드 역위상 상쇄 제거, 최대 리플 9–24 → 0.6 dB.
  - Bypass하면 Freeze 해제 → 꼬리 자연 감쇠(`Effect::setTrailsBypassed`, 사용자 결정). 프리즈 중 Size 변경은 해제 후 적용.
  - v0.9.0과 비트 동일 122/122(프리셋 01–14, 기존 이펙트 전부, Hall/Spring 비기본 설정, Shimmer v1). C++ 156/156.
- v0.9 신규 리버브(새 타입 3종, 기존 `reverb` 5모드·`reverb_plate_premium` 무변경) — `src/dsp/reverb/PremiumSpace.*`:
  - `reverb_spring_premium`: FDN 이름 바꾸기가 아닌 **분산(dispersive) 스프링** — 탱크 2개, 각 루프 = 지연 Td(55−20·character ms) → stretched all-pass 60단(K = fs/2fC) → fC 4차 LP → Tone → 피드백.
    HF 보조 루프(1차 AP 20단) + 입력 Drive(tanh, 정규화) + 출력 HP 90 Hz. 측정: 도착 지연 300 Hz 50.0 / 1 kHz 53.1 / 3 kHz 55.3 ms(주파수 따라 증가 = 처프), RT60 오차 ≤ 8 %.
  - `reverb_hall_premium`: ER 12탭/채널(크기 비례, L/R 상이) + 16선 FDN(Walsh–Hadamard, 입력 확산 4단, 선별 이득 + 250 Hz/4 kHz 셸프로 대역별 RT60),
    smooth-random 변조(기본 50 % / 0.5 Hz), Size는 제어율 one-pole + **샘플 단위 글라이드·슬루 제한 0.06**(클릭 없음). RT60 1/3/8 s 설정 → 1 kHz 오차 < 15 %.
  - `reverb_shimmer`: 같은 FDN + 듀얼 탭 sin² 창 피치 시프터(50 ms, ±1 cents 이내, AM 리플 0.14 dB). 구조 Feedback(루프 안: 옥타브가 쌓임) / Pre(입력만 시프트). 간격 +12/+7/+19/+5/−12.
  - Freeze(Hall·Shimmer): 80 ms 램프로 입력 차단 + 루프 손실 0, 드라이는 그대로. v0.9.1부터 드리프트 없음(K-059 해결), 해제 후 정상 감쇠.
  - Ducking(세 타입 공통 `WetDucker`): 웻만 감쇠(드라이 오차 0), 연주 중 −12 dB 설정 → −12.0 dB, 1.5 s 뒤 꼬리 −0.19 dB, 게인 스텝 ≤ 0.0009/샘플.
  - **Plate v2: 채택 안 함** — 프로토타입에서 에코 밀도는 개선(NED150 0.745→0.945)됐지만 꼬리 피키니스 악화(8.4→9.95 dB)·트랜지언트 감소로 증거 혼재. v1 유지(DECISION_LOG D-072).
- CPU(스테레오 48 kHz, x86): Hall 2.8 % · Shimmer 2.4 % · Spring 1.7 % (Plate v1 1.1 %, 구형 reverb 1.0 %). 메모리: Hall 1.26 MiB(48 kHz)/5.0 MiB(192 kHz), Shimmer 1.3 MiB(48 kHz). 보고 지연 0(시프터 내부 지연 25 ms는 웻 경로에만).
- 호환성: 팩토리 01–12, 구형 reverb 5모드, 기존 이펙트 전부 v0.8과 비트 동일(107 렌더 `cmp`). 새 프리셋 13(Spring Surf Clean)·14(Shimmer Hall Ambient).
- 검증 환경: Linux x86_64 (C++ 151/151, ASan 0건, pluginval 7 PASS(GUI 제외·타임아웃 연장, K-054), 호스트 레이아웃 테스트 PASS), Linux arm64 VM on 사용자 Mac(결과는 `tests/results/arm64_linux_vm_tests_v09.txt` — macOS 네이티브 아님). macOS 네이티브 v0.5–v0.9 미확인.
- 미해결: K-053(Logic 오토메이션), K-068–K-074(Pitch 청취·지연·단음 한정 등), K-060(Spring 청취), K-061(Shimmer 다성·트랜지언트 한계, 청취), K-063(코어 FTZ 의존), K-064(프리셋 전환 스필오버 없음), K-055/K-056/K-057/K-058, K-047/K-050.
- 다음 우선순위(v0.11): Logic 청취(Pitch 5종, Custom Drive model 3, Freeze·Shimmer v2) → 저지연 모드(K-069)·다중 음정 인식(K-071)·포먼트(K-073) 검토 → 출시 준비 → ARM 최적화(PV FFT NEON).
- 읽을 파일: `AGENTS.md` → 이 문서 → `docs/KNOWN_ISSUES.md` → `docs/DSP_SPECIFICATION.md`(Premium Reverb v0.9 절) → `docs/PARAMETER_SPECIFICATION.md` §3·§4.

## A. 프로젝트 개요
| 항목 | 내용 |
|---|---|
| 목표 | Win/Mac 공용 기타 멀티이펙터 플러그인 + 같은 코어를 쓰는 ARM 하드웨어 |
| 장기 방향 | 제품 트랙(Custom Drive, 이펙트, AU/VST3, 프리셋/UI, 하드웨어)과 연구 트랙(SPICE·DDSP·노브 매핑·Gray-box) 분리. AI는 개발 도구, 제품은 검증된 DSP만 실행 |
| 버전/브랜치 | 0.2.0 / 로컬 `integration/reference-project-review` = 원격 `main` (`3f823fa`) |
| Claude 프로젝트 | 이 저장소. 사용자 Mac 사본 `~/multi_effects_claude`(git 아님, `SOURCE_ID` 파일), 권장 작업 위치 `git clone` 사본 |
| Codex 프로젝트 | `~/multi_effects` (2개월 개발, 청취 승인 이력). 읽기 전용 비교 대상 |
| 공통 설계 원칙 | 단일 DSP 소스, 물리값 JSON 프리셋, 오디오 경로 float·무할당·무락, 선택 모듈(NAM) 분리 — `AGENTS.md` |

## B. 현재 구현 기능
| 기능 | 상태 | 이전/이번 | 주요 파일 |
|---|---|---|---|
| 엔진(직렬+병렬 A/B, 락프리 라우팅, 지연 정렬, 트레일) | 구현 | 이전 | `src/engine/Engine.*`, `RtPublisher.h` |
| 이펙트 25종 + Custom Drive v2 | 구현 | 이전 | `src/dsp/**`, `src/engine/EffectFactory.cpp` |
| 프리셋(JSON, 물리값) | 구현 | 이전 | `src/presets/Preset.*`, `presets/factory/*.json` |
| 호스트 파라미터(16슬롯×16, seqlock) | 구현 | 이전 | `src/plugin/PluginProcessor.*` |
| **실시간 분석 탭 + 워커** | 구현 | **이번** | `src/engine/AnalysisTap.h`, `src/engine/AnalysisWorker.*` |
| **Waveform / Spectrum (Visualize 화면)** | 구현, Logic 미검증 | **이번** | `src/ui/AnalysisView.*`, `src/plugin/PluginEditor.*` |
| 입력 시스템: 입력 게인 ±24 dB, 입력 모드(Auto/Mono L/Mono L+R/Stereo), IN 미터·CLIP | 구현 | 이전 | `Engine::process` 입력부, `PluginEditor` |
| **입력 시스템 보완: 원본 피크, HOT(−3 dBFS), NaN/Inf 가드, 공칭 −20 dBFS 눈금** | 구현 | **이번** | `Engine.h`(`InputLevels`, `MeterValues`), `PluginEditor.*` |
| 캐비닛 IR(분할 컨볼루션, 메시지 스레드 로드) | 구현 | 이전 | `src/dsp/cabinet/*` |
| **캐비닛 IR 프리셋 참조(해시·검색 폴더·누락 대체)** | 구현 | **이번** | `Cabinet.*`, `Effect.h`(`StateContext`), `Preset.*`, `PluginProcessor.cpp` |
| NAM 로더 | 구현(SR 불일치 시 바이패스) | 이전 | `src/neural/NamAmp.*` |
| **Custom Drive Model (v1/v2/v2+ADAA)** | 구현 | **v0.4** | `src/dsp/drive/CustomDrive.*`, `src/dsp/nonlinear/Nonlinear.*`(`kneeAntiderivative`) |
| **AB763 Normal M1 앰프** (`amp_ab763`) | 구현, Logic 미검증 | **v0.4** | `src/dsp/amp/AB763Amp.*`, `presets/factory/06_Blackface_Normal.json` |
| **AB763 M2** (`model` = 1) | 구현, Logic 미검증 | **v0.5** | `AB763Amp::m2Power/m2Forward`, `presets/factory/07_Blackface_M2_Plate.json` |
| **Custom Drive ADAA 보정** (`adaa_comp`) | 구현 | **v0.5** | `CustomDrive::processNonlinearAdaa` |
| **Premium Plate v1** (`reverb_plate_premium`) | 구현, 청취 미검증 | **v0.5** | `src/dsp/reverb/PremiumPlate.*`, `tools/benchmark/reverb_metrics.py` |
| **저장 호환 훅** | 구현 | **v0.5** | `Effect::legacyValueForMissingParam`, `src/presets/Preset.cpp` |
| **Premium Spring / Hall / Shimmer, Freeze, Wet Ducking** | 구현, 청취·Logic 미검증 | **v0.9** | `src/dsp/reverb/PremiumSpace.*`, `tests/audio/test_reverb_v09.cpp` |

## C. 아키텍처
```
src/core      Effect 인터페이스, ParameterSet, 스무딩, 공용 타입        (JUCE·OS 무의존)
src/dsp       필터·오버샘플러·비선형·이펙트 구현                       (무의존)
src/engine    Engine(라우팅·미터·MIDI·분석 탭), EffectFactory, AnalysisWorker
src/presets   JSON, 프리셋 저장/로드(PresetLoadContext: 외부 파일 검색 폴더)
src/platform  WAV 파일 I/O (유일한 파일 시스템 접근)
src/plugin    JUCE AudioProcessor/Editor (얇은 래퍼)       src/ui  JUCE 컴포넌트(ChainView, ParamPanel, AnalysisView)
```
- 데이터 흐름: 호스트 → `Processor::processBlock` → `Engine::process`(입력 가드·게인 → 레인 0~3 슬롯 → 출력 게인·NaN 가드) → 호스트.
  UI는 atomic 미터(`readMeters`)와 분석 탭(SPSC)만 읽음. 파라미터는 `SlotParameter`(seqlock) → 메시지 스레드 적용.
- 분석 탭: 패킷 256프레임(= `Engine::kChunk`) × 64슬롯, 입력·출력·SR·채널 수·프레임 인덱스·체인 지연 포함. 가득 차면 Drop(오디오 무영향).
  `AnalysisWorker`(스레드 없음)를 UI 타이머가 30 Hz로 poll → 입력을 체인 지연만큼 늦춰 출력과 정렬 → waveform(min/max) / spectrum(Hann, 2048/4096, dBFS, 로그 표시점, 스무딩).
- 실시간 규칙: 오디오 콜백에서 할당·해제·락·파일 I/O·로그·예외 금지. 스레드 공유는 atomic/RtPublisher/seqlock/SPSC만. 해제는 그레이브야드.
- 새 Amp/Effect 추가: `Effect`(또는 `ControlRateEffect`/`OversampledDrive`) 구현 → `EffectFactory.cpp` 등록 → `CMakeLists.txt` 소스 추가.
  type/param id 불변, 새 파라미터는 끝에만. 소리를 바꾸는 변경은 기존 구현을 남기고 버전 분리(`AGENTS.md` R6). Choice 항목 추가는 DAW 자동화 영향(K-021).

## D. 이번 작업 변경사항 (2026-11-24, 미커밋)
| 파일 | 변경 | 목적 |
|---|---|---|
| `src/engine/AnalysisTap.h` (신규) | `AnalysisTap`: `beginWrite/commit/advance`(오디오), `peek/pop`(소비자), `setEnabled`, `droppedPackets`, `prepare`(세대 증가) | 실시간 분석 데이터 전달 |
| `src/engine/AnalysisWorker.h/.cpp` (신규) | `poll`, `latest`, `waveform`, `spectrum`, `smoothedSpectrum`, `setPaused`, `info` | 비실시간 분석 계산 |
| `src/engine/Engine.h/.cpp` | `analysisTap()`, `routingLatency()`, `InputLevels`, `MeterValues.srcPeak/inHot/inNonFinite`, 입력 NaN/Inf→0 | 탭 연결, 입력 시스템 보완 |
| `src/core/Effect.h` | `StateContext`, `setExtraStateWithContext()`(기본: 기존 `setExtraState` 호출) | 외부 파일 검색 정보 전달(이펙트 공통) |
| `src/dsp/cabinet/Cabinet.h/.cpp` | `mfx-ir:1` 상태 형식, `irHash()`, `hashSamples()`(FNV-1a 64), 검색·검증·누락 대체, 미해결 참조 보존 | IR 재현성 |
| `src/presets/Preset.h/.cpp` | `PresetLoadContext`, `presetFromJson(..., ctx)`, `loadPresetFile`이 프리셋 폴더를 검색 폴더에 추가 | IR 검색 |
| `src/plugin/PluginProcessor.*` | `loadPresetJson(json, err, presetDir)`, `userIrDirectory()` = `~/Music/MFX Claude/IR` | 플러그인 IR 검색 |
| `src/plugin/PluginEditor.*` | Effects/Visualize 전환, IN 미터 HOT·공칭 눈금, Source peak 표시 | UI |
| `src/ui/AnalysisView.h/.cpp` (신규) | Input/Output/Overlay, Mono/L/R/Stereo, Time·Amp 줌, Pause, FFT 2048/4096 | 시각화 |
| `apps/mfx_ui_snapshot.cpp` (신규, 기본 OFF) | `-DMFX_BUILD_UI_SNAPSHOT=ON` 오프스크린 렌더 도구 | UI 확인용(배포 안 함) |
| `tests/integration/test_analysis.cpp` (신규), `tests/performance/test_performance.cpp` | 분석·입력·IR 테스트 7개, 해제 카운트 추가 | 검증 |
| `CMakeLists.txt`, `src/plugin/CMakeLists.txt` | 새 소스 등록 | |
- 호환성: 유한 입력에서 DSP 출력 비트 동일(팩토리 5종 골든 렌더). 플러그인 ID·파라미터 id·프리셋 형식(버전 1) 유지. 기존 IR 상태(경로 문자열)는 그대로 읽힘.
  새 `mfx-ir:1` 형식은 이전 빌드에서 읽히지 않음(K-025). 입력 게인 범위·프리셋 로드 동작은 바꾸지 않음(D-032).

## D-2. v0.4 변경 (2026-11-25)
| 파일 | 변경 |
|---|---|
| `src/dsp/drive/CustomDrive.*` | `model` 파라미터(index 10, 기본 v2), `processNonlinearV1/V2/Adaa`, 모델 전환 시 상태 리셋+5 ms 페이드 |
| `src/dsp/nonlinear/Nonlinear.*` | `kneeAntiderivativeInit/kneeAntiderivative/kneeCurveD` (K4·K6 Hermite 표) |
| `src/dsp/amp/AB763Amp.*` (신규) | `TriodeStageTable`, `BlackfaceToneStack`, `AB763Amp`(OversampledDrive 기반) |
| `src/engine/EffectFactory.cpp`, `CMakeLists.txt` | `amp_ab763` 등록, 버전 0.4.0 |
| `src/presets/Preset.cpp` | `app_version` 기록 |
| `apps/mfx_compare_drive.cpp` | `--claude-model` |
| `tests/audio/test_amp_ab763.cpp`(신규), `tests/performance/test_performance.cpp` | 테스트 7 + 할당 1 |
| `presets/factory/06_Blackface_Normal.json` (신규) | gate → AB763 → cabinet → reverb |
호환성: 기존 파라미터 index·type id 불변, 팩토리 01–05 출력 비트 동일, `model` 없는 상태 → v2.

## D-3. v0.5 변경 (2026-11-25)
| 파일 | 변경 |
|---|---|
| `src/core/Effect.h`, `src/presets/Preset.cpp` | `legacyValueForMissingParam` 훅, 누락 파라미터 처리 |
| `src/dsp/amp/AB763Amp.*` | `model` 파라미터(index 6), M2 전력단·Sag·NFB(지연 없는 해)·부하, NaN 가드 |
| `src/dsp/drive/CustomDrive.*` | `adaa_comp`(index 11), FIR 보정·웻 패딩·정수 드라이 정렬, 지연 보고 |
| `src/dsp/filters/Biquad.h` | `state1()` (지연 없는 루프 해법용, 동작 변화 없음) |
| `src/dsp/reverb/PremiumPlate.*` (신규), `src/engine/EffectFactory.cpp`, `CMakeLists.txt` | 새 리버브, 버전 0.5.0 |
| `apps/mfx_compare_drive.cpp` | `--claude-adaa-comp` |
| `tests/audio/test_amp_ab763.cpp`, `tests/audio/test_reverb_premium.cpp`(신규), `tests/performance/test_performance.cpp` | 테스트 +11 |
| `tools/benchmark/reverb_metrics.py`(신규), `scripts/macos_legacy_au_disable.sh`(신규, 미실행) | 측정 도구, 구형 AU 숨김(사용자 실행) |
| `presets/factory/07_Blackface_M2_Plate.json` (신규) | |
| `docs/AUDIO_QUALITY_TARGETS.md`, `docs/TECHNICAL_RESEARCH.md` (신규) + 기존 문서 갱신 | |

## D-4. v0.6 변경 (2026-11-25)
| 파일 | 변경 |
|---|---|
| `src/dsp/delay/TapeEcho.*` (신규) | Tape Echo |
| `src/dsp/delay/BbdDelay.*` (신규) | BBD Analog Delay |
| `src/dsp/dynamics/FetCompressor.*` (신규) | FET Compressor |
| `src/dsp/delay/Delay.*` | 스테레오 파라미터 5개 추가(기본값 중립) |
| `src/engine/EffectFactory.cpp`, `CMakeLists.txt` | 등록, 버전 0.6.0 |
| `tests/audio/test_delay_dynamics_v06.cpp` (신규), `tests/performance/test_performance.cpp` | 테스트 +16 |
| `presets/factory/08_Tape_Echo_Lead.json`, `09_FET_Comp_BBD_Clean.json` (신규) | |
| 문서: DSP_SPECIFICATION, AUDIO_QUALITY_TARGETS, KNOWN_ISSUES, DECISION_LOG, DEVELOPMENT_PLAN, PARAMETER_SPECIFICATION, USER_GUIDE, INTEGRATION_REPORT, CLAUDE.md | |
| v0.6.1: `src/dsp/amp/AB763Amp.*` (NFB LPF 제거), `tests/audio/test_amp_ab763.cpp` (+1), `tools/benchmark/di_noise_analysis.py` | K-046 |

## D-5. v0.7 변경 (2026-11-25)
| 파일 | 변경 |
|---|---|
| `src/dsp/dynamics/PremiumGate.*` (신규) | Premium Gate / Expander |
| `src/dsp/filters/PremiumEQ.*` (신규) | Premium EQ |
| `src/dsp/delay/BbdDelay.*` | `model`/`chips`, v2 처리(v1 경로 무변경), 링 16384 |
| `src/ui/ParamPanel.*` | Premium EQ 응답 곡선 |
| `src/engine/EffectFactory.cpp`, `CMakeLists.txt` | 등록, 0.7.0 |
| `tests/audio/test_gate_eq_bbd_v07.cpp` (신규), `tests/audio/test_delay_dynamics_v06.cpp`(v0.6 BBD 테스트를 v1로 고정), `tests/performance/test_performance.cpp` | 테스트 +16 |
| `presets/factory/10_Premium_Gate_EQ_BBD.json` (신규) | |

## D-6. v0.8 변경 (2026-11-25)
| 파일 | 변경 |
|---|---|
| `src/dsp/modulation/PremiumMod.*` (신규) | 모듈레이션 7종 + 공통 LFO/올패스/LR4 |
| `src/plugin/PluginProcessor.*` | 호스트 파라미터 확장(뒤에 추가), 세션 키 `x<s>_<p>` |
| `src/plugin/CMakeLists.txt`, `tests/plugin/test_host_params.cpp` (신규) | `MFX_BUILD_PLUGIN_TESTS` 헤드리스 호스트 테스트 |
| `src/engine/EffectFactory.cpp`, `CMakeLists.txt` | 등록, 0.8.0 |
| `tests/audio/test_modulation_v08.cpp` (신규), `tests/performance/test_performance.cpp` | 테스트 +11 |
| `presets/factory/11_Premium_Chorus_Clean.json`, `12_Univibe_Rotary_Lead.json` (신규) | |

## D-7. v0.9 변경 (2026-11-26)
| 파일 | 변경 |
|---|---|
| `src/dsp/reverb/PremiumSpace.*` (신규) | `WetDucker`, `Shelf1`, `FdnCore`(16선), `PitchShifter`, `StretchedAp` + `PremiumHall`/`PremiumSpring`/`PremiumShimmer` |
| `src/dsp/utility/DelayLine.h` | `bytes()` (메모리 보고, 동작 무변경) |
| `src/engine/EffectFactory.cpp`, `CMakeLists.txt` | 등록, 0.9.0 |
| `tests/audio/test_reverb_v09.cpp` (신규), `tests/performance/test_performance.cpp` | 테스트 +10 (리버브 9, 할당 1) |
| `presets/factory/13_Spring_Surf_Clean.json`, `14_Shimmer_Hall_Ambient.json` (신규) | |
| `tests/results/reverb_metrics_v09.json`, `sanitizer_asan_v09.txt`, `pluginval_vst3_linux_strict7_v09.txt` | 측정·검증 로그 |
UI: 전용 화면 없음 — 기존 ChainView 추가 메뉴·ParamPanel 일반 컨트롤에 자동 노출, 파라미터 ≤ 17개라 v0.8 호스트 확장(슬롯당 24) 안에서 전부 오토메이션 가능.

## E-9.1 v0.9.1 검증 요약 (Linux x86_64, Release)
C++ 156/156(+5: freeze_v091 ×3, shimmer_v091 ×2), v0.9.0 대비 비트 동일 122/122, ASan(변경 영역) 결과 `tests/results/sanitizer_asan_v091.txt`.
Mac v0.9.0 결과(사용자 실행) 커밋: `tests/results/*_20261126-130556.txt`. 상세: `docs/INTEGRATION_REPORT.md` 마지막 절.

## E-9. v0.9 검증 요약 (Linux x86_64, Release)
C++ 151/151, ASan 0건, v0.8 대비 비트 동일 107/107(팩토리 01–12·구형 reverb·모든 기존 이펙트), pluginval 7 PASS(GUI 제외), 헤드리스 호스트 레이아웃 PASS.
상세: `docs/INTEGRATION_REPORT.md` 마지막 절. macOS 네이티브·auval·Logic·청취: NOT TESTED (K-062).

## E. 테스트 및 검증 (이번 작업, Linux x86_64 클라우드, Release)
| 명령 | 결과 |
|---|---|
| `./build/mfx_tests` | PASS 78/78 (이전 70 + 신규 8) |
| `./build-tsan/mfx_tests --group integration` | PASS 22, TSan 경고 0 (`tests/results/sanitizer_tsan_analysis.txt`) |
| `./build-asan/mfx_tests --group integration` | PASS 22, ASan/UBSan 0 (`sanitizer_asan_analysis.txt`) |
| `mfx_render --preset presets/factory/*.json` 변경 전후 `cmp` | PASS 5/5 비트 동일 |
| `xvfb-run pluginval --strictness-level 7` (MFX Claude.vst3) | PASS (`pluginval_vst3_linux_strict7_v3_analysis.txt`) |
| `mfx_ui_snapshot` 오프스크린 렌더 | 확인 (`docs/images/ui_visualize_snapshot.png`) |
| 사용자 Mac의 Linux arm64 VM에서 코어+테스트 g++ 빌드·실행 | PASS 78/78 (`tests/results/arm64_linux_vm_tests.txt`) — macOS 빌드 아님 |
| macOS AU 빌드 / auval | NOT TESTED (macOS 툴체인 필요: 사용자 실행) |
| Logic 실사용(Visualize, 입력 표시, IR 복원) | NOT TESTED |
| Windows | NOT TESTED |
이전 작업 결과(별도): Custom Drive v2 비교·parity·pluginval 검증은 `docs/INTEGRATION_REPORT.md` 본문(2026-11-24 통합 고도화), v0.2.0 Logic 실행은 사용자 보고.

v0.4(Linux x86_64): `./build/mfx_tests` 86/86 PASS, ASan audio 0건, pluginval PASS, v1 비트 동일(v0.1 빌드와 cmp), 골든 01–05 동일. macOS v0.4: NOT TESTED.
gap v1 Mac(사용자 실행): 빌드 PASS, 78/78, auval PASS (`tests/results/macos_verify_20261124-174619.txt`).

## F. 미해결 문제 (전체 목록: `docs/KNOWN_ISSUES.md`)
| 우선 | ID | 내용 |
|---|---|---|
| P0/P1 | K-031, K-022 | v0.4 Mac 빌드·auval·Logic(AB763, Model 전환, Visualize) |
| P1 | K-029 | AB763 M2 범위·실측 비교 없음 |
| P1 | K-020 | 골든 렌더 테스트 미자동화(현재 수동 cmp) |
| P1 | K-001(완화), K-002 | 고게인 앨리어싱은 ADAA로 완화, 어택 압축 차이 남음 |
| P2 | K-027, K-028, K-030 | ADAA parity 미러 없음, 반 샘플 지연, double 연산 |
| P2 | K-023, K-024, K-025 | 스펙트럼 스캘럽 1.42 dB, IR 번들 내보내기 없음, 새 IR 상태 상위 호환 없음 |
| P2 | K-005, K-006, K-008 | NAM 리샘플링, Custom Drive 진단 UI, Undo/Redo |
| P2 | K-015~018, K-021 | Windows/플랫폼 일치, ARMv7 FTZ, 메모리 보고, MCU 부적합 모듈, Choice 확장 정책 |
사용자 확인 필요: 미커밋 변경 검토·커밋 승인, Logic 확인, IR 폴더 위치(`~/Music/MFX Claude/IR`) 수용 여부.

## G. 다음 개발 작업
| 순서 | 작업 | 변경 대상 | 주의 | 권장 모델 | 최소 검증 |
|---|---|---|---|---|---|
| 0 (v0.10) | Mac 빌드·auval·Logic: 리버브 3종, Freeze 토글 오토메이션, K-053 | `scripts/macos_build_install_verify.sh` | 설치 AU 백업 후 교체, Codex/Legacy AU 삭제 금지 | (사용자) | auval PASS, Logic 재생·저장·재열기 |
| 0b | Freeze 레벨 드리프트 보정(K-059), Spring/Shimmer 청취 튜닝 | `src/dsp/reverb/PremiumSpace.*` | 출시 전이면 같은 타입에서 조정 가능하나 프리셋 13–14 비트 변화 기록 | 고성능 코딩 모델 | `test_reverb_v09` |
| 1 | v0.4 Mac 1회 검증 | `scripts/macos_build_install_verify.sh` | 설치 AU는 스크립트가 백업 후 교체 | (사용자) | auval PASS, Logic에서 AB763·Model 전환 |
| 2 | AB763 M2: PI(롱테일), 6V6 푸시풀, Sag, NFB, OT | `src/dsp/amp/AB763Amp.*` | M1 소리는 `model` 파라미터 추가로 보존(R6), type id 불변 | 고성능 코딩 모델 | 기존 M1 출력 비트 동일, 할당 0, SR 독립 |
| 3 | 골든 렌더 자동 테스트(K-020) | `tests/unit/test_presets.cpp` | 플랫폼 간 허용 오차 정의 | 중간급 | 팩토리 01–06 |
| 4 | 출시 준비: 제품명·ID 확정, JUCE 라이선스, 서명/공증 | `src/plugin/CMakeLists.txt`, 문서 | ID 변경은 첫 출시 전 1회만 | 중간급 | auval, pluginval |
| 5 | UI 정리(디자인 토큰·비율 레이아웃·이펙트별 전용 화면 연결부) | `src/ui/*` | DSP 무영향 | 중간급 | 스냅샷, pluginval |
"권장 모델"은 작업 난이도 기준 제안이며 특정 제품 성능은 확인하지 않았습니다.
