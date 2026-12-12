# 숲 웅덩이 비교본

[세 구도 비교](Previews/Compare.html)에서 전체, 잎과 꽃, 물가 시점을 전환할 수 있다. 같은 시점의 세 사진은 같은 카메라와 수면 애니메이션 시각을 사용했다.

| 화면 | 내용 |
| --- | --- |
| A | 촬영 당시의 `/Game/MainRaid/RaidForest`. 이 웅덩이에는 예전 수생식물 배치가 남아 있지 않았다. |
| B | [이전 배치 기록](../AquaticPlants/forest_placement.json)에 있는 20개를 촬영 중에만 복원했다. 현재 수면에 맞춰 Z만 9cm 내렸다. |
| C | `/Game/EditorOnly/Lookdev/L_ForestPuddleGarden`에 저장한 새 안. |

## 편집 위치

비교 맵의 아웃라이너에서 `PuddleGarden_Float`를 선택하고 F를 누르면 웅덩이로 이동한다. 중심은 (-7800, -2100, -6) cm다.

- `PuddleGarden_Float`에 수련잎 22장, 어리연꽃 9무리, 개구리밥 31무리가 있다. 메시별 인스턴스에서 위치와 크기를 조정할 수 있다.
- `PuddleGarden_Margin`에 물가 풀 37무리와 숲의 기존 이끼돌 및 자갈 31무리가 있다.
- `Water_07_ShallowPuddle`의 WaterSurface, ShoreFoam, Riverbed 슬롯에 비교용 재질 인스턴스 3개를 지정했다. 다른 물에 쓰는 공용 재질은 유지했다.
- `Forest_ShallowPuddle_TestWater`는 기존 물 판정과 효과를 위해 유지했다.

비교 맵은 촬영 시점의 숲 사본이다. 채택 시 최신 숲 레벨에 위 두 액터와 해당 웅덩이의 세 슬롯만 반영하면 이후의 다른 숲 작업을 보존할 수 있다.

## 모델

`PuddleGarden.blend` 원본에는 수련잎 4종, 어리연꽃 3종, 개구리밥 3종, 물가 풀 3종이 있다. `Models`의 FBX는 1단위 1m, -Y Forward, Z Up으로 내보냈다. UE 5.8에서 단위 변환을 켜고 배율 1로 가져온다. 버텍스 컬러를 사용하며 재임포트 시 Replace로 색을 유지한다.

잎맥, 꽃잎, 꽃심의 UV는 [기존 공용 텍스처](../AquaticPlants/Textures/T_AquaticPlants_BaseColor.png)에 맞췄다. 블렌더 파일에는 이 이미지를 패킹했다. 새 재질도 `/Game/Environment/AquaticPlants/Textures/T_AquaticPlants_BaseColor`를 참조하므로 이전 모델을 정리할 때 이 텍스처를 보존한다.
