# UI 아키텍처 (v0.12 설계, v0.13 그래픽 디자인 준비)

목표: 새 UI가 소리에 영향을 주지 않고(R2·R5), DSP와 UI의 결합을 낮추며, v0.13에서 그래픽만 갈아끼울 수 있게 한다.
참고 방향(복제 아님): 체인 편집의 직관성(Quad Cortex류), 그래픽 완성도(Neural DSP류), 전문가용 세부 파라미터(Fractal류).

## 1. 스레드와 데이터 흐름 (현재 코드 기준)

| 데이터 | 생산자(오디오 스레드) | 전달 | 소비자(메시지/UI 스레드) | 비용·보장 |
|---|---|---|---|---|
| 입력·출력 Peak/RMS, 클립, Hot, NaN | `Engine::process` | 원자 변수, `readMeters()`가 읽고 리셋 | `Editor::timerCallback`(30 Hz) | 블록당 비교 몇 번. 소리 불변 |
| 블록별 출력 Peak (v0.12) | `Engine::processLane` | 원자 배열, `readSlotPeaks()` | `ChainView::setSlotLevels` | 슬롯·청크당 max-abs 1회. 소리 불변(테스트) |
| Peak Hold·OVER 래치 (v0.12) | — | — | `PeakHoldMeter`(src/core, 메시지 스레드 전용) | 오디오와 무관 |
| 파형·스펙트럼 | `AnalysisTap`(SPSC, 고정 256 KiB) | 패킷 큐(가득 차면 버림) | `AnalysisWorker`(FFT·창은 UI 스레드) → `AnalysisView` | 탭 켜기/끄기가 출력에 영향 없음(테스트) |
| 파라미터 값(자동화·MIDI 반영) | 호스트/엔진 | `ParameterSet` 원자 값 | `ParamPanel` 타이머, 호스트 파라미터 미러 | 프레임마다 DSP 상태 복사 없음 |
| CPU 부하 | `Engine::process` | 원자 변수 | 상단 정보 줄 | — |
| 지연 | `Engine::latencySamples()` | 메시지 스레드 조회 | 정보 줄, `setLatencySamples` | 변경 시 호스트에 통지 |

규칙: UI는 오디오 스레드를 기다리지 않는다(락 없음). 오디오 스레드는 UI 데이터를 쓰기만 하고 실패해도 소리가 변하지 않는다. GUI 프레임마다 DSP 상태 전체를 복사하지 않는다(필요한 값만 원자 변수/SPSC).

## 2. 화면 구성

### Main View
- 상단 바: 프리셋(팩토리/사용자, 저장·불러오기, 변경 표시), 입력 모드, Input/Output Gain, 입력·출력 미터(Peak+RMS+Hold, 클립 LED, OVER 래치·리셋), CPU, 지연, 튜너 버튼, 설정.
- Signal Chain: Pre / (A | B) / Post 레인, 블록 = 카테고리 색 + 이름 + 바이패스 LED + 레벨 스트립(v0.12, 0 dBFS 넘으면 빨강·수치) + 지연 표시. 드래그 재배치, 더블클릭 바이패스, "+" 라이브러리(기존 `ChainView`).
- 하단: 선택한 블록의 Effect Editor 또는 Visualize 탭.
- Tuner: 기존 `tuner` 이펙트(오디오 스레드는 링 버퍼 복사만, YIN은 UI 스레드) → 전체 화면 오버레이로 승격.
- Global Settings: 오버샘플링 기본값, 미터 감쇠/홀드 시간, MIDI 매핑, 테마(소리와 무관한 값만).

### Effect Editor
- 모델별 파라미터는 `ParameterSet` 설명(`describeEffect` JSON: id·범위·단위·스케일·choices)에서 자동 생성 → 새 이펙트도 UI 코드 없이 표시.
- 기본/고급 구분: 파라미터 메타데이터에 `advanced` 플래그 추가 예정(v0.13, id·순서 불변. 예: Cabinet `ir_mode`·`ir_channels`, AB763 `oversampling`, Custom Drive `bias`·`symmetry`는 고급).
- 노브/스위치/Choice: `ParamUnit::Toggle` → 스위치, `Choice` → 세그먼트/드롭다운, 그 외 → 노브(log 스케일 존중).
- 값 직접 입력(더블클릭 텍스트), 기본값 복원(Alt/Option-클릭), 블록 바이패스, 자동화 피드백(타이머가 원자 값 → 컨트롤 갱신, 기존 `ParamPanel`).

### Visualizers
| 시각화 | 데이터 출처 | 상태 |
|---|---|---|
| Spectrum Analyzer | `AnalysisWorker::smoothedSpectrum` | 있음(AnalysisView) |
| Waveform | `AnalysisWorker::waveform` | 있음 |
| Peak/RMS Meter, Clipping | `readMeters` + `PeakHoldMeter` | 있음(v0.12 Hold·OVER) |
| 블록별 레벨 / 내부 0 dBFS 초과 | `readSlotPeaks` | v0.12 |
| EQ Curve | 파라미터만으로 UI 스레드에서 계산(Biquad/SVF 설계식의 크기 응답) — 오디오 상태 불필요 | v0.13 (설계식은 `designBiquad` 재사용) |
| Gain Reduction (Compressor·FET·Limiter·Gate) | 이펙트가 블록마다 최소 게인을 원자 변수에 기록, `Effect`에 읽기 전용 가상 함수 추가 | v0.13 (인터페이스: `virtual float meterGainReductionDb() const`, 기본 NaN = 없음) |

## 3. 클리핑 구분 (v0.12)
- 엔진 내부는 부동소수점: 블록 출력이 0 dBFS를 넘어도 잘리지 않는다 → 블록 스트립은 "헤드룸 정보".
- 플러그인 출력 0 dBFS 이상(OVER): 호스트·변환기가 고정소수점이면 거기서 클립된다.
- 이펙트 내부의 의도된 포화(앰프·드라이브 모델)는 음색의 일부이며 "클립"으로 표시하지 않는다.
- 자동 게인 보상·자동 리미터·숨은 정규화는 넣지 않는다. 출력 보호가 필요하면 사용자가 `limiter` 블록을 체인 끝에 넣는다.

## 4. v0.13 작업 순서(권장)
1. 디자인 토큰(색·타이포·간격)을 `ui/LookAndFeel`에 모으고 컴포넌트는 토큰만 사용.
2. 파라미터 메타데이터 `advanced`·그룹 추가(뒤에 추가, id 불변) → Effect Editor 자동 레이아웃.
3. EQ 곡선, Gain Reduction 인터페이스 구현 + 테스트(시각화 켜기/끄기 출력 비트 동일).
4. 그래픽 리디자인(블록·노브·미터), 스크린샷 회귀(`apps/mfx_ui_snapshot`).
5. Logic/Ableton에서 HiDPI·리사이즈·자동화 표시 확인(사용자).
