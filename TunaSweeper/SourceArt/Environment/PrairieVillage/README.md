# Prairie Village

UE 5.8에서 `TunaSweeper → Open Level → Raid Village (Prairie)`로 열고 Play를 누르면 낮의 마을을 둘러볼 수 있다. 맵 경로는 `/Game/MainRaid/RaidVillage_Prairie`다. 에디터에서 상점가를 바로 보려면 아웃라이너에서 `TS_Village_ClayWorkshop_03`을 선택하고 뷰포트에서 F를 누른다.

기존 마을의 건물과 소품 위치, 길 모양, 선로와 역, 지형과 해안선, 시작점과 배치 앵커를 기준으로 만든 독립 레벨이다. 기존 게임의 마을 이동 목적지와 퀘스트, 스폰 데이터, 시간대 전환 대상은 그대로 두었다. 물과 해안, 동작 및 상호작용 효과는 기존 프로젝트 자산을 공유한다.

## 마을 둘러보기

[12월 15일 변경 전후와 플레이 화면](../../../../../tuna-artifact/PrairieVillage/Progress/2026-12-15/index.html)에서 양쪽 해안, 토끼 기지, 서쪽 터널, 담장이 있는 마을을 비교할 수 있다. 전경 촬영에서는 멀리 있는 풀과 나무도 확인할 수 있도록 표시 거리를 늘렸다. [12월 14일 작업 과정](../../../../../tuna-artifact/PrairieVillage/Progress/2026-12-14/index.html), [당시 마을 전경](../../../../../tuna-artifact/PrairieVillage/Previews/Completed/Village.png), [동쪽 역세권](../../../../../tuna-artifact/PrairieVillage/Previews/Completed/EastStation.png), [마을과 두 능선](../../../../../tuna-artifact/PrairieVillage/Previews/Completed/RimTown.png), [플레이 화면](../../../../../tuna-artifact/PrairieVillage/Previews/Completed/Play)도 따로 보관했다.

| 구역 | 아웃라이너에서 찾을 액터 | 확인할 요소 |
| --- | --- | --- |
| 우물 남쪽 공원 | `PC_Arbour_Gazebo`, `PC_Arbour_FlowerBeds` | 자연석 산책로 안쪽 정자 꽃밭과 그네, 벤치 |
| 서쪽 과수원 | `PC_PipOrchard_AppleCart` | 사과나무 8그루, 벌통 3개, 수확용 사다리 |
| 북쪽 상가 | `PC_Greengrocer_ProduceStall` | 청과 노점, 서점, 시계점, 보안관 사무실, 소방서와 화물 적재장 |
| 수로 | `PC_MillRun` | 서쪽 유입구와 진입 경사로, 빨래터, 돌다리 아래 통로, 목교, 동쪽 계단과 배수구 |
| 남서쪽 목장 | `PC_Dairy_RanchGateway` | 소 5마리, 여물통, 급수 펌프와 헛간 |
| 주택가 | `PC_Hearthside_YardBarn` | 주택 9채 추가, 주택용 헛간 3곳, 화단과 마당길 |
| 자재 공터 | `PC_LotA_`부터 `PC_LotD_` | 각 부지 한가운데 7×6m를 비우고 목재, 천막, 상자 등을 가장자리에 배치 |
| 외곽 폐가 | `PC_RuinA_`부터 `PC_RuinC_` | 각 4×4m 바닥과 2m 벽체 모듈을 조합한 옛 주택, 수레 작업장, 식당 |
| 동쪽 역 | `PE_` | 업무건물 여섯 동의 로비, 공장 두 곳, 변전소와 송전선 |
| 북동쪽 철길 안쪽 | `PE_RelayHill`, `PE_RelayDish` | 두 공장의 담장 사이에서 시작해 흙비탈을 감아 오르는 길과 정상의 위성 접시 |
| 텃밭 | `PG_` | 작물이 다른 여덟 구역과 한쪽에만 난 출입구 |
| 남쪽 해변길 안쪽 | `PV_Seaview_Belvedere`, `PV_Seaview_Fountain` | 언덕 위 본관과 주택 세 채, 분수 중정과 바다 쪽 전망 정자 |
| 동서 외곽 | `PR_WestCrown_`, `PR_EastCrown_` | 수직으로 갈라진 사암 절벽, 바위턱과 산기슭에 쌓인 돌 |
| 서쪽 진입로 | `PT_PassCapRock_01` | 능선에 이어지는 사암 지붕, 양쪽 암벽과 무너진 돌계단 |
| 서남 해변 | `PT_CWWreck_01`, `PT_TideLugger_01` | 난파선 주점과 계단, 어망 수선장, 해적 고양이의 범선 |
| 동남 해변 | `PT_CGLookout_01`, `PT_TideLaunch_01` | 해병 고양이의 망루, 숙소, 보급소와 순찰선 |
| 토끼 대장 서쪽 | `PT_HareCommandHall_01` | 지휘소, 생활관, 취사장과 망루 |
| 토끼 대장 동쪽 | `PT_HWGarage_01` | 정비소, 수리대와 부품 보관소 |
| 철길 남쪽 | `PC_HarvestLane_Wagon` | 길이 끝나는 곳의 목책과 수확 마차 |
| 주택가와 공원 | `Boundary_OldWest`, `Boundary_Green` | 목책과 돌담, 닫힌 문과 열린 쪽문, 담장을 따라 심은 꽃 |

