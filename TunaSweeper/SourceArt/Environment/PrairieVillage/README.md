# Prairie Village

UE 5.8에서 `TunaSweeper → Open Level → Raid Village (Prairie)`로 열고 Play를 누르면 낮의 마을을 둘러볼 수 있다. 맵 경로는 `/Game/MainRaid/RaidVillage_Prairie`다. 에디터에서 상점가를 바로 보려면 아웃라이너에서 `TS_Village_ClayWorkshop_03`을 선택하고 뷰포트에서 F를 누른다.

기존 마을의 건물과 소품 위치, 길 모양, 선로와 역, 지형과 해안선, 시작점과 배치 앵커를 기준으로 만든 독립 레벨이다. 기존 게임의 마을 이동 목적지와 퀘스트, 스폰 데이터, 시간대 전환 대상은 그대로 두었다. 물과 해안, 동작 및 상호작용 효과는 기존 프로젝트 자산을 공유한다.

## 플레이 화면

미리보기는 저장소와 같은 상위 경로에 있는 [tuna-artifact/PrairieVillage/Previews](../../../../../tuna-artifact/PrairieVillage/Previews) 폴더에 보관한다. 플레이 화면은 PIE에서 기본 플레이어 카메라로 촬영했다. 카메라에서 캐릭터 중심까지의 거리는 10m, 내려다보는 각도는 60도, 수평 시야각은 70도다.

| [도예점 입구](../../../../../tuna-artifact/PrairieVillage/Previews/Play_Pottery.png) | [실내](../../../../../tuna-artifact/PrairieVillage/Previews/Play_Interior.png) |
| --- | --- |
| ![도예점 입구](../../../../../tuna-artifact/PrairieVillage/Previews/Play_Pottery.png) | ![도예점 안의 진열대와 작업대](../../../../../tuna-artifact/PrairieVillage/Previews/Play_Interior.png) |

[빵집 앞](../../../../../tuna-artifact/PrairieVillage/Previews/Play_Bakery.png) · [잡화점](../../../../../tuna-artifact/PrairieVillage/Previews/Play_Market.png) · [국밥집 실내](../../../../../tuna-artifact/PrairieVillage/Previews/Play_Diner.png) · [우물 광장](../../../../../tuna-artifact/PrairieVillage/Previews/Play_Square.png)

[우물가와 벚나무](../../../../../tuna-artifact/PrairieVillage/Previews/Play_WellTree.png) · [도예점 옆 나무](../../../../../tuna-artifact/PrairieVillage/Previews/Play_Elm.png) · [방파제](../../../../../tuna-artifact/PrairieVillage/Previews/Play_Breakwater.png) · [등대 아래](../../../../../tuna-artifact/PrairieVillage/Previews/Play_Lighthouse.png)

## 전경

![도예점과 식당](../../../../../tuna-artifact/PrairieVillage/Previews/Crossing.png)

[상점가 전경](../../../../../tuna-artifact/PrairieVillage/Previews/MainStreet.png) · [역과 열차](../../../../../tuna-artifact/PrairieVillage/Previews/Station.png) · [풍차와 밀밭](../../../../../tuna-artifact/PrairieVillage/Previews/Field.png) · [등대와 부두](../../../../../tuna-artifact/PrairieVillage/Previews/Seaside.png)

[우물 광장](../../../../../tuna-artifact/PrairieVillage/Previews/WellSquare.png) · [수관과 잎](../../../../../tuna-artifact/PrairieVillage/Previews/Canopy.png) · [방파제 끝](../../../../../tuna-artifact/PrairieVillage/Previews/BreakwaterHead.png)

## 모델 편집

UE 자산은 `/Game/Environment/PrairieVillage`에 있다. 아래 Blender 4.5 파일의 각 오브젝트는 같은 이름의 스태틱 메시와 대응한다. 오브젝트의 `UnrealAsset` 속성에 UE 경로를 기록했다.

| 파일 | 모델 수 | 구성 |
| --- | ---: | --- |
| [Street.blend](Street.blend) | 7 | 상점, 주택, 창고 |
| [Landmarks.blend](Landmarks.blend) | 6 | 국밥집, 등대, 사일로 등 |
| [TownProps.blend](TownProps.blend) | 37 | 상점 진열대, 가구, 가로 시설물, 울타리 |
| [Groves.blend](Groves.blend) | 6 | 가로수 세 종류와 낮은 식재 세 종류 |
| [Countryside.blend](Countryside.blend) | 30 | 수목, 농작물, 바위, 야외 소품 |
| [Farm.blend](Farm.blend) | 20 | 농가, 풍차, 부속 건물과 부재 |
| [Rail.blend](Rail.blend) | 6 | 기관차, 객차, 연결부, 승강장 칸막이와 문 |
| [Works.blend](Works.blend) | 55 | 승강장, 선로, 다리, 절벽, 동굴과 설비 |
| [Salvage.blend](Salvage.blend) | 30 | 해안 구조물, 잔해, 수거장 소품 |

Blender 파일은 센티미터 단위다. 각 오브젝트를 한눈에 볼 수 있게 벌려 두었으므로 개별 메시를 내보낼 때는 오브젝트 원점을 기준으로 삼는다. UE와 Blender 사이에서 Y축 방향이 반대다. 모델의 면 색은 코너별 색상 속성 `Paint`에 저장했고, 식생의 흔들림에 쓸 높이 가중치는 `HeightWeight`에 분리했다. UE에서는 버텍스 색의 RGB와 알파를 각각 사용한다. 충돌 도형과 상호작용 영역은 UE에서 관리한다.

## 외장과 지면 편집

