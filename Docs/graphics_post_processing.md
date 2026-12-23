# 마을 레이드 포스트 프로세스 분리 시험

[원본 비교 슬라이더와 확대 보기](https://tuna-sweeper-qa.pages.dev/performance/) · [TSR](https://tuna-sweeper-qa.pages.dev/performance/images/2026-12-24/tsr.png) · [TAA](https://tuna-sweeper-qa.pages.dev/performance/images/2026-12-24/taa.png)

PostAA1080의 390·470·555프레임에서 TSR → TAA → TSR 순으로 촬영했다. 전체 화면의 차이는 작고 확대 시 머리 장식과 나무문 대각선에서 TSR 경계가 약간 더 선명하다. 시간이 느리게 흐르는 상태에서 촬영해 이동 중 잔상은 판정할 수 없다.

2026-12-24 · UE 5.8 · RTX 4060 · DX12 · High · DLSS Off · 1920×1080 출력 및 내부 렌더링

## 결과

**먼저 비교할 후보는 TSR이다.** 두 실행에서 TSR은 약 2.70 ms, TAA는 약 0.29 ms였다. 패스 비용 차이는 약 2.4 ms다. 일반 후처리 품질을 3에서 0으로 내려도 `GPU/Postprocessing` 차이는 약 0.04 ms였다. 커스텀 후처리 머티리얼을 껐을 때도 이 열은 거의 변하지 않았다.

각 칸은 1차 / 2차 실행의 중앙값(ms)이다. 기본 행은 각 실행의 첫 기준 구간이다.

| 조건 | 전체 프레임 | GPU 전체 | 일반 후처리 | TSR 또는 TAA | 모션 블러 |
|---|---:|---:|---:|---:|---:|
| 기본 | 26.12 / 23.59 | 25.36 / 22.90 | 0.576 / 0.571 | 2.694 / 2.706 | 0.164 / 0.168 |
| ShowFlag.PostProcessMaterial 0 | 26.82 / 20.61 | 25.83 / 19.33 | 0.575 / 0.577 | 2.700 / 2.719 | 0.164 / 0.168 |
| sg.PostProcessQuality 0 | 22.15 / 19.66 | 20.83 / 17.96 | 0.531 / 0.535 | 2.700 / 2.722 | 0.164 / 0.168 |
| r.AntiAliasingMethod 2 (TAA) | 24.31 / 19.21 | 23.30 / 16.57 | 0.518 / 0.519 | 0.285 / 0.288 | 0.182 / 0.185 |
| ShowFlag.PostProcessing 0 | 19.53 / 20.47 | 15.75 / 16.21 | 0.061 / 0.060 | 0 / 0 | 0 / 0 |
| r.MotionBlurQuality 0 | 25.73 / 22.52 | 24.65 / 21.41 | 0.580 / 0.576 | 2.687 / 2.698 | 0 / 0 |

기본 설정으로 복원한 구간까지 포함하면 GPU 전체 중앙값은 1차 23.31–26.01 ms, 2차 13.78–22.90 ms였다. 실행마다 시작 위치와 시야가 조금씩 달랐다. 전체 시간의 변동이 커서 패스 절감량이 그대로 FPS 개선으로 이어진다고 보기 어렵다. 다음 검증은 같은 이동 경로에서 TSR과 TAA의 풀·울타리 깜빡임, 적 윤곽과 잔상, 프레임 P95를 비교하는 것이다.

## 무엇을 비교했나

[해상도 시험](graphics_performance.md)과 같은 방식으로 타이틀을 거쳐 마을 레이드에 진입했다. 카메라를 움직이지 않고 한 번에 한 항목을 바꿨다. 두 번째 실행은 순서를 뒤집어 시간에 따른 영향을 확인했다. 각 조건 전환 후 45프레임 이상을 제외하고 100프레임의 중앙값을 구했다. 수치는 모두 ms이며 작을수록 빠르다.

CSV의 `GPU/Postprocessing`, `GPU/TemporalSuperResolution`, `GPU/TAA`, `GPU/MotionBlur`는 별도 열이다. 전체 후처리를 비활성화하면 여러 열의 비용이 함께 사라진다. 이때의 GPU 시간 차이 전부를 커스텀 머티리얼 비용으로 계산할 수 없다.

## 재현 방법

1. 별도 사용자 설정으로 `-game -RenderOffscreen -d3d12 -csvCaptureFrames=1760 -csvGpuStats -ExitAfterCsvProfiling`을 사용한다. 90프레임에 `open /Game/MainRaid/RaidVillage_Prairie`, 210프레임에 `stat unit`이 표시된 화면을 캡처한다.
2. 410프레임부터 150프레임마다 아래 조건으로 바꾼다. 이전 변경은 복원한다. 기본 상태는 `sg.PostProcessQuality 3`, `r.AntiAliasingMethod 4`, `r.MotionBlurQuality 4`이며 ShowFlag 강제 설정은 2로 해제한다.
3. 첫 실행은 머티리얼 끄기 → 품질 0 → 기본 → TAA → 기본 → 전체 끄기 → 기본 → 모션 블러 끄기 → 기본 순서다. 두 번째는 모션 블러 끄기 → 기본 → 전체 끄기 → 기본 → TAA → 기본 → 품질 0 → 머티리얼 끄기 → 기본 순서다.
4. 로컬 원본은 `TunaSweeper/Saved/PerfProbe/`의 `Post1080`, `PostReverse` 아래 `Saved/Profiling/CSV`에 있다. 각 실행의 첫 기준 구간은 306–405프레임이다. 이후 구간은 150프레임씩 이동한다.

## 해석 범위

정지 상태의 짧은 표본이다. 출현 오브젝트, 그림자 비용과 가용 VRAM이 바뀔 수 있다. 달리기, 카메라 회전, 피격 및 전환 효과는 별도 검증이 필요하다. [게임 설정 코드](../TunaSweeper/Source/TunaSweeper/Private/Settings/TunaSweeperGameUserSettings.cpp)가 모션 블러 품질을 따로 지정해 첫 실행에서 후처리 품질을 0으로 내려도 실제 모션 블러 품질은 4를 유지했다.
