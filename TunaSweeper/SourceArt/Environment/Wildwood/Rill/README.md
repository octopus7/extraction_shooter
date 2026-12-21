# Wildwood 참나무와 물가 식생

`/Game/MainRaid/RaidForest_Wildwood` 전용 식생이다. 콘텐츠 경로는 `/Game/Environment/Wildwood/Rill`이다.

## 원본과 변환

- Astra63의 `rustgame` (Creek Village 6.3)에서 `src/trees.rs`, `src/trees/`, `src/meadow.rs`가 만드는 가지, 수관, 접힌 잎, 꽃을 정적 메시로 옮겼다. 원본 좌표는 지면에 맞춰 피벗을 옮기고 Y와 Z를 교환한 뒤 미터를 센티미터로 변환했다.
- `T_Rill_Workshop.png`는 원본 `assets/materials/workshop.png`와 같은 파일이다. `M_RillOak`은 왼쪽 위 수피 영역의 색 변화만 사용한다. 원본은 `assets/materials/SOURCES.md`에 제작 경위가 기록되어 있다.
- 정점 RGB는 원본 색상이다. UV0에는 수피 결 또는 잎맥 방향, UV1에는 표면 종류와 흔들림 세기를 저장한다. 나무의 UV2·3에는 원본 가지 움직임을 36회 표본화한 수평 변위의 1·2차 성분, UV4에는 수직 변위의 1차 성분이 들어 있다. 작은 식물의 UV2는 개별 흔들림에 사용한다. 라이트맵 자동 생성을 켜면 이 채널들이 덮일 수 있다.
- 나무 재질의 Shadow Pass Switch는 줄기와 수관 안쪽으로 지면 그림자를 만든다. 겉잎을 여러 겹 투영하면 너무 어두워져서 안쪽 수관에만 UV 기반 투광 패턴을 준다.
- `M_RillOak`과 `M_RillMeadow`에서 잎, 수피, 관목과 물가 초화의 보조색은 0.6배로 기본색에 더한다. 보조색도 햇빛과 주변광의 영향을 받으며 야간에 자체 발광하지 않는다.
- 바람은 UE 머터리얼에서 재생한다. 게임 실행 시 Rust 런타임이나 원본 프로젝트가 필요하지 않다.

## 편집

- `Wildwood/Trees` 아래에서 `RillOak` 태그가 붙은 각 참나무를 선택할 수 있다. 줄기에는 볼록 충돌체 하나가 있고 각 메시에는 LOD가 3개 있다. 잎 색은 `MI_RillOak_*`의 `Spring foliage`, 바람은 `Wind strength`로 조절한다.
- 커서와 플레이어의 가림 해제에 `MF_PlantedTreeHeightReveal`을 사용한다. 나무를 회전하거나 크기 또는 메시를 바꿀 때는 Custom Primitive Data Defaults의 4·5번 값을 액터 경계 중심과 원점의 XY 차이로, 6·7번 값을 월드 기준 XY 반경으로 갱신한다. 단순 이동은 값이 유지된다.
- 물가와 바위 주변의 풀·덤불·꽃은 `Understory_*` 액터 9개에 종류별 HISM으로 묶었다. 바탕 잔디는 `Drift_Grass`, 새로 추가한 작은 풀 무리는 `Drift_WildTuft`에 있다.
