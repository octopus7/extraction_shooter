# 평원 웨이브 방어 경고음

`SW_WaveDefenseWarning.wav`는 방향 예고, 방어 구역 이탈, 코어 내구도 저하에 공통으로 쓰는 0.16초짜리 신호다. 48 kHz 모노 PCM 16비트로 저장했다. 재임포트 대상은 `/Game/MainRaid/WaveDefense/SW_WaveDefenseWarning`이다. `DA_PlainsWaveDefense`의 `WarningSound`가 이 에셋을 참조한다.

두 음을 외부 샘플 없이 합성했다. 첫 음은 1046.5 Hz로 68 ms, 뒤따르는 음은 784 Hz로 87 ms이며 사이에 5 ms를 비웠다. 첫 음과 둘째 음의 상대 이득은 0.9와 1이다. 각 음의 시작 4 ms와 끝 23 ms에는 사인 제곱 곡선을 적용했다. 2차·3차 배음을 처음에만 강조하고 빠르게 감쇠시켰다. 전체 신호의 샘플 피크는 −10.25 dBFS다.
