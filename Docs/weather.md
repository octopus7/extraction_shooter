# 야외 날씨

[시간대 조명](time_of_day.md) · [단계별 계획](superpowers/plans/2026-12-14-outdoor-weather.md)

시연 영상은 로컬의 `TunaSweeper/SourceArt/Environment/Weather/Previews/`에 보관하며 Git에서 제외한다.

## 에디터에서 미리 보기

1. UE 5.8에서 `/Game/MainRaid/RaidForest_Wildwood`를 열고 플레이한다. 야외 맵에서는 `BP_DaylightCycle`이 날씨 액터 한 개를 자동으로 준비한다.
2. 아웃라이너에서 플레이 월드의 `BP_WeatherRig`를 선택한다. Details의 `Preset`을 바꾸면 `Blend Seconds` 동안 전환된다. 기본값은 맑음과 5초다. 맵을 시작할 때 특정 날씨로 고정하려면 맵에 직접 이 BP를 한 개 배치하고 프리셋을 지정한다.
3. 콘텐츠 브라우저에서 플러그인 콘텐츠 표시를 켜면 `/EnvironmentWeather/Presets`에서 네 프리셋을 편집할 수 있다. `Cloud`, `Rain`, `Storm`, `Wind`는 각각 구름량, 강수량, 뇌우 빈도, 바람의 0~1 값이다.

| 프리셋 | 하늘과 지면 | 낙뢰 |
| --- | --- | --- |
| DA_Weather_Clear | 맑은 시간대 조명이 돌아오고 물이 빠진 뒤 젖음이 사라진다 | 없음 |
| DA_Weather_Cloudy | 직사광이 약해지고 안개와 채도가 변한다 | 없음 |
| DA_Weather_Rain | 빗소리와 바람, 젖은 지면, 빗방울 파문이 나타난다 | 없음 |
| DA_Weather_Downpour | 강한 비와 바람, 저지대 침수 | 자동 발생 |

블루프린트에서 `WeatherSubsystem`의 `Get Weather Rig`로 액터를 찾아 `Set Weather` 또는 `Set Conditions`를 호출한다. 촬영할 때는 `Automatic Lightning`을 끄고 `Strike`를 호출한다. 근거리 목표를 영벡터로 주면 화면 안에서 접점을 찾는다. 유효한 목표가 없으면 원거리 섬광과 지연된 천둥만 재생한다. 반환값은 근거리 낙뢰가 실제로 발생했는지 나타낸다. `Flash Strength`로 섬광을, `Particle Density`로 비와 작은 파문의 수를 조절한다.

## 지붕과 수면 배치

- 메시 이름에 `Roof`, `Awning`, `BridgeDeck`이 있으면 방향과 크기를 반영한 바운딩 박스로 차폐한다. 별도 표면은 액터나 컴포넌트에 `WeatherRoof` 태그를 붙인다. 자동 판정에서 제외하려면 `WeatherPass`를 붙인다. 카메라 때문에 지붕이 투명해져도 차폐는 유지된다.
- 뚫린 천장이나 폭이 좁은 처마에는 자동 판정을 빼고 `/EnvironmentWeather/BP_WeatherShelter`를 여러 개 놓는다. 가동식 차양은 위치와 `Closed`로 조정한다. 비가 직접 닿는 판정과 기존 물의 배수는 별개다. 큰 나무의 잎은 기본 차폐 대상에서 제외된다.
- `/Game/Environment/Weather/DA_RainBasins`에 맵 이름과 바닥 기준점, XY 반경, 최대 수심을 cm로 입력한다. `BP_RainBasin`을 직접 배치해도 된다. 같은 저지대를 두 방식으로 중복 등록하지 않는다. 물은 수평으로 차오르며, 하천은 별도 수면으로 유지한다. 급경사, 낭떠러지, 교량 경계는 작은 영역으로 나눠 배치한다.
- 초기 등록 수는 와일드우드 2곳, 기존 숲 24곳, 기존 마을과 프레리 마을 각각 2곳이다. 바닥의 웅덩이와 젖은 가장자리는 실제로 잠기는 부분만 가린다. 마을 진흙의 다른 채널은 유지한다. 영구 수면, 별도 웅덩이와 침수 영역 중 한 경로에서 발 접촉을 처리한다.

## 동작 범위와 검증

- 조명과 색보정은 시간대별 기본값에서 계산한다. 기지와 동굴은 실내 조명을 유지한다. 같은 플레이 세션의 맵 이동과 기지 시계 대기는 날씨 상태를 이어 받는다. 천둥 예약은 맵마다 끝난다. 날씨를 저장 슬롯에 기록하는 기능, 자동 날씨 선택, 적설과 발자국, 낙뢰 피해는 이번 범위에서 제외했다.
- 비와 낙뢰는 카메라 주변의 동적 메시로 그린다. 빗방울과 발 파문은 주변 수면을 여덟 방향으로 검사해 반경을 제한한다. 불규칙한 물가와 복잡한 지붕에는 근사 오차가 남을 수 있다. 침수는 지정 저지대에서만 일어난다.
- 에디터 전용 `/Game/EditorOnly/Weather/L_WeatherSurfaceTest`에 다리와 물, 천장 구멍, 두 층, 개폐식 차양, 부분적으로 겹치는 웅덩이가 있다. 폭우가 이어지면 수위가 4cm 올라간다. 맑음으로 바꾸고 배수 뒤 수면이 사라지는지 확인한다.
- 에디터 콘솔에서 `Automation RunTests EnvironmentWeather+TunaSweeper.Daylight+TunaSweeper.Environment.WaterContact+TunaSweeper.Environment.ShallowPuddle+TunaSweeper.Environment.RainBasin`을 실행한다.
- 영상은 와일드우드 정오 고정 카메라에서 30fps로 녹화했다. 약 1.5초부터 흐려지고 5.2초부터 폭우로 전환한다. 7.9초에 원거리 섬광, 10.8초에 수면 낙뢰가 발생한다. 13.4초부터 비가 약해지며 16.7초부터 맑아진다. 영상 소리는 프로젝트 원본 비·바람·천둥을 녹화 시각과 거리 지연에 맞춰 물소리와 별도로 믹싱했다.