- 건물은 `M_Prairie_Rooms`, 농가와 역 등 외부 구조물은 `M_Prairie_Siding`에서 햇빛에 바랜 칠과 빗물 자국, 벗겨진 부분을 표현한다. `Weathering`으로 전체 강도, `SoilStain`으로 하단의 흙 얼룩, `SmallElementWear`로 작은 부재의 마모를 조절한다. 실내 진입 시 벽과 지붕 가림은 건물 블루프린트와 `M_Prairie_Rooms`에서 처리한다.
- 잔디 메시 `SM_Prairie_VillageLawnGrass`는 [Countryside.blend](Countryside.blend)에 있다. `M_Prairie_Orchard`에서 밑동과 잎 끝의 색을 조절한다. 기존 `VillageGrass_*` 네 구역에 더해 아웃라이너의 `Environment/Prairie/Groves` 아래 `Prairie_Grass_*` 네 구역에서 빈터와 길가의 풀을 편집할 수 있다.
- 방파제 다섯 구간과 등대 하부는 레벨의 재질 슬롯에서 `M_Prairie_Saltwood`를 사용한다. `Weathering`으로 나뭇결의 갈라짐과 마모를, `SeaSpray`로 소금 자국과 물때를 조절한다.
- 우물 광장의 `M_Prairie_WellStone`은 [T_Prairie_Tessera](Paint/T_Prairie_Tessera.png)의 R 채널로 타일 모서리까지의 거리, G로 타일별 편차, B로 균열을 읽는다. 로컬 XY 기준 13.76m 정사각형에 맞춰 만들었다. `GroutSoil`로 줄눈과 가장자리의 흙을 조절한다.

## 흙길의 얼룩 마스크

`M_Prairie_Pasture`와 `M_Prairie_Lane`에서 같은 월드 좌표와 `RoadEdgeWander` 값(기본 1.22)을 쓴다. [Paint](Paint) 폴더의 `RoadDistance`는 길 경계까지의 부호 있는 거리, `WagonWear`는 통행 흔적, `Roots`는 풀밭의 음영이다. 이 세 마스크는 지형에 고정돼 있어 길이나 식재 위치를 크게 옮기면 함께 갱신해야 한다. 데이터 마스크는 모두 sRGB를 끈다.

[T_Prairie_Erosion](Paint/T_Prairie_Erosion.png)은 주기적으로 반복되는 512×512 노이즈다. 난수 격자 사이를 부드럽게 보간한 뒤 서로 다른 해상도의 결과를 가중합했다. R은 넓은 얼룩, G는 방향성 있는 결, B는 부서진 가장자리다. 같은 텍스처를 약 16.8m, 6m, 2.17m, 0.91m 간격으로 반복해서 각각 `domain`, `bank`, `scuff`, `grit`에 담는다.

길 안쪽이 양수인 거리 맵을 한 번은 원래 위치에서, 한 번은 R과 B로 좌표를 흔든 위치에서 읽는다. 두 값을 섞고 거리에 작은 굴곡을 더한다. 아래는 최종 마스크까지의 재질 코드 발췌다. `Breakup`은 `RoadEdgeWander` 입력이고 거리 단위는 cm다.

```hlsl
float2 wobble=(domain.rb-.5)*float2(104.,78.)+(bank.rb-.5)*51.+(scuff.rb-.5)*13.;
float raw=Texture2DSample(Trail,TrailSampler,laneUV).r*512.-256.;
float ground=Texture2DSample(Trail,TrailSampler,laneUV+wobble*Breakup/25600.).r*512.-256.;
float detour=(bank.r-.5)*65.+(scuff.r-.5)*43.+(grit.b-.5)*19.;
float d=lerp(raw,ground,.85)+detour*Breakup;
d=lerp(d,max(raw-28.,d),smoothstep(33.,95.,raw));
float soft=smoothstep(-72.,31.,d);
float damp=(1.-smoothstep(0.,105.,abs(d+12.)))*saturate(bank.r+grit.r*.43);
float patina=smoothstep(-48.,1.,d+20.*(grit.r-.42)+13.*(scuff.b-.5));
float brokenEdge=lerp(soft,patina,.32);
```

`brokenEdge`가 0일 때 풀밭, 1일 때 흙길이다. `damp`는 밝은 흙과 풀밭 사이에 어두운 흙이 남는 별도 마스크다. 길 바깥 약 12cm에서 가중치가 가장 크다.

## 나뭇잎

[Groves.blend](Groves.blend)의 가로수 3종과 [Countryside.blend](Countryside.blend)의 벚나무 및 잎 묶음 3종은 [T_Prairie_LeafSpray.png](Paint/T_Prairie_LeafSpray.png)를 공유한다. 잎 묶음을 수관의 곡면에 따라 기울여 배치했다. `FaceUV`에서 잎의 U 범위는 8~9이고 UE 재질에서 8을 빼고 읽는다. Blender에서는 반복 샘플링을 쓴다. 이 텍스처는 sRGB를 켜고 원본 알파를 사용한다. UE에서 최대 크기는 512이고 마스크 임계값은 0.38이다. `M_Prairie_Canopy`에서는 기존 캐릭터·커서 가림 마스크와 잎 알파를 곱한다.

<details>
<summary>내장 이미지 생성 도구에 사용한 잎 텍스처 프롬프트</summary>

Square RGBA foliage card for a painterly daytime village game. One dense organic spray of 16–22 overlapping connected broadleaf leaves, seen straight on. A loose rounded asymmetric silhouette with individual pointed leaf tips projecting on all sides, tiny gaps and a dense opaque center. Each distinct curved leaf has a narrow bright yellow-green sunlit rim and a darker moss-green base. Clean broad gouache shapes, subtle simple midribs, fresh olive and meadow greens. Fill 94% of the square, fully in frame. Native transparent background. No visible stems, outline around the group, white halo, cast shadow, glow, text or border.

</details>
