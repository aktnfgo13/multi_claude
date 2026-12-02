# 알려진 문제 (KNOWN_ISSUES)

상태 표기: OPEN(미해결) / MITIGATED(완화, 근본 해결 아님) / BLOCKED(외부 조건 필요) / FIXED(이번 작업에서 해결, 기록용)

| ID | 상태 | 우선 | 내용 | 근거 / 다음 조치 |
|---|---|---|---|---|
| K-001 | MITIGATED (v0.4) | P1 | Custom Drive 중·고게인(Drive ≥ 50)에서 OS 2x·44.1/48 kHz 앨리어싱이 Codex보다 20–35 dB 높음 (D50 H50: −51 dB vs −74 dB, 3953 Hz −7.2 dBFS 스트레스 신호) | E-013. 4x에서는 D50 −92.8 dB, D100은 8x에서도 −48 dB. 사용자 안내 "Drive 60 이상 4x 권장". 다음: 1차 ADAA(K₂·asinh 경로는 닫힌 형식 존재) 또는 고게인 전용 내부 배율, 하프밴드 탭 증가 실험 |
| K-002 | OPEN | P1 | 같은 동작점(소신호 이득·onset 일치)에서 Claude v2의 어택 압축이 Codex보다 1.5–2배 강함 (예: Codex D75 H50 ↔ Claude D65 H0: −18.3 vs −9.0 dB) | E-013 매칭 비교. 바이어스 깊이·κ 재조정 후보. 청감으로 결정해야 함 |
| K-003 | OPEN | P1 | 프리셋 02/03/05는 v2에 맞게 레벨만 맞췄고 음색은 v1과 40–50 % 다름 | PARAMETER_SPECIFICATION §2. 사용자 청취 확인 필요 |
| K-004 | BLOCKED | P0 | macOS auval / Logic Pro 동작 미확인 | 사용자 Mac에서 `scripts/macos_build_install_verify.sh` 실행 필요. 클라우드·Linux VM에서는 macOS 빌드 불가 |
| K-005 | MITIGATED | P1 | NAM 모델 샘플레이트 ≠ 호스트 샘플레이트이면 NAM 블록이 바이패스됨(오음 출력 방지) | D-013. 실시간 리샘플러(폴리페이즈, 지연 보고) 미구현 → DEFER |
| K-006 | OPEN | P2 | Custom Drive 진단 값(입력 피크, 클리퍼 입력/Vth, 게인 압축, 적용 값)은 코어 API만 있고 플러그인 UI 표시 없음 | `CustomDrive::readDiagnostics()`. UI 패널은 향후 |
| K-007 | OPEN | P2 | 빌드 ID는 CMake configure 시점의 git 해시. configure 없이 재빌드하면 이전 해시가 남음 | 릴리스 빌드는 항상 새 build 디렉터리에서 configure |
| K-008 | OPEN | P2 | Undo/Redo, Tap Tempo UI, 값 직접 입력은 미구현 | 구현된 것처럼 보이는 UI는 두지 않음 |
| K-009 | OPEN | P2 | 모든 음향 비교는 합성 신호(Karplus-Strong DI, 사인)와 SPICE 시뮬레이션 기준. 실제 DI 녹음·하드웨어 측정 없음 | 사용자 DI 녹음(험버커/싱글, 강약 피킹, 볼륨 롤오프) 제공 시 같은 하니스로 재측정 |
| K-010 | OPEN | P2 | ABX 세트는 생성만 했고 청취 평가는 수행하지 않음(AI는 청취할 수 없음) | `audio/compare_drive_v2/abx` (Mac 동기화본). 정답 키는 청취 후에만 열 것 |
| K-011 | FIXED | P0 | 호스트 스레드가 SlotParameter를 통해 Effect*에 접근(수명 경쟁) | seqlock 메타데이터, 메시지 스레드 적용. TSan 경고 0 |
| K-012 | FIXED | P0 | 튜너 링버퍼 데이터 레이스 | atomic<float> relaxed |
| K-013 | FIXED | P1 | 딜레이/리버브 바이패스 시 꼬리가 잘림 | 트레일 처리(입력만 페이드, 이펙트는 계속 처리) |
| K-014 | FIXED | P1 | Custom Drive v1이 실사용 레벨에서 과도한 포화·압축·앨리어싱 | 매핑 v2 (E-013) |
| K-015 | OPEN | P1 | (R3) Windows 빌드와 macOS/Windows/Linux 간 렌더 출력 일치를 검증하지 않음 | 플랫폼별 골든 렌더 비교(허용 오차 명시) 추가 |
| K-016 | OPEN | P2 | (R4) `ScopedNoDenormals`가 x86(MXCSR)·aarch64(FPCR)만 지원, ARMv7/Cortex-M(FPSCR FZ) 경로 없음 | 하드웨어 후보 확정 시 추가 |
| K-017 | OPEN | P2 | (R4) 이펙트별 메모리 사용량(prepare 할당 바이트) 측정·보고 없음 | `Effect::memoryBytes()` 또는 할당 카운터로 벤치마크에 추가 |
| K-018 | OPEN | P3 | (R4) NAM(Eigen·예외·힙)과 JSON 파서는 Cortex-M에 부적합, 연구용 정적 다이오드 클리퍼는 샘플당 double | NAM은 선택 모듈 유지, MCU 타깃은 프리셋 바이너리 포맷·float 경로 별도 |
| K-019 | MITIGATED (v0.4: Custom Drive `model` 파라미터, 없으면 v2, v1 선택 가능. v0.1 JSON 파일은 자동 구분 불가) | P1 | (R6) 프리셋에 이펙트 모델 버전이 없어 Custom Drive v2가 기존 프리셋 소리를 바꿈(팩토리 프리셋은 레벨만 재조정, v1 경로는 코드에만 존재) | 블록별 `model_version`(없으면 1) + Custom Drive v1/v2 선택. v0.1 미출시라 사용자 피해는 없음 |
| K-020 | OPEN | P1 | (R6) 팩토리 프리셋 렌더 회귀(골든 출력) 테스트 없음 — 소리 변화가 자동으로 검출되지 않음 | 프리셋별 고정 입력 렌더 해시/ESR 비교 테스트 |
| K-021 | OPEN | P2 | (R6) 앰프 Model 같은 Choice 파라미터에 항목을 추가하면 호스트 정규화 값이 바뀌어 DAW 자동화가 다른 모델을 가리킬 수 있음(프리셋 JSON은 영향 없음) | 예비 슬롯 확보 또는 새 앰프는 새 type id 정책 결정 |
| K-022 | OPEN | P1 | (시각화) Waveform/Spectrum·HOT/CLIP 표시·Effects/Visualize 전환을 Logic에서 확인하지 않음. Linux 오프스크린 렌더(`docs/images/ui_visualize_snapshot.png`)와 pluginval GUI 테스트만 수행 | 사용자 Logic 확인 |
| K-023 | OPEN | P2 | 스펙트럼은 Hann 창이라 빈 사이 주파수에서 최대 1.42 dB 낮게 읽힘(스캘럽 손실). 저역 표시점은 빈 보간, 그 외는 피크 유지 | 정밀 레벨 측정은 미터 사용. 필요 시 Flat-top 옵션 |
| K-024 | OPEN | P2 | 캐비닛 IR 파일이 없으면 프리셋 소리가 내장 시뮬레이션으로 바뀜(경고 표시). IR을 프리셋과 함께 옮기는 "번들 내보내기"는 없음 | 프리셋 폴더/ir/ 또는 ~/Music/MFX Claude/IR에 두면 자동 복원 |
| K-025 | OPEN | P2 | 새 IR 상태 형식(`mfx-ir:1`)은 v0.2.0 이하 빌드에서 경로로 읽히지 않음(경고 후 내장 시뮬레이션). 이전 형식(경로 문자열)은 새 빌드에서 그대로 읽힘 | 하위 호환은 유지, 상위 호환 없음 |
| K-026 | FIXED (gap v1) / OPEN (v0.4) | P1 | gap v1은 사용자 Mac에서 빌드·테스트 78/78·auval PASS(`tests/results/macos_verify_20261124-174619.txt`). v0.4 후보는 macOS AU 빌드·auval 미확인(작업 환경에서 macOS 툴체인 실행 불가). 코어·테스트는 사용자 Mac의 Linux arm64 VM에서 78/78 PASS, `~/multi_effects_claude` 반영 완료 | 사용자 Mac에서 `scripts/macos_build_install_verify.sh` |
| K-027 | OPEN | P2 | Custom Drive `v2 + ADAA` 경로는 Python 미러·parity 대상이 아님(v2만 parity) | 필요 시 `mfx_dsp.py`에 ADAA 경로 추가 |
| K-028 | FIXED (v0.5, `adaa_comp`) | P2 | ADAA는 단마다 오버샘플 반 샘플 군지연 추가(정수 지연 보고에 미반영). Mix < 100 %에서 고역 위상 차 미세 | 분수 지연 보정 검토 |
| K-029 | MITIGATED (v0.5 M2: PI·6V6·Sag·NFB·OT·부하) | P1 | AB763 M1: 위상반전단·6V6·Sag·NFB·OT·톤스택 부하 미모델, 회복단 캐소드 조건 가정, 입력 0 dBFS = 1 V 가정. 실제 앰프와 비교 측정 없음 | M2, 실측 |
| K-030 | OPEN | P2 | ADAA 경로는 샘플당 double 연산(Cortex-M 등 단정밀 FPU 하드웨어에서 비용 큼) | 하드웨어 후보 확정 시 float 버전 검토 |
| K-031 | PARTIAL (v0.4 Mac 빌드·86/86·auval PASS, Logic GUI 미확인) | P1 | v0.4 후보의 Logic 실사용(AB763 선택·Model 전환·프리셋) 미확인 | 사용자 Mac 1회 검증 |
| K-032 | OPEN | P1 | AB763 M2의 6V6 Koren 파라미터·PI 전달곡선·PI 입력 분압(0.14)·그리드 전도 계수는 문헌/근사값. SPICE·실측 비교 없음 | SPICE 기준 회로, 실측 |
| K-033 | FIXED (v0.6.1: 피드백 경로 LPF 제거, 1x–4x 고역 응답 차 < 0.6 dB) | P2 | AB763 M2 1x 오버샘플링에서는 피드백 대역 제한(0.2·fs)으로 고역 응답이 2x 이상과 다름 | 2x 이상 사용(기본 2x) |
| K-034 | OPEN | P2 | AB763 M2는 M1보다 같은 볼륨에서 약 6 dB 큼(출력 스케일 차). v0.11 측정: 피크 −6…−18 dBFS 플럭 입력 → Custom Drive m3 → M2 → Cabinet 체인에서 볼륨 6 이상이면 출력 피크 +0.9…+8.0 dBFS(내부 부동소수점이라 클립 없음, 호스트·DAC 출력에서 클립 가능). 기존 음색 보존 규칙으로 자동 변경 안 함 v0.12: 소리는 그대로 두고 표시 추가 — 블록별 출력 피크 스트립(0 dBFS 초과 시 빨강·수치), 출력 Peak Hold·최대값·RMS·OVER 래치(클릭 리셋). 자동 게인·리미터 없음 | Level(dB)로 보정 또는 사용자가 `limiter` 추가, 청취 후 새 모델/프리셋으로 정규화 결정 |
| K-035 | OPEN | P2 | Premium Plate 초기 에코 밀도(NED 50 ms 0.54)가 Legacy FDN(0.97)보다 낮음 — 플레이트 특성인지 청취 필요 | 입력 확산 단 추가 검토 |
| K-036 | OPEN | P2 | 구형 Claude AU(MultiEffects, Mfxp)가 Logic 목록에 중복 표시 | 플러그인 관리자에서 비활성화(BUILD_GUIDE §2-1), 필요 시 이동 스크립트 |
| K-037 | OPEN | P1 | v0.5 후보의 macOS 네이티브 빌드·auval·Logic 미확인 | 사용자 Mac 1회 |
| K-038 | OPEN | P2 | "Premium Audio Quality Standard"·"기술 연구 통합 보고서" 원문 미확보(지시서 요약만 반영) | 원문 제공 시 AUDIO_QUALITY_TARGETS/TECHNICAL_RESEARCH 갱신 |
| K-039 | OPEN | P2 | Tape Echo 메모리 192 kHz 5 MiB(최장 3.6 s × 3헤드 대비) — 하드웨어에서는 큼 | 하드웨어 빌드에서 최대 시간 제한 또는 테이프 버퍼 다운샘플 |
| K-040 | MITIGATED (v0.7 BBD v2: 2/4 chips + 클록 추종 필터, 800 ms 비결맞음 +7.0 → −20.6 dB(2 chips)) | P2 | BBD는 단일 4096단 칩 모델 → 300 ms 이상에서 강한 앨리어싱(800 ms, 3 kHz 톤이 440 Hz로 접힘) | 의도된 특성이지만 고음질 장지연용 "다중 칩" 옵션 검토 |
| K-041 | OPEN | P2 | FET Compressor의 비율별 임계·니·All 모드·Character 계수는 추정값(1176 실측 없음) | 실기 또는 공개 측정 자료와 비교 |
| K-042 | OPEN | P2 | Tape/BBD/FET 청취 평가·실기 비교 없음, parity 미러 없음 | 사용자 청취(K 항목) |
| K-043 | OPEN | P3 | Tape Echo는 모노 테이프(스테레오 입력은 합산), 스테레오는 헤드 패닝(Spread)으로만 | 필요 시 듀얼 테이프 |
| K-044 | OPEN | P3 | Delay `time_r_mode = Free`는 템포 싱크 시에도 ms 값 사용 | R 싱크 분할 파라미터 추가 검토 |
| K-045 | OPEN | P1 | v0.6 macOS 네이티브 빌드·auval·Logic 미확인 (K-037 포함) | 사용자 Mac `scripts/macos_build_install_verify.sh` |
| K-046 | FIXED (v0.6.1) | P1 | **AB763 M2 고역 잡음 증폭(026.wav DI 히스)**. 원인: NFB 경로에 넣었던 20 kHz(또는 0.2·fs_OS) 2차 LPF가 Nyquist 근처에서 피드백을 잃게 해 10–20 kHz를 M1 대비 +5…+15 dB(1x에서는 14 kHz +18 dB 피크, 샘플레이트 의존) 끌어올림 → DI의 백색 히스(−74.5 dBFS RMS)가 증폭. DSP 자체 잡음·발진은 없음(디지털 무음 → 정확히 0, 조용한 구간 출력 = |H|²×입력 잡음 ±0.1 dB). | 수정: 회로처럼 저항성(광대역) 피드백. 7 kHz 이하 응답 변화 ≤ 0.3 dB, THD 동일, M1 비트 동일. 테스트 `ab763_m2_no_hf_peaking_and_rate_independent_treble` |
| K-047 | OPEN (특성) | P3 | 수정 후에도 M2는 M1보다 10 kHz +4 dB, 95 Hz +6 dB(스피커 보이스코일·공진과 출력관 출력 임피던스의 상호작용, NFB로 제한된 물리적 특성). 잡음이 많은 DI에서는 M2의 히스·저역 잡음이 M1보다 약 2–4 dB 더 들림. 톤스택(Treble 6)이 M1/M2 공통으로 고역 +9 dB | 캐비닛 IR 사용, DI 녹음 레벨 확보(026.wav는 피크 −16.6 dBFS, 잡음 −74.5 dBFS로 SNR이 낮은 편). Noise Gate·고역 컷으로 가리지 않음 |
| K-048 | FIXED (v0.8: 슬롯당 파라미터 16..23을 레이아웃 끝에 추가, 기존 275개 ID 불변, 헤드리스 테스트 PASS — Logic 수동 확인은 K-053) | P2 | 호스트 자동화는 슬롯당 앞 16개 파라미터만 노출. `delay.time_r_ms`(16), `eq_parametric_premium` 밴드 타입(16–20)은 Logic 자동화 불가 | 슬롯당 파라미터 수 확장은 AU 파라미터 레이아웃 변경 → 별도 마이그레이션 설계 필요 |
| K-049 | OPEN | P2 | BBD v1은 컴팬더 바닥 불일치로 −60/−70 dBFS에서 −7/−17 dB, 110 % 발진이 잡음에서 시작하지 않음 | v1은 보존(비트 동일), v2에서 수정 |
| K-050 | OPEN | P3 | Premium EQ는 쌍선형(SVF) — fs/8 위에서 아날로그 원형 대비 벨·셸프 압축(cramping) | 정합(Vicanek) 설계 검토 |
| K-051 | OPEN | P2 | Premium Gate·EQ·BBD v2 청취, EQ 응답 곡선 화면, Logic 자동화·로딩 미확인 | 사용자 Mac |
| K-052 | OPEN | P3 | 실제 깨끗한 기타 DI 미보유 — 게이트 검증은 026.wav(잡음 많은 DI)와 합성 신호(SYNTHETIC)로만 | 깨끗한 DI 제공 시 재측정 |
| K-053 | OPEN | P1 | v0.8 호스트 파라미터 확장(403개)의 Logic 실제 확인 미실행: 기존 프로젝트 오토메이션 유지, 새 파라미터(인덱스 275+) 자동화, AU 캐시 갱신 | 사용자 Mac: v0.7 프로젝트 열기 → 오토메이션 재생 비교, 확장 파라미터 기록·재생 |
| K-054 | OPEN | P3 | pluginval "Parameter thread safety"가 이 VM에서 기본 30 s 제한에 근접(확장 0개도 전체 35 s) — `--timeout-ms` 연장 시 PASS | Mac에서 재측정 |
| K-055 | OPEN | P2 | Premium Phaser 스테이지 수 변경은 즉시 전환(크로스페이드 없음) — 변경 순간 위상 불연속 가능 | 이중 체인 크로스페이드 |
| K-056 | OPEN | P2 | Premium Vibrato 최대 깊이는 중심 지연 5 ms에 묶임 → 0.5 Hz 이하에서 50 cents 이상 불가 | 중심 지연 확장(지연 증가와 교환) |
| K-057 | OPEN | P2 | Uni-Vibe 램프/LDR, Rotary 회전 속도·반경, Tremolo 광학 계수는 근사/대표값(실측 없음) | 실측 또는 공개 자료 |
| K-058 | OPEN | P2 | 새 모듈레이션 7종 청취, Logic 로딩, 실제 기타 DI 검증 없음 | 사용자 |
| K-059 | RESOLVED (v0.9.1) | P2 | Freeze 장기 레벨 드리프트(Hall −2.6, Shimmer −3.3 dB/분). 원인: 프리즈 중에도 분수 지연 Hermite 보간 + 잔여 변조(30 %)가 매 순환마다 고역을 깎음(8 kHz 대역 50 s에 −19 dB). 수정: 프리즈 램프(80 ms) 동안 변조 0, 읽기 위치를 가장 가까운 정수 샘플로 글라이드 → 무손실 직교 루프. 노이즈 300 s 변화 0.035 dB, 대역 ≤ 0.36 dB(60 s) | 청취 확인(정적 루프 — 변조 없는 패드 음색) |
| K-060 | OPEN | P2 | Premium Spring: 처프는 측정되나(300 Hz→3 kHz +5.3 ms) 실제 탱크(Accutronics 4AB3 등) 실측 비교·청취 없음, 꼬리 피키니스 14.3 dB(구형 13.4 dB) | 실측 IR 또는 청취 |
| K-061 | PARTIAL (v0.9.1) | P2 | Shimmer 시프터: v1(v0.9.0)은 두 탭이 25 ms 떨어져 크로스페이드에서 역위상 상쇄 — 60 Hz–4 kHz 중 25–46/146 주파수에서 리플 > 6 dB(최대 9–24 dB). v2(상관 정렬, 새 인스턴스 기본)는 전 간격·44.1/48/96 kHz에서 0.6 dB. 남음: 다성 입력의 목표 외 에너지 −12…−36 dB, 트랜지언트 반복(지연 시프터 한계), 청취 미확인, 웻 내부 지연 25–45 ms | v0.10 Premium Pitch |
| K-062 | PARTIAL | P1 | macOS arm64: v0.9.0(11-26) · v0.9.1+8728b86(12-01, 사용자 실행) 빌드·C++ 156/156·auval PASS, AU 백업 후 설치(`tests/results/*_20261201-095632.txt`; 09:46 1차는 폴더 이동 전 CMake 캐시로 configure 실패). Logic에서 Freeze 기본 작동 확인(사용자). v0.10(7aba33f) macOS arm64 네이티브 빌드·C++ 170/170·auval PASS(12-02, `tests/results/macos_*_20261202-151440.txt`). v0.11 빌드·Logic 청취 미확인 | 사용자 Logic |
| K-063 | OPEN | P3 | 코어는 FTZ/DAZ를 호출자에 의존: `Engine::process`·플러그인은 설정하지만, 효과를 직접 돌리면(단위 테스트·하드웨어 포트) 감쇠 꼬리에서 x86 denormal 감속(Premium Hall 14배 측정). 하드웨어 이식 시 FPCR FZ 필수 | 하드웨어 플랫폼 계층 / 필요 시 새 모델로 flushDenorm |
| K-064 | OPEN | P3 | 프리셋 전환 시 리버브 꼬리 스필오버 없음: 엔진이 3 ms 페이드 후 체인을 교체(클릭 없음, 꼬리 절단). 모든 이펙트 공통 엔진 동작 | 스필오버는 기능 추가(v0.10+) |
| K-065 | NOTE | P3 | v0.9.1: Freeze가 켜진 슬롯을 Bypass하면 Freeze를 풀어 꼬리가 자연 감쇠(사용자 결정 2026-12-01). Bypass 해제 시 Freeze 파라미터가 켜져 있으면 그 순간의 잔향을 다시 붙잡음(새 입력 아님) | 필요 시 UI 표시 |
| K-066 | NOTE | P3 | Custom Drive model 3(Codex 이식): Bias·Symmetry 노브는 model 3에서만 동작(UI에는 모든 모델에서 표시), 오버샘플링 8x 선택은 4x로 동작, 지연 64샘플(2x/4x, v2는 39–41), CPU 약 3–4배(모노 2x 2.8 % vs 0.75 %), ADAA 없음(앨리어싱은 긴 FIR로 억제, D100 −47.5 dB) | UI에서 모델별 노브 숨김 검토 |
| K-067 | NOTE | P3 | v0.9.1 이전 Custom Drive v1/v2/ADAA는 직접 호출 시 NaN 입력 한 번에 상태 오염(ADAA는 크래시). 엔진·플러그인 입구 가드 때문에 제품 경로에서는 발생하지 않음. v0.9.2에서 이펙트 내부에도 가드 추가(유한 입력 비트 동일). 다른 구형 이펙트 14종도 직접 호출 시 같은 오염 — 엔진 경유는 안전 | 필요 시 이펙트별 가드 |
| K-068 | OPEN | P2 | Pitch 청취 미검증: Pitch Shifter 두 엔진, Octaver Clean/Vintage, Harmonizer, Whammy, Micro Pitch 모두 수치 테스트만. 실제 DI는 YIN 일치(90.9 %)만 측정, 이펙트 출력 청취 없음. 상용 제품 비교 없음 | 사용자 Logic |
| K-069 | NOTE | P2 | Low Latency 경로도 웻 지연 25–45 ms(창 50 ms + 정렬 0–20 ms, 보고 0) — 라이브에서 들리는 지연. 30 ms 창은 15–35 ms지만 코드 품질 저하(−10 dB) | 창 길이 선택 옵션 / 별도 저지연 모드 |
| K-070 | NOTE | P2 | Polyphonic HQ 지연 85 ms(44.1 kHz 92.9 ms) — 녹음·DAW(지연 보상)용, 라이브 부적합. 엔진 전환 시 호스트 지연 변경 | 문서화 |
| K-071 | NOTE | P2 | Octaver·Harmonizer·YIN은 단음 전용. 코드 입력 시 Octaver 보이스 차단은 시험 코드에서 동작하지 않음(gate 1.0), Harmonizer 음정은 정의되지 않음 | 다중 음정 인식(v0.11+) |
| K-072 | NOTE | P3 | HQ `transient` 옵션: 단일 플럭 시험에서 어택 차이 없음(둘 다 2 ms) — 효과 미입증, 기본 켬 | 빠른 피킹·실제 DI로 재측정 |
| K-073 | NOTE | P3 | 포먼트(스펙트럼 포락) 보존 미구현 — PV 구조상 가능(검토만) | v0.11 검토 |
| K-074 | NOTE | P3 | 엔진: 슬롯에 새 이펙트가 들어오면 오디오 스레드에서 정렬 버퍼 256 KB를 0으로 채움(할당 없음, 1회) | 필요 시 사용 길이만 초기화 |
| K-075 | OPEN (원인 확인 v0.12) | P2 | AB763 M2 비주기(혼돈성) 성분. **원인**: 출력관 플레이트 전압을 한 샘플 전 1차측 전압(`vPrim_`)으로 계산하는 명시적 지연 결합 + 시컨트 기울기 추정이 강한 출력단 스윙에서 비주기 진동을 만듦. **재현**: 120 Hz 정수 주기 입력(48 kHz, P = 400)에서 출력 y[n+P]−y[n] 잔차 — M2 볼륨 6/−6 dBFS −29.7 dB(출력 대비), 볼륨 7 −46…−50, 볼륨 8 −39…−42, 볼륨 4·5 또는 −18 dBFS 이하 −85…−91 dB, M1 −105 dB, 8x에서 −58.8 dB. 정수 주기 입력이라 앨리어싱은 주기적 → 이 잔차는 앨리어싱이 아님. **배제**: 그리드 전도·Sag·프리앰프 B+ 끄기는 변화 없음(−29…−28.6), 시컨트 고정 −45.6, 플레이트 결합 제거 −88.7. **수정 시험**: 같은 샘플 안에서 플레이트 결합을 뉴턴 1회로 푼 시제품 −81 dB이나 볼륨 8 IMD 34.7 → 64.9 %, 저레벨 앨리어싱 지표 악화(−84 → −64 dB) → 음색 변화, 기존 M2에 적용 불가. **가청성**: NOT TESTED(볼륨 6 부근 강한 피킹에서 출력 대비 −30 dB 광대역 성분 — 들릴 가능성 있음) | 새 모델(M3: 해석적 도함수, NFB와 공동 풀이)로 설계·청취 후 결정, LPF로 가리지 않음 |
| K-076 | FIXED (v0.12, `ir_channels` = Stereo L/R, 새 인스턴스 기본) | P3 | Cabinet: 스테레오 IR은 첫 채널만 사용. 수정: L/R 독립 커널(모노 입력 → 스테레오 출력), Normalize는 두 채널 공통 게인(L/R 비 유지), 레이트 변환·Legacy/Rate-consistent 동일 적용. 모노 IR과 저장값(파라미터 없음 = First channel)은 비트 동일. True Stereo(4채널)는 근거 부족으로 미구현. IR 참조 해시는 여전히 첫 채널 기준 | — |
| K-077 | FIXED (v0.11, `ir_mode` = Rate-consistent, 새 인스턴스 기본) | P2 | Cabinet IR 레벨이 샘플레이트에 따라 변함: 44.1 kHz IR을 48 kHz 세션에서 +0.74 dB, 96 kHz IR −6.02 dB(Normalize 꺼짐). Normalize 켜짐이면 같은 IR이 44.1/48/96 kHz 세션에서 4.34/4.71/7.72 dB. 2 s 넘는 IR은 하드 컷(꼬리 단차). Normalize 스위치 변경은 IR을 다시 불러와야 적용. 수정 후 ±0.01 dB(16 kHz 이하 ±0.14 dB), 10 ms 페이드, 스위치 즉시 반영. 저장값·프리셋(파라미터 없음)은 Legacy | — |
| K-078 | PARTIAL (v0.12) | P3 | 긴 IR CPU. v0.12: 파티션 스펙트럼을 연속 실수/허수 배열로(벡터화) — 출력 비트 동일, 2 s IR 48 kHz 9.6 → 4.1 %, 96 kHz 34.5 → 20.3 %(x86 VM, 모노); 스펙트럼 링을 커널 길이로 줄여 IR 교체 시 리셋 비용 감소. 비균일 분할은 합산 순서가 바뀌어 비트 동일 불가 + 일반 캐비닛 IR(≤ 200 ms)에서 이득 작음 → 보류 | 1 s 이상 IR을 쓰는 사용 사례가 생기면 새 모드로 |
| K-079 | OPEN | P2 | 실시간 여유: Pitch Shifter Polyphonic HQ는 프레임(N = 2048/4096)을 한 블록에서 몰아서 계산 → x86 VM에서 96 kHz·블록 64/128의 p99가 데드라인 초과(184 %/103 %), 48 kHz·64 p99 29 %. 평균은 2–6 %. Low Latency도 96 kHz·64에서 p99 55 %. 64샘플 블록 + 96 kHz에서 드롭아웃 위험. 사용자 Mac의 arm64 Linux VM(macOS 네이티브 아님)에서는 같은 조건 p99 51 %(초과 없음) | 버퍼 ≥ 256(96 kHz) 권장. 프레임 계산을 홉에 분산(지연 1홉 증가 → 새 옵션)은 v0.13+ |
| K-080 | NOTE | P3 | 성능 측정 환경: 클라우드 x86 VM(2코어 공유)은 최대 블록 시간이 스케줄링으로 튐(수백 %) → p99와 평균으로 판단. macOS 네이티브 측정 없음 | Mac에서 `mfx_bench` 실행 |
