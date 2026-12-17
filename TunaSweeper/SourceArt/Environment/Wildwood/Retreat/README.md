# 와일드우드 별장 부지

UE 5.8에서 `/Game/Maps/WildwoodRetreat`를 연다. 플레이 시작점은 동쪽의 `Arrival_FromWildwood`다. 이 길은 와일드우드 서쪽 오솔길에서 이어지는 설정이며, 레벨 간 이동이나 건축·경작·낚시 기능은 포함하지 않는다.

## 부지 편집

북쪽은 +X, 동쪽은 +Y다. 중앙 랜드스케이프의 크기는 100 × 100m다. 와일드우드 중앙 지형의 가로와 세로를 각각 절반으로 잡았다. 외곽 `Retreat/Distance`의 숲과 언덕은 플레이 경계 너머의 배경이다.

| 위치 | UE 월드 좌표 (cm) | 편집 대상 |
| --- | --- | --- |
| 초기 공터 약 16 × 16m | X −500~1100, Y −1800~−200, Z 0 | 중심 X 300, Y −1000 |
| 최대 편집 범위 약 1,995㎡ | 지면을 따라 이어지는 단일 폐곡선 | `Retreat/Editable/Retreat_Grounds`의 `Outline` |
| 목교 중심 | X −500, Y 2300, Z 0 | `Retreat/Crossing/CedarFootbridge` |
| 낚시 데크 중심 | X −2700, Y 690, Z 0 | `Retreat/Fishing/AnglingDeck` |
| 기본 텃밭 약 4 × 4m | X −2400, Y −1200, Z 0 | 두 이랑과 주변 잡초밭, 서쪽 과수원은 고정 배경 |

북쪽과 서쪽은 암벽 아래로, 동쪽과 남쪽은 개울과 연못 가장자리로 경계가 이어진다. 공터에서 남쪽 텃밭까지 같은 영역에 속한다. `ARetreatBoundary::ContainsPoint`가 액터 원점의 월드 XY로 판정한다. 곡선은 에디터에서 수정할 수 있고 플레이 중에는 숨겨진다.

절벽 위 숲은 랜드스케이프를 높여 만들었다. 북쪽 X 2400, Y −1000과 서쪽 X 500, Y −3400 지점의 지면은 각각 Z 299.44cm, 298.94cm다. 전망대로 이어지는 동쪽 숲길 쪽에서 경사가 완만해진다.

`/Game/Environment/Wildwood/Retreat/Editable` 아래의 `BP_FellableTree`, `BP_WeedPatch`, `BP_GardenBed`, `BP_PathSegment`가 각각 나무, 잡초, 이랑, 오솔길을 담당한다. 액터별로 고유한 `PersistentId`를 부여한다. 같은 오브젝트를 옮기거나 메시를 교체할 때 ID를 유지한다. 복제본에는 새 ID가 필요하다. [저장 규약](../../../../../Docs/save_persistence.md#wildwood-retreat)에 슬롯별 복구 방식을 기록했다.

집터의 낮은 잔디는 `Retreat/Plot/Retreat_LowGrass`에 따로 모았다. 경계 안의 오솔길은 와일드우드 흙 텍스처를 쓰는 데칼과 자갈로 구성한다. 구간을 걷어내면 아래 잔디가 드러난다. 경계 밖의 길은 랜드스케이프 Dirt 페인트로 유지한다. `MI_Retreat_Meadow`는 와일드우드 지면을 상속하고 기존 숲에 맞춘 물가 마스크의 영향만 껐다.

## 원본과 수면

- [WildwoodRetreat.blend](WildwoodRetreat.blend)에 목교, 데크와 낚싯대, 수면, 물가 포말, 원경 언덕이 있다. Blender에서 X는 동쪽, Y는 북쪽이고 단위는 m다. 오브젝트별 `UE_pivot_cm`은 UE에 배치할 때 쓰는 원점이다. 목교와 데크의 단순 충돌은 숨긴 `Walkable volumes` 컬렉션의 상자 8개와 12개다. 목재와 금속의 색은 `Tint` 정점 속성에 있다.
- 수면 높이는 Z −64cm다. `SM_Retreat_Brook`의 수면 슬롯과 컴포넌트 태그는 `WaterSurface`다. 수면 접촉 판정에 실제 물가 윤곽을 쓰므로 CPU 접근과 수면의 삼각형을 유지한다.
- UE 수면 UV0은 월드 XY를 m로 바꾼 뒤 (72, 48)을 더한 값이고 UV1의 U는 수심(m)이다. [T_Retreat_StreamFlow.exr](T_Retreat_StreamFlow.exr)의 R은 물길을 따라간 거리, G는 횡방향 위치, B는 흐름의 강도다. `MI_Retreat_Stream`에서 와일드우드와 같은 수면 재질의 흐름 텍스처를 교체했다. 포말 메시의 UV0은 물가를 따른 거리와 띠의 가로 비율이며 UV1의 U는 물가 둘레다.