추가한 레벨 액터는 `Environment/Prairie` 아래에 구역별로 정리했다. 상가와 주택은 기존 건물 블루프린트의 방과 출입구를 유지하고 인스턴스별로 외장과 가구를 지정했다. 간판은 외장에 포함해 실내 진입 시 지붕과 함께 가려진다. 상점, 관공서, 목장은 배경 시설이며 판매나 목축 로직은 포함하지 않는다.

수로는 북쪽 큰길 남측을 따라 약 60m 이어진다. 도로 기준 높이는 약 150cm, 하부 보행로는 −86cm, 수면은 −110cm, 물속 바닥은 −130cm다. `PC_MillraceCut`의 충돌면과 파낸 랜드스케이프를 함께 사용한다. `PC_MillRun`은 물 접촉 판정을 위해 CPU 접근을 허용하고 컴포넌트 태그 `WaterSurface`를 사용한다. `M_Prairie_Race`의 `FlowCmPerSecond`는 +Y 방향 유속, `Clarity`는 불투명도다. 수로를 옮길 때는 지형과 다리, 수면의 월드 좌표 기반 물가·유입구 마스크도 맞춰야 한다.

## 남쪽 해변길의 언덕 주택가

해변으로 내려가기 전 철길 안쪽에 약 1,237㎡의 주택가가 있다. 서쪽 진입로에서 분수를 거쳐 전망 정자까지 오르는 길은 약 73m이고, 북쪽 수박밭 옆 계단을 오르면 본관 뒤뜰로 연결된다. 길과 정원, 주택, 조명은 아웃라이너의 `Environment/Prairie/Seaview`에서 찾을 수 있다. 수레 작업장 폐허(`PC_RuinB_`)는 서쪽 풀밭으로, 삼륜차(`PA_Village_RabbitTrike_009`)는 주택가 동쪽으로 옮겼다.

[SeaviewHeights.blend](SeaviewHeights.blend)의 메시 8개는 모두 월드 좌표 (−8200, 2000, 150.2)cm에 회전 없이 배치한다. `PV_Seaview_Hill`이 계단과 경사로의 보행면을 제공하고 `PV_Seaview_Parapets`가 돌담과 난간의 통과를 막는다. 분수의 물은 `M_Prairie_SpringFlow`에서 UV0와 정점 색 알파로 위아래 수면, 네 갈래 물줄기, 물거품과 물방울을 구분해 움직인다. 물의 정점 변위를 위해 분수 컴포넌트에서 `Evaluate World Position Offset`을 켠다.

`SM_Prairie_SeaviewBorders`에 동남쪽 주택(`Oriel`) 아래의 비탈 식생을 묶었다. 옹벽 아래에는 연보라색 데이지를 두 무리로 심고, 흙이 드러난 비탈에는 세이지와 야생 메밀, 가는 풀을 흩어 놓았다. 돌 사이에는 잎이 장미 모양으로 모인 두들레야를 배치했다. 이 메시의 충돌은 끄고, 지형을 바꾸면 옹벽 아래와 전망 정자 쪽의 식물이 비탈에 붙어 있는지 낮은 카메라로 확인한다.

[SeaviewVillas.blend](SeaviewVillas.blend)의 본관(`Belvedere`, 외벽 기준 12.6×8.35m)과 `Cypress`, `Rosebay`, `Oriel`은 각각 `Seaview/BP_Prairie_*` 블루프린트에 대응한다. 네 건물 모두 현관으로 들어가 층고 280cm의 2층까지 걸어서 오를 수 있다. 별장과 같은 두 줄 계단을 사용하며, 폭은 120cm이고 각 경사로의 수평 길이는 210cm다. 계단과 난간의 보이는 부분은 `_Rooms`에, 실제 계단과 중간참, 2층 바닥의 충돌은 `_Support`에 있다. 현관과 본관 뒤쪽 문을 옮길 때는 지형 쪽 문턱도 함께 확인한다.

건물의 `VillageInterior` 영역 안에서는 플레이어의 높이에 따라 외벽과 지붕을 걷어 내고 2층 바닥과 위층 가구를 함께 표시한다. `M_Prairie_SeaviewUpper`의 `StoreySection` 값은 외벽과 외장에 0, 2층에 1, 계단과 실내에 2를 쓴다. 재질이나 정점 색을 바꿀 때는 계단을 오르내리며 중간참, 위층 창틀과 아래층 가구가 잘 보이는지 확인한다.

좁은 계단의 양쪽 난간 사이에서도 길을 찾도록 네 주택의 `StairNavigation` 컴포넌트가 해당 내비게이션 타일에 높은 해상도를 요청한다. 이 레벨의 `Village_Region2_Recast`는 기본 셀 19cm를 유지하고 고해상도 셀은 폭 4.75cm, 높이 5cm로 설정했다. 타일 한 변 988cm는 기본 셀 52칸과 고해상도 셀 208칸이 정확히 맞닿는 길이다. 해상도를 바꾸면 실내뿐 아니라 출입문, 담장 옆길, 외부 계단에서 타일 경계를 넘어가는 경로도 확인한다.

## 북동쪽 위성 접시 언덕

동쪽 역에서 제분소(`PE_GrainMill`)와 보일러 공장(`PE_BoilerWorks`) 사이로 들어가면 철길 안쪽을 따라 정상까지 약 111m의 흙길이 이어진다. 정상은 마을보다 약 10.2m 높다. 아웃라이너의 `Environment/Prairie/EastStation/Relay` 아래에 지형과 접시, 수목(`PE_RelayGrove`), 비탈의 작은 풀과 꽃(`PE_RelayBanks`), 길가 풀(`PE_RelayGrasses`)을 나누어 두었다.

