# 게임 시각과 침실 괘종시계

## 플레이

기지 침대 오른쪽에 세워 둔 괘종시계에 가까이 가서 상호작용한다. 왼쪽 시계판의 바늘은 선택한 시각을 가리킨다. 그 아래에 현재 시각이 표시된다. 오른쪽에서 원하는 시각과 대기 시간을 확인하고 **기다리기**를 누른다.

- 슬라이더와 좌우 버튼은 15분 단위로 움직인다. 키보드 좌우 또는 A·D, 게임패드 좌우도 같다. 위아래 또는 W·S, 게임패드 위아래는 한 시간씩 움직인다.
- 아침은 오전 8시, 한낮은 정오, 노을은 오후 6시, 밤은 오후 10시를 선택한다.
- 현재보다 이른 시각은 다음 날로 표시한다. 같은 분을 고르면 확정할 수 없다.
- Enter 또는 게임패드 아래쪽 버튼으로 확정한다. 취소, Esc 또는 게임패드 오른쪽 버튼으로 변경 없이 닫는다.
- 기본 속도는 플레이 5분에 게임 1시간이다. 월드 일시정지와 맵 로딩 중에는 시각이 진행되지 않는다. 수동 대기는 환경 시각만 바꾼다. 저장 규칙은 [저장 문서](save_persistence.md)를 참조한다.

## 편집

| 애셋 | 수정할 내용 |
| --- | --- |
| `/Game/Core/BP_DaylightCycle` | 클래스 기본값의 `SecondsPerGameHour`, `Keyframes` 배열 |
| `/Game/Interaction/BP_GrandfatherClock` | 몸체·시침·분침·추 메시와 열릴 위젯 클래스 |
| `/Game/Maps/BunkerMap` | `Bedroom Grandfather Clock` 위치와 방향 |
| `/Game/UI/Clock/WBP_FloorClock_GPT63Astra` | 디자이너의 배경·시계판·바늘·슬라이더·버튼·문구 배치 |
| `/Game/UI/Clock/T_MoonlitLakeDial` | 시계판 원화 |
| `Content/Data/UITextStrings.csv` | `ui.interaction.floor_clock`, `ui.floor_clock.*`, `ui.common.cancel` |

야외 맵에서 PIE를 시작하고 아웃라이너에 생성된 `BP_DaylightCycle`을 선택한다. `Preview Time`을 켠 뒤 `Preview Hour`를 움직이면 현재 게임 시각을 덮어쓰지 않고 조명을 비교할 수 있다. 미리보기를 끄면 원래 게임 시각에서 다시 진행한다.

키프레임의 광량과 색은 맵에 저장된 정오 설정에 곱한다. `Elevation`은 원본 태양 고도 배율, `AzimuthOffset`은 원본 방위각에 더할 각도다. `ShadowGain`, `MidtoneGain`, `HighlightGain`은 그림자·중간톤·밝은 영역의 선형 RGB 배율이다. 시각이 겹치지 않게 키를 두면 마지막 키부터 다음 날 첫 키까지 부드럽게 연결된다.

본편 숲, 와일드우드, 마을, 평원과 데모 야외 맵이 적용 대상이다. 맵별 방향광과 보조광, 스카이라이트, 높이 안개를 사용하고 숲과 마을의 색보정 LUT 및 해안 노출 볼륨을 유지한다. 기지와 개미 동굴에서는 시각만 흐르며 실내 조명을 유지한다. 타이틀과 트레일러 전용 모드에는 적용하지 않는다.
