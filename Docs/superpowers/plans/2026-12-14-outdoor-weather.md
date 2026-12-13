# 야외 날씨와 지면 반응 구현 계획

> 구현 시 `superpowers:executing-plans` 또는 `superpowers:subagent-driven-development`로 단계별 검증을 진행한다. 아래 항목은 구현 전 제안이다.

**목표**  한 장소에서 흐림, 비, 눈으로 전환할 때 조명과 소리가 함께 바뀌고, 실제로 노출된 표면에만 빗물과 눈이 쌓이게 한다.

**구조**  재사용 가능한 `EnvironmentWeather` 플러그인이 월드별 날씨 상태, 강수 차폐, 강수 효과와 소리를 담당한다. 게임 모듈이 기존 시간대 조명, 수면, 발 접촉을 연결한다. 날씨가 바뀌어도 조명과 물 접촉을 제어하는 주체는 각각 하나로 유지한다.

**기술**  UE 5.8, C++, BP, DataAsset, Niagara, Material Parameter Collection, SoundWave, Unreal Automation.

**관련 설계**  [11월 환경 설계](../specs/2026-11-09-environment-weather-design.md)에서 재사용 구조와 시청각 중심 범위를 이어받는다. 이번 요구에 맞춰 천둥, 낙뢰, 얕은 침수와 적설을 추가한다. [현재 시각 시스템](../../time_of_day.md)을 기준으로 연동한다.

## 공통 범위

- 시작 프리셋은 맑음·흐림·비·눈이다. 비의 강도와 뇌우 빈도는 별도로 조절한다. 수동 미리보기로 먼저 검증한다. 무작위 발생률, 진행 저장, 낙뢰 피해, 이동 감속, AI 감지는 별도 결정 사항이다.
- 기지와 동굴의 기존 조명은 유지한다. 야외 맵의 실내는 창밖 강수와 멀리서 들리는 소리를 유지한다. UE 단위는 cm, 위쪽은 +Z다.
- 첫 대상은 와일드우드 폭포와 얕은 여울, 기존 숲의 웅덩이, 마을의 지붕과 저지대다. 다층 구조와 좁은 처마는 작은 시험 맵에서 먼저 검증한다.
- 경로 기준은 `TunaSweeper/`다. 아래 `Plugin/`은 신설할 `Plugins/EnvironmentWeather/`, `Game/`은 `Source/TunaSweeper/`를 뜻한다. BP와 프리셋은 에디터에서 편집 가능한 애셋으로 저장한다.
- 수치와 애셋 이름은 초기 제안이다. 프로젝트에 기존 날씨 플러그인이 설치됐다고 가정하지 않는다.

## 먼저 확인할 실패 사례

1. 카메라 시야 확보 때문에 지붕이 투명해져도 실내 바닥은 마른 상태여야 한다.
2. 같은 XY에서 다리 위는 눈, 아래는 물일 수 있다. 다리 아래에는 직접 맞는 빗방울이 없어도 발 파문은 생겨야 한다.
3. 웅덩이의 반쪽만 물에 잠기면 나머지 반쪽은 보이고 물이 빠지면 원래 모양이 복원돼야 한다.
4. 화면 안 낙뢰는 직전에 가려진 위치에 떨어지지 않아야 한다. 맵을 떠나면 예약된 천둥이 다음 맵에서 울리지 않아야 한다.
5. 비에서 눈으로 전환하거나 시계로 아침까지 기다린 뒤 물·눈·발자국이 중복되거나 누적 효과가 한꺼번에 재생되지 않아야 한다.

---

## 1. 지붕과 바닥 판정부터 검증

새 파일은 `Plugin/EnvironmentWeather.uplugin`, `Plugin/Source/EnvironmentWeather/EnvironmentWeather.Build.cs`, 같은 모듈의 `Public/WeatherExposure.h`, `Private/WeatherExposure.cpp`, `Private/Tests/WeatherExposureTests.cpp`다. 시험용 `Plugin/Content/Maps/L_WeatherSurfaceTest`와 `Plugin/Content/BP_WeatherShelter`를 만든다.