[PrairieRelay.blend](PrairieRelay.blend)는 언덕을 원점으로 두고 [위성 접시 원본](../VillageSatellite/VillageSatellite.blend)의 `Antenna mesh` 컬렉션을 상대 경로로 연결한다. 언덕만 수정할 때는 `SM_Prairie_RelayHill`만 [FBX](SM_Prairie_RelayHill.fbx)로 내보낸다. UE에서 `/Game/Environment/PrairieVillage/Relay/SM_Prairie_RelayHill`을 다시 가져올 때 선형 정점 색과 노멀을 유지하고 `M_VillageSpiralHill` 재질과 `Use Complex Collision As Simple`을 확인한다. 경사를 바꾸면 식생의 높이와 기울기, 두 담장 사이의 통행 폭과 열차 회전 구간의 간격도 다시 확인한다.

`PE_RelayDish`의 첫 번째 슬롯에만 `M_Prairie_RelayDish`를 지정했다. 정상 가까이에서 카메라가 안테나 안으로 들어가면 옥상 난간 위의 접시와 지지대가 걷힌다. 하부에는 공용 `MF_PlantedTreeHeightReveal`을 사용해 캐릭터와 커서 주변의 시야를 확보한다. 원경과 지도에서는 접시 전체가 보인다. 받침대 원점을 옮기거나 크기를 바꿀 때는 재질의 높이 기준(384.5cm)도 확인한다.

멀리서 나선형 길 끝까지 한 번에 길을 찾을 수 있게 이 맵의 `Village_Region2_Recast`에서 `Heuristic Scale`을 1.47로 조정했다. 경로를 바꾸면 마을 시작점과 서쪽 터널에서 정상까지 길이 이어지는지, 공구 상자와 승강기 앞까지 기존 동선이 유지되는지 확인한다.

## 서쪽 첫차식당과 마을의 조각상

[주간 전후 비교와 플레이 화면](../../../../../tuna-artifact/PrairieVillage/Progress/2026-12-16/Landmarks/index.html)에서 각 위치를 볼 수 있다. 아웃라이너에서 `PN_`으로 검색하면 새로 배치한 24개 액터를 찾을 수 있다.

| 위치 | 기준 액터 | 특징 |
| --- | --- | --- |
| 서쪽 터널 출구 | `PN_FTSignFrame` | 열차와 애플파이를 그린 광고판이 주유소 방향을 가리킨다. |
| 서쪽 역과 터널 사이 | `PN_FTCanopy`, `PN_FTDiner` | 주유기 두 대, 관리실과 식당, 야외 좌석, 사과 상자를 실은 픽업트럭이 한 마당을 공유한다. 주유와 주문 기능은 없다. |
| 동쪽 역 진입로 | `PN_LMStationCat` | 여행 가방 옆에서 등불을 들고 있는 역장 고양이 동상 |
| 북쪽 수로 목교 서편 | `PN_LMSpringHeron` | 왜가리 석상. `PN_LMSpringFlow`가 부리부터 수면까지 물줄기와 파문을 그린다. 두 액터의 위치와 회전을 함께 바꾼다. |
| 과수원 입구 | `PN_LMHarvestApple` | 돌로 깎은 두 손에 올린 붉은 화강암 사과 |
| 남서 목장 입구 | `PN_LMLonghorn` | 넓은 바위 받침에 선 청동 황소 |

식당 본체와 지붕, 외장, 간판, 차양, 관리실은 같은 원점을 쓴다. 이동할 때는 아웃라이너에서 `Environment/Prairie/FirstTrain` 아래의 관련 액터를 함께 선택한다. `FirstTrain.blend`에서 주유기와 계기판, 테이블은 두 오브젝트가 같은 메시 데이터를 공유한다. 두 파일 모두 오브젝트의 `ActorLabel`, `WorldPositionUE`, `WorldYawUE`에 배치값을 기록했다. `UE_CollisionBoxes`는 메시 로컬 좌표의 각 축 최솟값과 최댓값을 X, Y, Z 순서로 담는다.

색은 코너 속성 `Paint`에, 틈새 음영은 `Occlusion`에, 재질 구분은 `SurfaceID`에 저장했다. UE에서는 음영을 입힌 색과 재질 구분값을 버텍스 RGB와 알파로 읽는다. `UV0`은 간판과 주유기 계기판의 그림, 판재의 방향과 물줄기의 흐름을 지정한다. Blender에서 바탕색과 그림을 확인할 수 있고, 석재의 결, 금속 녹청, 벗겨진 페인트와 흐르는 물은 UE 재질에서 표현한다.

- `M_Prairie_Castwork`와 `M_Prairie_Coachwork`는 [CastAndClad](Paint/T_Prairie_CastAndClad.png)의 석회암, 녹청, 화강암, 판재를 공유한다. 기존 침식 무늬와 조합해 지면 가까이에 흙때를 더한다.
- `M_Prairie_Waymark`는 [FirstTrain](Paint/T_Prairie_FirstTrain.png)과 [WaysideSigns](Paint/T_Prairie_WaysideSigns.png)를 사용한다. 그림의 외곽은 원본 알파로 자르고 캐릭터 앞을 가리는 부분은 기존 마을과 같이 비운다.
- `T_Prairie_Byways`와 `T_Prairie_Impressions`에는 진입로, 바퀴 자국과 받침 주변의 접지 음영이 들어 있다. 시설을 옮길 경우 이 두 지면 마스크와 주변 식재도 확인한다.

## 가로수와 꽃밭

