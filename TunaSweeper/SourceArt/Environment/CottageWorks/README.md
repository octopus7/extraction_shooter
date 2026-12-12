# 기지 실내와 관제실

[실제 맵](../../../Content/Maps/BunkerMap.umap) · [언리얼 에셋](../../../Content/Environment/Bunker/CottageWorks/) · [모델 49종](Models/) · [배치 검증](Validation.json) · [촬영 위치와 이미지 해시](GameViews.json)

![지하실 입구, 나선계단, 자판기, 관제 콘솔](Highlights.jpg)

## 기지 화면

UE 5.8.4로 저장된 기지 맵을 열어 2080×1300으로 촬영했다. 촬영 세션에서만 전력 복구 후 조명을 켰다. 게임의 전력 상태와 맵의 조명 설정은 유지했다.

| 구역 | 원본 스크린샷 |
| --- | --- |
| 기지 | [전경](Previews/CW_Overview.png) · [자동문 닫힘](Previews/CW_Doors.png) · [열림](Previews/CW_DoorOpen.png) · [응접실에서 본 자동문](Previews/CW_DoorRoom.png) |
| 지하실과 출격구 | [지하실 입구](Previews/CW_Hatch.png) · [출격구 사다리](Previews/CW_Exit.png) · [의자 리프트](Previews/CW_Chair.png) |
| 관제실 | [나선계단](Previews/CW_Spiral.png) · [관제실 전경](Previews/CW_Control.png) · [레이더 콘솔](Previews/CW_Radar.png) |
| 상호작용 소품 | [자판기](Previews/CW_Vending.png) · [보상 보관함](Previews/CW_Locker.png) · [세탁실 배관](Previews/CW_Laundry.png) |
| 생활 공간 | [작업실](Previews/CW_Study.png) · [응접실](Previews/CW_Lounge.png) · [침실](Previews/CW_Bedroom.png) · [주방](Previews/CW_Kitchen.png) |

## 기지 자동문 C안

[C안 시안](References/DoorC/C_Prompts.md)을 바탕으로 [Machines.blend](Machines.blend)의 문틀과 좌우 문짝을 새로 만들었다. 기지 자동문 7개가 세 메시를 공유한다. 문짝의 검은 띠 바로 위에 짧은 표시등 두 개가 있고 문틀 양쪽에는 긴 세로등이 있다. 닫히면 주황색, 열리면 하늘색이다.

문틀은 기존 신호 재질을 쓴다. 문짝의 세 슬롯은 순서대로 `M_CW_DoorPanel`, `M_CW_DoorSignal`, `M_CW_DoorGraphite`에 연결한다. 문짝이 움직이며 벽을 가리지 않도록 문 액터 중심에서 수평 거리 68.5cm를 넘는 부분은 전용 재질로 가린다. 이 값은 폭 132cm인 현재 문에 맞췄다. LED는 기존 `DoorSignalOpen` 값을 읽는다.

[플레이 검증 기록](DoorC_Validation.json)에 7개 문의 접근·이탈 테스트와 문틀 및 문짝의 신호를 기록했다. 문짝과 충돌 영역은 각각 72cm씩 이동한다. 열림은 0.6초, 이탈 후 대기는 0.5초, 닫힘은 0.75초로 설정되어 있다. 맵과 자동문 블루프린트의 기존 설정은 유지했다.

## 모델과 배치

| Blender 원본 | 메시 수 | 구성 |
| --- | ---: | --- |
| [Stair](Stair.blend) | 7 | 지하실 해치와 테두리, 사다리, 수직 통로, 나선계단, 관제실과 콘솔 |
| [Machines](Machines.blend) | 10 | 자판기, 자동문과 문틀, 의자 리프트와 레일, 출격구 사다리, 배관의 정상·파손 상태, 보관함 |
| [Study](Study.blend) | 25 | 작업실 가구와 컴퓨터, 서적, 침실 장식과 촛대, 응접실의 디저트와 식기 |
| [Interior](Interior.blend) | 7 | 원형 외벽, 벽지와 몰딩, 벽 상단과 바닥. 홀 바닥 한 종은 두 위치에서 공유한다. |

기존 배치 기준점에 새 액터 41개를 놓았다. 자동문 등 상호작용 부품 27개는 기존 액터에 연결하고, 원래 외형은 숨겨진 `CW_Old_` 액터에 보관했다. 벽과 바닥 등 고정 구조물은 원래 충돌을 유지한다. 출격구 사다리는 액터를 옮기지 않고 모델 내부의 레일을 외벽 안쪽 곡면에 맞췄다. 원래 가려져 있던 관제실 귀환 판정과 도착점의 별도 변경도 유지했다.

[검증 기록](Validation.json)에 새 모델과 기존 액터의 대응 관계, 문짝 이동 거리, 모델 경계, 자동화 테스트를 기록했다. 문을 연 상황으로 가정하고 플레이어 크기의 캡슐로 통로 8개를 검사했다. 세탁실은 원본과 변경 맵에서 모두 문을 통과한 후 방향을 꺾는 경로를 사용했다.

## 이미지 생성 자료

기지의 기존 모습과 크기를 확인한 뒤 내장 이미지 생성 도구로 디자인 참고 시트와 표면 텍스처 3장을 만들었다. Blender에서 형태를 만들고 UV를 배치했다.

| 용도 | 이미지 | 생성 프롬프트 |
| --- | --- | --- |
| 소품 디자인 | [콘셉트 시트](References/Concept.png) | [원문](References/Concept.prompt.txt) |
| 나무, 황동, 에나멜, 직물 | [재질 아틀라스](Textures/T_CW_Enamel.png) | [원문](Textures/T_CW_Enamel.prompt.txt) |
| 홀 중앙 바닥 | [메달리온](Textures/T_CW_Medallion.png) | [원문](Textures/T_CW_Medallion.prompt.txt) |
| 꽃무늬 러그 | [장미 문양](Textures/T_CW_Rose.png) | [원문](Textures/T_CW_Rose.prompt.txt) |