- [ ] `EnvironmentWeather.Exposure`에서 지붕 위·아래, 2층 바닥, 처마 경계, 뚫린 천장, 나무, 움직이는 차양을 시험한다. 같은 XY의 서로 다른 높이에서 다른 결과가 필요한 사례를 먼저 실패시킨다.
- [ ] `float GetExposureAt(FVector SurfacePoint) const`가 0~1을 반환하게 한다. 지붕·교량·상층 바닥을 강수 차폐 대상으로 명시한다. 카메라 가림 해제, 일반 충돌, 보이지 않는 벽과 분리한다. 잎사귀는 기본적으로 완전 차폐에서 뺀다.
- [ ] 정적 구조물은 위에서 본 차폐 높이를 구역별로 미리 만든다. 강수가 수직일 때 가장 높은 차폐면과 현재 표면의 Z를 비교하면 아래층을 구분할 수 있다. 지붕 자신은 오차 범위 내에서 노출로 처리한다. 얇은 처마, 개폐식 구조물에는 편집 가능한 차폐 볼륨과 국소 갱신을 사용한다.
- [ ] 동일한 차폐 데이터로 강수 입자, 바닥 재질, 수면 파문을 가린다. CPU의 플레이어·낙뢰 판정은 동일한 차폐 대상만 위로 검사한다. 높이 오차와 구역 경계 불일치는 디버그 색으로 검증한다. 강한 옆바람의 정밀 유입은 초기 범위에서 뺀다.
- [ ] 노출과 실제 누적량을 별도로 관리한다. 바닥의 젖음·눈 깊이·발자국에는 표면 ID 또는 층마다 다른 마스크 영역을 할당한다. 문을 닫아도 이미 젖은 바닥은 서서히 마른다. 구멍과 처마를 포함한 시험 맵에서 통과한 뒤 다음 단계로 간다.

## 2. 흐림과 시간대 합성

신규 `Plugin/Source/EnvironmentWeather/Public/WeatherSubsystem.h`, `Private/WeatherSubsystem.cpp`, `Public/WeatherPreset.h`, `Private/Tests/WeatherStateTests.cpp`와 `Plugin/Content/Presets/DA_Weather_*`를 만든다. 게임에서는 `TunaSweeper.uproject`, `Game/TunaSweeper.Build.cs`, `Game/Private/Environment/DaylightCycle.cpp`를 연결한다.

- [ ] `EnvironmentWeather.State`에서 맑음 복원, 비 전환 도중 눈 요청, 일시정지, 맵 이동, 시간 건너뛰기를 먼저 검증한다.
- [ ] `SetWeather(UWeatherPreset* Target, float BlendSeconds)`와 `FWeatherSample GetSample() const`를 제공한다. 구름량, 강수 종류·세기, 직사광·주변광 배율, 안개, 색보정, 뇌우 빈도를 분리한다. 시간 경과와 강수 누적은 게임 시각을 따르되 연출의 재생 속도는 일반 플레이 속도를 유지한다.
- [ ] `ADaylightCycle::ApplyLight`에서 맵 기본값에 시간대 키와 날씨 보정을 한 번만 합성한다. 흐림은 직사광과 그림자 대비를 낮추고 산란광 비율을 높인다. 안개와 채도는 소폭 조절한다. 밤에는 추가 암부 손실을 제한한다. 기존 LUT와 해안 노출 볼륨을 유지한다.
- [ ] 마을 테스트 대상은 기존 `RaidVillage`와 신규 `RaidVillage_Prairie`를 구분한다. 신규 맵은 현재 `ADaylightCycle::IsOutdoorLevel` 목록에 없다. 해당 맵에 적용할 때는 야외 판정과 실제 광원 구성을 먼저 확인하고 대상 목록과 테스트를 함께 갱신한다.
- [ ] 시계로 시간을 넘기면 경과 시간의 최종 상태만 계산한다. 맑음 복귀 시 매번 원래 밝기로 돌아오는지 06·12·18·22시 고정 구도에서 대조한다.

## 3. 비, 천둥, 근거리·원거리 낙뢰

