# 숲 기지 출입구

[접근 시점](Previews/RaidForest_Approach.png) · [주변 지형](Previews/RaidForest_Wide.png) · [환풍구](Previews/RaidForest_Vent.png) · [개폐 영상](Previews/RaidForest_Tidegate.mp4)

문은 무광 회녹색 철판과 짙은 문틀로 구성했다. 패널 사이로 나뉘는 잠금판, 비에 씻긴 녹 자국과 닳은 모서리가 보인다. 상단 가림막 아래에는 짧은 전구색 안내등이 있다. 문 옆의 개폐 표시등은 기존 상태 신호를 사용한다.

## 편집 위치

- [Tidegate.blend](Tidegate.blend)는 문 부품과 동작을 편집하는 Blender 5.2 원본이다. 24fps 기준 1프레임에서 닫히고 97프레임에서 완전히 열린다. 121프레임에 복귀를 시작해 217프레임에 닫힌다. 03 컬렉션의 임시 외벽과 지붕은 데모 맵용이다.
- [ForestSurround.blend](Surround/ForestSurround.blend)는 숲 맵의 바위 9개와 환풍구가 붙은 입구 구조물을 문 기준 좌표로 조립한 원본이다. 각 바위의 오브젝트 원점과 회전, 배율은 기존 배치를 따른다. 각 메시의 로컬 좌표로 내보낸 [FBX](Surround/Models)를 사용하면 된다.
- 길이 단위는 cm다. 문의 가로축은 X, 외부는 −Y, 위는 Z다. UE 임포트를 위해 FBX를 내보낼 때 로컬 Y축을 반전하고 면 방향을 보정했다.
- 기존 블루프린트 `/Game/Environment/Bunker/GarageDoor/BP_RaidBunkerGarageDoor`가 [문 부품](Models)을 사용한다. 새 메시와 재질, 텍스처는 `/Game/Environment/Bunker/GarageDoorTidegate` 아래에 있다. 네 상부 패널은 위에서부터 `UpperPanel`, `UpperPanel02`, `UpperPanel03`, `UpperPanel04` 순이다. 두 표시등은 같은 `MotionIndicator` 메시를 쓰고 Custom Primitive Data 0에서 밝기, 1~3에서 선형 RGB를 읽는다.
- `RaidForest`에서 `Forest_PowerHill_GarageRock_01`부터 `09`까지는 같은 번호의 `SM_Tidegate_Scarp` 메시를 사용한다. 바위를 다시 임포트하면 암석 덩어리별로 볼록 충돌을 생성한다. 총 58개다. `Forest_StartGarageConcretePortal`은 `SM_Tidegate_RockPortal`을 사용한다. 지붕과 측벽, 가림판, 6단 루버와 배관이 한 메시다. 출입구가 비어 있도록 복합 충돌을 단순 충돌로 사용한다.

## 표면

[표면 원본](SurfaceSources/Hillside.png) · [생성 프롬프트](SurfaceSources/Hillside.txt) · [문 텍스처](Textures) · [바위와 환풍구 텍스처](Surround/Textures)

내장 이미지 생성 도구로 만든 암석, 이끼, 도장 강판, 콘크리트 표본을 사용했다. 방향과 높이, 균열과 가장자리에 따라 이끼와 마모를 달리해 각 UV에 구웠다. BaseColor는 sRGB, Normal은 DirectX 방식이다. ORM은 빨강에 앰비언트 오클루전, 초록에 거칠기, 파랑에 금속성을 저장한다. 그늘에서 형상이 읽히도록 문틀과 패널에 색과 오클루전에 비례한 약한 보정을 적용했다. 재질의 `EnamelFill` 기본값은 문틀 0.072, 패널 0.092다. 그늘진 환풍구와 측벽의 `ShelterFill` 기본값은 0.046이다.

| 세트 | 범위 | 크기 |
| --- | --- | --- |
| Frame | 문틀과 레일, 안내등과 상태등 | 2048² |
| Leaves | 접이식 상부 패널 4개와 매립 패널 | 4096² |
| Shell | 데모 맵 외벽과 지붕 | 2048² |
| Scarp | 개별 암석 9개 | 4096² |
| Portal | 숲 맵 지붕과 벽, 환풍구와 식물 | 2048² |

## 검증 자료

- [문 모델](model_manifest.json) · [문 UV](uv_validation.json) · [문 동작 및 상태등](unreal_validation.json)
- [바위와 환풍구 모델](Surround/model_manifest.json) · [주변 메시 UV](Surround/uv_validation.json) · [숲 맵 저장본과 충돌](Surround/unreal_validation.json)
- [촬영 설정](Previews/capture.json) · [닫힘](Previews/RaidForest_Closed.png) · [열리는 중](Previews/RaidForest_Opening.png) · [열림](Previews/RaidForest_Open.png) · [닫히는 중](Previews/RaidForest_Closing.png)
- 정지 화면은 UE 5.8 레벨 뷰포트에서 촬영했다. 영상은 같은 맵의 SceneCapture2D로 해당 액터의 개폐 진행률을 프레임마다 지정해 24fps로 촬영했다. 플레이어의 근접 트리거와 직접 조작은 이 영상의 검증 범위에서 제외했다.
- Blender 스튜디오 렌더 [전체 조립](Previews/Assembly.png) · [닫힘](Previews/Tidegate_Closed.png) · [열리는 중](Previews/Tidegate_Opening.png) · [열림](Previews/Tidegate_Open.png)