[정자 꽃밭 전후와 플레이 화면](../../../../../tuna-artifact/PrairieVillage/Progress/2026-12-16/Arbour/index.html)에서 원형 산책로 안쪽을 비교할 수 있다. `Environment/Prairie/VillageGreen/Arbour`의 `PC_Arbour_FlowerBeds` 한 곳에서 흙과 꽃을 편집한다. 데이지, 코스모스, 양귀비, 루드베키아, 스토크는 `ParkBeds` 폴더의 종별 인스턴스로 심었다. 정자 계단, 그네와 벤치 앞, 북쪽 벤치로 이어지는 통로를 비워 두었다. 흙과 꽃에는 충돌이 없다.

[ArbourFlowers.blend](ArbourFlowers.blend)의 꽃은 `Greenbelt.blend`와 같은 방식으로 `Wind`를 버텍스 알파에 넣는다. 흙 메시 `PBTilledEarth`에는 대신 점 속성 `BedDistance`를 알파에 넣는다. 0.5가 화단 경계이고 값이 클수록 안쪽이다. `M_Prairie_ParkLoam`은 이 값과 기존 흙길에 쓰는 `T_Prairie_Erosion`의 여러 크기 노이즈를 섞어서 흙 가장자리를 불규칙하게 만든다.

[마을의 잔디와 지붕 색 비교, 낮 플레이 화면](../../../../../tuna-artifact/PrairieVillage/Progress/2026-12-15/Bloom/index.html)에서 배치를 확인할 수 있다. 아웃라이너의 `Environment/Prairie/Greenbelt` 아래에서 가로수와 경계석은 `Greenbelt_Avenue`에, 나머지 식생은 구역별 액터 8개에 모았다.

- **가로수 경계석** — `Curbs/SM_Prairie_CurbTreeRound`는 16개 돌과 흙, 뿌리, 잔잎이 한 메시다. 기본 바깥지름은 약 211cm다. 피벗을 나무 밑동의 XY와 지면 높이에 맞추고, 돌이 담장이나 길 안으로 들어가지 않도록 XY를 같은 비율로 조절한다. 도로변의 기존 나무 36그루와 새 가로수 9그루에 같은 메시를 사용했다. 기존 나무를 옮기면 경계석도 같이 옮긴다. 과수원과 마을 바깥의 나무에는 두르지 않는다.
- **식생** — `Meadow`의 꽃 7종, `Shrubs`의 덤불 6종, `Herbs`의 낮은 풀 6종은 충돌 없는 인스턴스다. 꽃밭을 옮길 때는 묻히는 꽃이 없도록 주변 잔디 높이도 조절한다. `Greenbelt.blend`의 `Paint`와 `Occlusion`을 합쳐 UE 버텍스 색의 RGB로, 포인트 속성 `Wind`를 알파로 사용한다. `M_Prairie_Botany`의 `Breeze`로 줄기 끝의 흔들림을 조절한다.
- **잔디색** — [T_Prairie_Greenbelt](Paint/T_Prairie_Greenbelt.png)는 월드 원점을 중심으로 215.04m를 덮는다. U는 +Y, V는 −X이고 텍셀당 21cm다. R은 서늘한 녹색, G는 햇볕에 익은 풀색, B는 뿌리와 덤불 아래의 국소적인 어둠이다. 바깥 경계는 검정으로 유지한다. sRGB를 끄고 Masks 압축과 Clamp 주소 모드를 쓴다. `M_Prairie_Pasture`의 지면과 `M_Prairie_Orchard`의 풀잎은 각각 `SpringColour`로 색 변화를 조절한다.
- **지붕** — `M_Prairie_Rooms`의 `RoofColour`를 1에서 0으로 낮추면 원래의 낡은 지붕색으로 돌아간다. 지붕에 남은 붉은 칠과 녹청색, 청회색을 살리면서 녹과 이끼, 벗겨진 부분에는 색이 약하게 들어간다.

## 담장과 이동 경로

`Environment/Prairie/Boundaries`의 `Boundary_*` 액터 9개에 메시 종류별 인스턴스가 있다. 대지 경계에는 목책 225칸과 돌담 87칸, 기둥 390개를 사용했다. `StonewoldDoor` 12개는 닫힌 문이다. `PDGardenGate` 5개는 옆으로 열어 놓은 문짝으로, 비워 둔 입구로 통과한다. 두 종류 모두 고정되어 있다.

담을 옮길 때는 기둥과 패널의 박스 충돌이 이어지는지 확인한다. 담과 문짝은 `BlockAll`, `Can Character Step Up On = No`, `Walkable Slope Behavior = Unwalkable`로 설정했다. 마지막 설정이 빠지면 캐릭터가 점프하다가 모서리에 착지해 반대편으로 넘어갈 수 있다. `WF*` 꽃과 덩굴 173개는 비충돌이다. 내비게이션을 다시 빌드한 뒤 실내 입구, 텃밭 입구, 우물과 수로 사이가 연결되는지 확인한다.

토끼 기지는 기존 `GrainBelt_MillCurve`와 `GrainBelt_StationReach` 두 밭을 사용한다. 보스 구역 북문과 남문, 두 기지의 출입구와 선로 건널목은 열어 두었다. 서쪽 터널의 무너진 계단은 기존처럼 위에서 내려오는 일방통행이다.

## 2026년 12월 14일 평면도

역세권, 텃밭, 양쪽 암반을 배치하기 전에 한 번 촬영한 기록이다. 이후 편집 내용은 포함되지 않는다.

[지도 뷰어](../../../../../tuna-artifact/PrairieVillage/Maps/2026-12-14/index.html)에서 휠로 확대하고 드래그로 이동한다. 언릿과 베이스 컬러를 전환해도 확대 위치가 유지된다. 화면 위가 북쪽(+X), 오른쪽이 동쪽(+Y)이다. 하단에 커서 아래의 월드 좌표를 cm로 표시한다.