신규 `Plugin/Source/EnvironmentWeather/Private/WeatherStormComponent.cpp`, `Public/WeatherStormComponent.h`, `Private/Tests/WeatherStormTests.cpp`, `Plugin/Content/FX/NS_WeatherRain`, `NS_WeatherLightning`, `Plugin/Content/Audio/`에 비·천둥 원본 음원을 연결한다.

- [ ] `EnvironmentWeather.Storm`에서 후보가 모두 가려졌을 때 근거리 낙뢰 0건, 이벤트당 천둥 1회, 맵 이동 후 예약 0건을 확인한다.
- [ ] 카메라 주변에만 비를 내린다. 빠른 빗방울이 한 프레임에 지붕을 통과하지 않도록 이전·현재 위치 사이를 검사한다. 실내에는 빗소리를 줄이고 지붕에 닿는 소리와 창밖의 비를 남긴다.
- [ ] 먼 벼락은 화면 밖의 방향성 섬광, 구름과 지면에 번지는 빛, 늦은 저음으로 표현한다. 탑다운 화면에서는 하늘이 거의 보이지 않으므로 지형이 순간적으로 밝아지는 연출을 우선한다.
- [ ] 가까운 벼락은 화면 안쪽 후보를 지면에 투영한다. 하늘 노출, 가까운 캐릭터와의 간격, 카메라에서 접점까지의 시야를 확인하고 발광 직전에 재검사한다. 접점이 가려지면 원거리 연출로 전환한다. 줄기·가지·착지 섬광·물 튐은 같은 월드 좌표를 쓴다.
- [ ] 같은 사건의 거리와 방향으로 천둥을 예약한다. 거리 1m당 약 0.003초를 시작값으로 두고 맵 규모에 맞춰 먼 소리 지연을 조절한다. 섬광 강도·재발 간격에 상한을 두고 화면 전체 백색 점멸을 피한다.

## 4. 얕은 침수와 중복 없는 파문

신규 `Game/Public/Environment/RainBasin.h`, `Game/Private/Environment/RainBasin.cpp`, `Content/Environment/Weather/BP_RainBasin`, `MF_WeatherWater`를 만든다. 기존 `Game/Private/Environment/ForestWaterContactSubsystem.h/.cpp`, `TunaSweeperShallowPuddleActor.cpp`, `Game/Private/Character/TunaSweeperTopDownCharacterMovement.cpp`와 `Game/Private/Tests/WaterContactTests.cpp`, `TunaSweeperShallowPuddleTests.cpp`를 확장한다.

- [ ] 평지, 경사, 경계에 걸친 얇은 웅덩이, 깊이 있는 웅덩이, 다리와 하천, 물이 없던 맵의 첫 침수를 재현한다. 발 접촉 한 번당 효과와 소리가 중복되는 경우부터 시험한다.
- [ ] 평소에는 노출된 바닥의 젖음·거칠기부터 변한다. 지정 저지대에는 최소·최대 수위, 차오름·배수 속도, 경계 마스크를 둔다. 초기 수심은 1~5cm로 시험한다. 경사진 길 전체를 동일 두께로 덮지 않는다.
- [ ] `FWeatherSurface ResolveSurface(FVector GroundPoint) const`에서 해당 바닥과 이어진 수면만 비교한다. 기존 하천·호수의 영역은 빗물층에서 제외한다. 실제 웅덩이와 빗물이 겹치면 높은 유효 수면 하나만 노출하고 같은 높이면 기존 수면을 우선한다.
- [ ] `M_ForestGroundPuddle` 계열과 마을의 바닥 혼합 재질을 구분한다. 실제 물이 덮은 픽셀에서만 두께 없는 물 표현과 중복된 젖은 테두리를 감춘다. 진흙·바퀴 자국·원본 액터를 보존한다. 깊이가 0 근처에서 출렁일 때 경계가 깜빡이지 않도록 완충 구간을 둔다.
- [ ] 수면 재질에 노출도와 강수량으로 제어하는 작은 빗방울 파문을 넣는다. 큰 발 파문은 발 접촉 이벤트로 제한한다. 다리 아래에서는 빗방울만 차단한다. 바위·마른 둑과 물 밖으로 파문이 번지지 않도록 수면 경계에서 자른다.
- [ ] 현재 물 접촉 코드는 시작 시 수면이 없으면 타이머를 건너뛰고 일반 수면 진입에는 3cm 기준을 사용한다. 새 침수 영역의 등록·해제와 얕은 수심 전용 판정을 추가한다. 기존 웅덩이 알림과 이동 거리 기반 파문 중 한 경로만 효과를 내도록 한다. 비가 그쳐도 배수가 끝날 때까지 발 파문은 유지한다.

## 5. 눈과 발자국

신규 `Plugin/Content/FX/NS_WeatherSnow`, `Plugin/Content/Materials/MF_WeatherSnow`, `Game/Private/Environment/SnowFootprints.cpp`, `Game/Public/Environment/SnowFootprints.h`, `Game/Private/Tests/SnowSurfaceTests.cpp`를 만든다. 지형과 도로·교량·지붕 대표 재질에 공통 함수를 적용한다.

- [ ] `TunaSweeper.Environment.SnowSurface`에서 지붕 상·하부, 교량 아래 물, 계단, 개방된 발코니, 실내 진입, 좌우 발, 점프와 구르기를 확인한다.
- [ ] 눈송이와 적설 속도를 분리한다. 노출도·표면 방향·허용 재질·누적량으로 기본색, 거칠기, 노멀을 혼합해 눈이 쌓이게 한다. 수면·수직 벽·실내는 제외하고 지붕 위와 노출된 상층은 허용한다. 처음에는 눈 두께를 시각적으로 표현한다.
- [ ] 실제 발 디딤 시점과 좌우 발 위치를 확인해 해당 바닥의 눈 마스크에 눌린 자국을 남긴다. 높이가 다른 층에 전사되지 않도록 표면 ID를 확인한다. 자국 수와 보존 범위를 제한하고 새로 쌓인 눈으로 덮는다.
- [ ] 비에서 눈으로 바뀌면 물이 남아 있는 곳은 물을 먼저 보인다. 눈에서 비로 바뀌면 자국이 옅어지고 눈이 녹아 바닥이 젖는다. 동결과 얼음은 별도 범위다.

## 6. 적용 순서와 검증

- [ ] 시험 맵에서 공통 차폐와 접촉 판정을 확정한 뒤 와일드우드 폭포에서 흐림·폭우·낙뢰를 비교한다. 기존 숲에서 얇은 웅덩이 중복과 복원을, 마을에서 저지대와 지붕 아래 적설을 확인한다.
- [ ] 에디터 자동화에서 `Automation RunTests EnvironmentWeather+TunaSweeper.Daylight+TunaSweeper.Environment.WaterContact+TunaSweeper.Environment.ShallowPuddle+TunaSweeper.Environment.SnowSurface`를 실행한다. 각 단계에서 해당 테스트가 변경 전 실패하고 변경 후 통과하는지 확인한다.
- [ ] 실제 GPU로 같은 카메라, 해상도, 품질에서 맑음·폭우·폭설의 프레임 시간과 VRAM을 측정한다. 초과 시 먼 파문, 강수 입자 수, 마스크 해상도 순으로 줄인다. 실내 누수와 중복 수면은 낮은 품질에서도 허용하지 않는다.
- [ ] 앞선 촬영처럼 와일드우드 고정 구도와 마을 실내외 이동 장면을 기록한다. 게임 빌드에서 수면 CPU 데이터와 플러그인 애셋 참조를 점검하고 검증용 임시 코드는 제거한다.

## 현실적인 한계

모든 지형의 물길과 배수구, 건물 유입을 실시간 계산하는 침수 시뮬레이션은 이 범위에 비해 비용이 크다. 지정 저지대와 공통 젖음 표현부터 적용한다. 모든 메시가 자동으로 정확히 눈을 받고 발자국 깊이에 따라 충돌까지 바뀌는 방식도 별도 개발이 필요하다. 기존 재질·지붕을 분류하는 작업량은 대표 구간을 실제 적용한 뒤 산정한다.