| 범위 | 중심 X, Y (cm) | 언릿 | 베이스 컬러 |
| --- | --- | --- | --- |
| 전체 300×300m | 0, 0 | [6,144×6,144](../../../../../tuna-artifact/PrairieVillage/Maps/2026-12-14/Village_Unlit.png) | [6,144×6,144](../../../../../tuna-artifact/PrairieVillage/Maps/2026-12-14/Village_BaseColor.png) |
| 중심부 202×202m | −260, −115 | [4,096×4,096](../../../../../tuna-artifact/PrairieVillage/Maps/2026-12-14/Town_Unlit.png) | [4,096×4,096](../../../../../tuna-artifact/PrairieVillage/Maps/2026-12-14/Town_BaseColor.png) |

저장된 레벨을 열어 고도 3,950cm에서 임시 `SceneCapture2D`로 수직 직교 촬영했다. 기존 지도 액터와 게임 지도 데이터는 사용하지 않았다. 언릿은 조명, 그림자, 안개, 색 보정과 후처리를 끈 화면으로 반투명 수면도 보인다. 베이스 컬러는 `SCS_BaseColor`로 읽은 재질의 RGB다. 반투명 수면 아래의 수로 바닥이 드러난다.

## 동쪽 역세권

건물과 시설은 `/Game/Environment/PrairieVillage/StationKit` 안의 블루프린트 11개로 보관했다. 이 중 10개를 `Environment/Prairie/EastStation`에 배치하고 연결 샛길과 식재를 마을에 저장했다. [역세권 배치 전후](../../../../../tuna-artifact/PrairieVillage/Progress/2026-12-14/index.html#station)와 [건물 안에서 본 모습](../../../../../tuna-artifact/PrairieVillage/Progress/2026-12-14/index.html#21)을 비교할 수 있다.

아래는 레벨에 저장한 월드 좌표다. 단위는 cm이며 공통 Z는 149.6546이다. 각 건물의 정면은 로컬 −X 방향이다.

| 블루프린트 | 구성 | X | Y | Yaw (도) |
| --- | --- | ---: | ---: | ---: |
| `BP_Prairie_StationOffice` | 2층 역무소 · 붉은 벽돌과 화강암 계단, 쌍화분 | 3000 | 9170 | 58 |
| `BP_Prairie_TelegraphPost` | 2층 우편전신국 · 붉은 우체통, 줄무늬 차양과 화단 | −1410 | 6570 | −121 |
| `BP_Prairie_GrainCooperative` | 2층 곡물 협동조합 · 목조 박공과 밀 이삭 문장 | 1620 | 5500 | −129 |
| `BP_Prairie_SavingsBank` | 3층 은행 · 밝은 석재 외장, 문양을 넣은 어두운 화강암과 조경수 | 3100 | 10708 | 47 |
| `BP_Prairie_FreightOffice` | 3층 화물 사무소 · 도르래와 적재문, 벽돌 계단 | 4490 | 7505 | 46 |
| `BP_Prairie_RailwayClockHouse` | 3층 철도 시계탑 · 어두운 청록색 외장, 화강암과 꽃상자 | 4625 | 10310 | 0 |
| `BP_Prairie_GrainMill` | 제분소 · 사일로, 흙마당과 운반 수레 자국 | 6990 | 9235 | 0 |
| `BP_Prairie_BoilerWorks` | 보일러 공장 · 벽돌 굴뚝, 콘크리트 마당과 배수로 | 7000 | 11310 | 0 |
| `BP_Prairie_Switchyard` | 변전소 · 변압기, 애자, 철탑과 가공선 인출부 | 5232 | 11582 | 81.5 |
| `BP_Prairie_TransmissionExtension` | 변전소에서 이어지는 전선과 두 번째 철탑 | 5676.2334 | 11760.2966 | 81.5 |

업무건물의 1층은 출입할 수 있다. 로비와 문턱의 `VillageInterior` 볼륨이 실내 가림을 제어한다. 문 폭은 174cm다. 외관용 2층과 3층의 조립 높이는 각각 로컬 Z 344cm, 654cm다. 지붕은 2층 건물에서 654cm, 3층 건물에서 964cm에 놓는다. 입구와 조경, 로비, 상층과 지붕을 개별 컴포넌트로 바꿀 수 있다.

세 시설은 각자 담과 철망, 열린 대문을 갖고 마당까지 들어갈 수 있다. 공장 내부와 전력 동작은 구현 범위에서 제외했다. 송전선을 연장하려면 변전소 기준 로컬 (242, −413, 0)에 `BP_Prairie_TransmissionExtension`을 같은 회전으로 놓는다. 다음 철탑까지의 거리는 로컬 −Y 방향 29.2m다. 독립 배치할 때는 양 끝의 철탑이 모두 들어 있는 `BP_Prairie_TransmissionSpan`을 쓴다.

[StationDistrict.blend](StationDistrict.blend)의 `01 | Station district`는 조립한 건물과 설비, `02 | Modules`는 개별 메시 100개, `03 | East station layout`은 위 표와 같은 간격과 각도의 배치안이다. 셋째 장면은 첫 장면의 컬렉션을 참조하고 원점을 UE의 (1600, 9020, 149.6546)에 맞췄다. 각 컬렉션의 기준점과 배치 인스턴스에 있는 `Preview_UE_XYZYaw`에서 UE 월드 좌표와 회전을 읽을 수 있다.

## 텃밭과 이동 경로

아웃라이너의 `Environment/Prairie/KitchenPlots`에서 구역별로 편집한다. 아래 좌표는 밭 중앙이며 단위는 cm다. 각 밭은 울타리 한 곳에만 폭 164cm 또는 182cm의 입구를 뒀다. 울타리와 포도 시렁은 캐릭터의 이동을 막는다. 낮은 작물과 밭고랑, 농기구는 통과할 수 있다. 작물은 위치를 구별하기 위한 배경 소품이다. 순무의 수확 흔적도 고정된 배치다.

| 구역 | 아웃라이너 폴더 | X | Y | 지형지물 |
| --- | --- | ---: | ---: | --- |
| 남서쪽 주택가 | `Pumpkin` | −4825 | −4285 | 갈래진 주황색 호박과 넝쿨 |
| 서쪽 철길 옆 | `Sunflower` | 3330 | −5555 | 높이가 다른 해바라기 여섯 줄 |
| 서쪽 과수원 아래 | `RedCabbage` | −2175 | −2930 | 보라색 양배추와 흰 잎맥 |
| 우물과 공원 사이 | `Turnip` | −1055 | −1450 | 흙 위에 드러난 순무, 뽑아 놓은 뿌리와 빈 구덩이 |
| 동쪽 빨래터 부근 | `Chili` | −94 | 3290 | 긴 붉은 고추 두 줄 |
| 동쪽 상점가 옆 | `Eggplant` | 2600 | 4480 | 크게 늘어진 보라색 가지 네 줄 |
| 북쪽 화물 적재장 옆 | `Grape` | 5610 | 915 | 양쪽 시렁에서 내려오는 포도송이 |
| 남쪽 주택 뒤 | `Watermelon` | −5680 | 2988 | 줄무늬 수박과 낮은 덩굴 |

울타리 구간을 바꾸면 `CroftRail`과 `CroftPost`의 충돌을 유지하고 내비게이션을 다시 빌드한다. 입구에서 밭 안으로 들어갔다가 같은 곳으로 나오는지, 반대편 길로 갈 때 울타리 바깥을 도는지 확인한다. 밭을 옮길 때는 `T_Prairie_Byways`의 R과 G에 그린 흙길과 마당, 레벨의 풀 인스턴스도 함께 조정한다.

## 동서 외곽의 사암층

[WeatheredRim.blend](WeatheredRim.blend)에 동서 외곽의 암반 56개를 레벨 배치대로 모았다. 높이와 방향이 다른 능선과 수직 균열, 비스듬하게 무너진 면, 골짜기 아래 쌓인 바위를 구역별로 다르게 조형했다. 개별 메시의 `Prairie actor`가 레벨의 기존 액터 이름이다. UE의 `WeatheredRim/SM_Prairie_Weathered*`로 다시 가져올 때는 위치·회전·스케일을 메시 자체에 굽지 않는다. `Use Complex Collision As Simple`, `Unwalkable`과 발판 오르기 금지를 유지한다.

큰 암벽에는 `M_Prairie_Mesa`를 쓰고 산기슭의 기존 `VillageSideRidge_` 바위는 `M_Prairie_Talus`로 주변 사암의 색에 맞췄다. 서쪽 터널 입구는 원래 재질을 유지한다. 잡목 원본은 [Rimrock.blend](Rimrock.blend)에 있다. 바위턱을 옮길 때는 `PR_WestScrub_`과 `PR_EastScrub_`의 접지, 선로 곡선과 에탄올 시설 옆 통로, 서쪽 터널과 동쪽 탈출구를 확인한다.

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

UE 자산은 `/Game/Environment/PrairieVillage`에 있다. 아래 파일에서 모델 오브젝트는 같은 이름의 스태틱 메시와 대응한다. `WeatheredRim`, `SeaviewHeights`, `SeaviewVillas`는 Blender 5.2로 작업했다. 세 파일은 오브젝트 로컬 좌표로 하나씩 내보낸다. FBX 축은 −Y 전방과 Z 위쪽, 스케일은 `FBX All`, 색상은 `Linear`로 지정하고 `Paint`의 알파와 커스텀 노멀을 보존한다.

| 파일 | 모델 수 | 구성 |
| --- | ---: | --- |
| [Street.blend](Street.blend) | 7 | 상점, 주택, 창고 |
| [Landmarks.blend](Landmarks.blend) | 6 | 국밥집, 등대, 사일로 등 |
| [TownProps.blend](TownProps.blend) | 37 | 상점 진열대, 가구, 가로 시설물, 울타리 |
| [Groves.blend](Groves.blend) | 6 | 가로수 세 종류와 낮은 식재 세 종류 |
| [Greenbelt.blend](Greenbelt.blend) | 20 | 가로수용 원형 경계석, 들꽃 7종, 덤불 6종, 낮은 풀 6종 |
| [ArbourFlowers.blend](ArbourFlowers.blend) | 6 | 정자 꽃밭의 꽃 다섯 종류와 산책로에 맞춘 흙 |
| [Countryside.blend](Countryside.blend) | 30 | 수목, 농작물, 바위, 야외 소품 |
| [Farm.blend](Farm.blend) | 20 | 농가, 풍차, 부속 건물과 부재 |
| [Rail.blend](Rail.blend) | 6 | 기관차, 객차, 연결부, 승강장 칸막이와 문 |
| [Works.blend](Works.blend) | 55 | 승강장, 선로, 다리, 절벽, 동굴과 설비 |
| [Salvage.blend](Salvage.blend) | 30 | 해안 구조물, 잔해, 수거장 소품 |
| [Waterfront.blend](Waterfront.blend) | 52 | 수로와 다리, 수변 식생, 세탁 소품, 주택 헛간과 목장 입구 |
| [TownGreen.blend](TownGreen.blend) | 43 | 공원, 목장, 과수원, 텃밭, 낮은 관목과 자연석 길 |
| [HighStreet.blend](HighStreet.blend) | 19 | 상가와 주택 외장, 종탑, 소방 수레와 차고, 가구, 노점 |
| [Construction.blend](Construction.blend) | 47 | 자재, 무너진 벽과 바닥 모듈, 폐가별 가구, 화물 적재장 |
| [StationDistrict.blend](StationDistrict.blend) | 100 | 역세권 업무건물, 입구와 조경, 제분소, 보일러 공장, 철망 담장과 송전 설비 |
| [KitchenPlots.blend](KitchenPlots.blend) | 30 | 작물 여덟 종류와 수확 흔적, 울타리, 밭고랑과 농기구 |
| [Rimrock.blend](Rimrock.blend) | 10 | 이전 외곽 암반과 현재 사용하는 마른 잡목 |
| [WeatheredRim.blend](WeatheredRim.blend) | 56 | 동서 외곽의 사암 절벽과 산기슭 |
| [SeaviewHeights.blend](SeaviewHeights.blend) | 8 | 해변 언덕, 계단, 담장, 정자, 조경과 분수 |
| [SeaviewVillas.blend](SeaviewVillas.blend) | 20 | 본관과 주택 세 채의 외벽, 외장, 실내, 2층과 계단 충돌 |
| [WestPass.blend](WestPass.blend) | 11 | 서쪽 터널 입구, 암벽과 잔돌 |
| [Corsairs.blend](Corsairs.blend) | 24 | 난파선 주점, 해적 야영지와 건어물 |
| [Coastguard.blend](Coastguard.blend) | 31 | 해병 망루, 숙소, 보급시설과 부두 장비 |
| [Tides.blend](Tides.blend) | 14 | 두 선박의 선체, 돛대와 물거품, 얕은 바다의 암초 |
| [Warren.blend](Warren.blend) | 30 | 토끼 지휘소와 정비소, 기지 부속물, 보스 구역 출입구 장식 |
| [Patina.blend](Patina.blend) | 82 | 마을 건물 외장과 실내 장식, 우물과 길가의 사용 흔적 |
| [GardenWalls.blend](GardenWalls.blend) | 22 | 목책과 기둥, 석재 담장, 문짝, 담장 옆 식재 |
| [WaysideMonuments.blend](WaysideMonuments.blend) | 5 | 역장 고양이, 왜가리와 물줄기, 화강암 사과, 황소 |
| [FirstTrain.blend](FirstTrain.blend) | 16 | 광고판과 그림, 주유소, 첫차식당, 옥외 간판과 좌석, 픽업트럭 |

Blender 파일은 센티미터 단위다. 각 오브젝트를 한눈에 볼 수 있게 벌려 두었으므로 개별 메시를 내보낼 때는 오브젝트 원점을 기준으로 삼는다. UE와 Blender 사이에서 Y축 방향이 반대다. 모델의 면 색은 코너별 색상 속성 `Paint`에 저장했고, 식생의 흔들림에 쓸 높이 가중치는 `HeightWeight`에 분리했다. UE에서는 버텍스 색의 RGB와 알파를 각각 사용한다. 충돌 도형과 상호작용 영역은 UE에서 관리한다.

## 외장과 지면 편집

- 위 표의 `WestPass`부터 `GardenWalls`까지는 코너 속성 `Paint`에 원래 색을, `Occlusion`에 주변 표면이 가린 정도를 저장했다. UE 메시의 버텍스 색에는 두 값을 합성했다. 높은 진영 건물의 `M_Prairie_Shelter`는 캐릭터가 가려지는 부분을 비운다.
- 주택과 상점 30동에 `ExteriorPatina`와 `InteriorPatina`를 한 쌍씩 추가했다. 건물 외장을 교체할 때는 두 컴포넌트의 피벗과 실내 가림, 문턱과 가구 위치를 함께 확인한다.
- [T_Prairie_Impressions](Paint/T_Prairie_Impressions.png)는 월드 원점 중심으로 327.68m를 덮는다. U는 +Y, V는 −X이고 한 텍셀은 8cm다. R은 지면과 구조물의 접점, G는 밟힌 땅, B는 바퀴와 끌린 흔적이다. 물 위에서는 B로 선체·암초 주변 거품의 위치를 잡는다. 건물이나 큰 담장을 옮길 때는 이 마스크도 확인한다.
- [T_Prairie_Ring](Paint/T_Prairie_Ring.png)은 보스 구역 바닥의 토끼 문양과 마모를, [T_Prairie_Cinder](Paint/T_Prairie_Cinder.png)는 선로 쇄석의 밝기와 돌별 편차를 제어한다. [T_Prairie_ShoreLift](Paint/T_Prairie_ShoreLift.png)는 모래와 지형의 삼각형이 서로 다르게 나뉜 곳만 국소적으로 보정한다. 해안 재질은 `VillageCoast_Strand*`의 첫 번째 슬롯에서 `M_Prairie_Littoral`로 교체했다.
- 건물은 `M_Prairie_Rooms`, 농가와 역 등 외부 구조물은 `M_Prairie_Siding`에서 햇빛에 바랜 칠과 빗물 자국, 벗겨진 부분을 표현한다. `Weathering`으로 전체 강도, `SoilStain`으로 하단의 흙 얼룩, `SmallElementWear`로 작은 부재의 마모를 조절한다. 실내 진입 시 벽과 지붕 가림은 건물 블루프린트와 `M_Prairie_Rooms`에서 처리한다.
- 잔디 메시 `SM_Prairie_VillageLawnGrass`는 [Countryside.blend](Countryside.blend)에 있다. `M_Prairie_Orchard`에서 밑동과 잎 끝의 색을 조절한다. 기존 `VillageGrass_*` 네 구역에 더해 아웃라이너의 `Environment/Prairie/Groves` 아래 `Prairie_Grass_*` 네 구역에서 빈터와 길가의 풀을 편집할 수 있다.
- 방파제 다섯 구간과 등대 하부는 레벨의 재질 슬롯에서 `M_Prairie_Saltwood`를 사용한다. `Weathering`으로 나뭇결의 갈라짐과 마모를, `SeaSpray`로 소금 자국과 물때를 조절한다.
- 우물 광장의 `M_Prairie_WellStone`은 [T_Prairie_Tessera](Paint/T_Prairie_Tessera.png)의 R 채널로 타일 모서리까지의 거리, G로 타일별 편차, B로 균열을 읽는다. 로컬 XY 기준 13.76m 정사각형에 맞춰 만들었다. `GroutSoil`로 줄눈과 가장자리의 흙을 조절한다.

## 흙길의 얼룩 마스크

새 샛길과 마당에는 [T_Prairie_Byways](Paint/T_Prairie_Byways.png)를 쓴다. 2,048×2,048 텍셀로 256m 정사각형을 덮고, 중심이 월드 원점이며 U 방향이 +Y, V 방향이 −X다. R은 보행 흔적, G는 다져진 공터와 마당이다. B는 큰길 안쪽에서 바퀴 홈의 깊이, 길 바깥에서는 건물 밑과 공터의 명암이다. `M_Prairie_Lane`은 홈 양쪽의 높이 차로 법선을 계산한다. `RutRelief`로 굴곡 강도를 조절할 수 있다. 바퀴 자국은 지면 재질에서만 표현하므로 차량과 캐릭터의 지면 충돌에는 영향을 주지 않는다.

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

## 빨랫줄과 건조대

주택 마당 세 곳, 과수원과 텃밭, 수로 빨래터, 해변에서 천이 바람을 따라 흔들린다. 텃밭의 `PC_KitchenGarden_MeadowClothesline`과 `PC_KitchenGarden_CheckeredLine`을 함께 보면 천마다 밑단이 따라오는 시점이 조금씩 다르다.

- `M_Prairie_Linen`은 물가와 텃밭의 빨랫줄에 쓴다. `M_Prairie_LinenYard`는 가로축이 다른 주택용이며 `M_Prairie_LinenShore`는 해변용이다. `BreezeStrength`는 회전량, `BreezeRate`는 속도를 조절한다. 접이식 수건걸이는 `MI_Prairie_LinenRack`에서 강도를 0.31로 줄였다.
- 메시 로컬 좌표에서 집게 두 개 또는 가로대를 잇는 축을 기준으로 천을 회전시킨다. 줄, 집게, 기둥과 고정된 천 윗단은 움직이지 않는다. 천 길이와 폭을 따라 회전 시점에 차이를 두며 오브젝트의 방향에 맞춰 변위를 월드 좌표로 바꾼다.
- 빨래 컴포넌트 10개는 `Visible in Ray Tracing`을 껐다. 그늘에서 원래 위치의 천이 움직인 천 위에 검은 얼룩을 만드는 현상을 방지한다. 일반 화면과 그림자 맵에는 보이며 하드웨어 레이 트레이싱 전용 반사에서는 빠진다.
- UE 메시의 UV0은 기존 표면 좌표다. UV1에는 축에서 아래로 떨어진 거리와 옆으로 휜 거리를 cm로, UV2에는 축의 기울기와 천 번호에 폭 방향 좌표를 더한 값을 넣었다. 고정점은 모두 0이다. 이 두 채널은 UE 메시에서 추가했으므로 Blender 원본으로 메시를 교체할 때 보존해야 한다. 충돌은 기존 고정 형상을 유지한다.

## 나뭇잎

[Groves.blend](Groves.blend)의 가로수 3종과 [Countryside.blend](Countryside.blend)의 벚나무 및 잎 묶음 3종은 [T_Prairie_LeafSpray.png](Paint/T_Prairie_LeafSpray.png)를 공유한다. 잎 묶음을 수관의 곡면에 따라 기울여 배치했다. `FaceUV`에서 잎의 U 범위는 8~9이고 UE 재질에서 8을 빼고 읽는다. Blender에서는 반복 샘플링을 쓴다. 이 텍스처는 sRGB를 켜고 원본 알파를 사용한다. UE에서 최대 크기는 512이고 마스크 임계값은 0.38이다. `M_Prairie_Canopy`에서는 기존 캐릭터·커서 가림 마스크와 잎 알파를 곱한다.

<details>
<summary>내장 이미지 생성 도구에 사용한 잎 텍스처 프롬프트</summary>

Square RGBA foliage card for a painterly daytime village game. One dense organic spray of 16–22 overlapping connected broadleaf leaves, seen straight on. A loose rounded asymmetric silhouette with individual pointed leaf tips projecting on all sides, tiny gaps and a dense opaque center. Each distinct curved leaf has a narrow bright yellow-green sunlit rim and a darker moss-green base. Clean broad gouache shapes, subtle simple midribs, fresh olive and meadow greens. Fill 94% of the square, fully in frame. Native transparent background. No visible stems, outline around the group, white halo, cast shadow, glow, text or border.

</details>
