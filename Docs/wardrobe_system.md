# 루나의 옷장

## 기지에서 사용하기

기지 침대를 정면에서 바라볼 때 협탁 왼쪽에 주황색 양문 옷장이 있다. 옷장 가까이에서 상호작용하면 드레스룸이 전체 화면으로 열린다. 왼쪽 4열 3행에 의상 11벌이 한 화면에 보인다. 선택한 옷은 이름과 밑줄로, 현재 착용한 옷은 별도 표시로 구분한다. 옷을 고르면 오른쪽 러그 위에서 루나가 그 옷을 입은 모습을 볼 수 있다. 잠긴 옷도 미리 볼 수 있으며, 착용을 확정해야 실제 캐릭터와 저장 슬롯에 반영된다. 다시 열면 현재 착용한 옷이 먼저 보인다.

마우스로 카드를 누르거나 WASD, 방향키, 게임패드 방향 입력으로 선택한다. 착용 버튼이나 확인 입력으로 적용하고, 닫기 버튼이나 Esc, 뒤로 입력으로 복귀한다. 잠긴 의상도 선택해 이름과 상태를 확인할 수 있다. 잠긴 의상과 이미 입은 의상의 착용 버튼은 비활성화된다. 의상 변경은 능력치나 소지품을 바꾸지 않는다.

옷장과의 거리가 200 cm를 넘거나 옷장이 사라지면 창을 닫는다. 사망·탑승 중에는 사용할 수 없고 구르기 중에는 착용할 수 없다. 착용 시에도 상호작용 조건을 검사한다.

[기지 배치](../TunaSweeper/SourceArt/Environment/Wardrobe/OrangeOak/UE_Bedside.png) · [드레스룸 화면](../TunaSweeper/SourceArt/UI/Wardrobe/DressingRoom/Korean.png)

## 에디터에서 수정하기

- `/Game/Maps/BunkerMap`에 `/Game/Interaction/BP_Wardrobe` 인스턴스 하나를 배치했다. 레벨 아웃라이너의 이름은 `Bedside Wardrobe`다. 위치는 cm 단위로 (510, -643, 6.07), 회전은 Yaw 36°다. 기존 침대·협탁·촛대 위치는 유지했다.
- `/Game/Environment/Bunker/Wardrobe/SM_BunkerWardrobe`는 바닥 피벗, 104 × 60 × 188 cm, 단순 박스 충돌 하나를 사용한다. 목재 몸체, 주황색 페인트 문, 몰딩, 안쪽 음영, 황동 장식의 다섯 재질을 쓴다. [옷장 원본과 캡처](../TunaSweeper/SourceArt/Environment/Wardrobe/OrangeOak/)
- `/Game/UI/Wardrobe/WBP_Wardrobe_GPT63Astra`에서 전체 화면과 카드 배치를, `WBP_OutfitCard_GPT63Astra`에서 개별 카드를 편집한다. 위젯 트리와 그리드 슬롯은 두 위젯 블루프린트에 저장했다. `UI/Astra/WardrobeGPT63Astra`는 상태, 현지화, 선택과 착용 입력을 담당한다.
- 오른쪽 전신 구도는 `WardrobeModelFit`과 `WardrobePreviewImage`에서 편집한다. 의상을 고르면 독립된 `FPreviewScene`에서 해당 몸체에 `AS_Luna_Unarmed_Idle` 자세를 적용하고 얼굴과 의상이 그 자세를 따르게 한다. 고정 조명과 수동 노출로 한 번 캡처하므로 현재 레벨의 조명과 후처리는 영향을 주지 않는다. `M_WardrobePreview`는 `Portrait` 렌더 타깃의 역알파를 불투명도로 변환하고 발밑 그림자를 합성한다. 미리보기를 불러오지 못하거나 옷장을 닫으면 이전 화면과 렌더링 자원을 해제한다.
- 배경은 `T_Wardrobe_DressingRoom`, 목록에는 `T_UIOutfit_<ID>` 정사각형 투명 아이콘을 쓴다. 재임포트할 때는 [의상 아이콘 폴더](../TunaSweeper/SourceArt/UI/Wardrobe/DressingRoom/Garments/)의 PNG를 사용한다. 표시 문구는 `Content/Data/UITextStrings.csv`의 `ui.wardrobe.*`, `ui.interaction.wardrobe_open` 키를 사용한다.
- `/Game/Characters/Player/LunaMk2/Outfits/DA_LunaMk2_Outfits`에 ID, 이름 키, 의상 아이콘, 몸체와 옷 메시가 등록돼 있다. 의상 수를 늘릴 때는 지원 ID와 카탈로그, 문자열 키, 위젯 블루프린트의 카드 수, 테스트를 함께 확인한다.

## 의상과 복구

| 의상 | 저장 ID | 대표 요소 |
| --- | --- | --- |
| 메이드복 | `Maid` | 크림색 앞치마, 흰 레이스 치맛단, 짙은 회색 리본 |
| 교복 | `SchoolUniform` | 세일러 칼라 블레이저, 체크 스커트 |
| 정비사 작업복 | `MechanicOutfit` | 주황색 작업복, 공구 벨트 |
| 운동복 | `Sportswear` | 남색 트랙 재킷, 흰 줄무늬와 운동화 |
| 토끼 잠옷 | `BunnyPajamas` | 늘어진 귀가 달린 분홍 후드 |
| 모험가 의상 | `AdventurerOutfit` | 아이보리 셔츠, 가죽 멜빵, 올리브색 반바지 |
| 우의 | `Raincoat` | 노란 코트, 리본, 분홍 장화 |
| SF 슈트 | `SciFiSuit` | 흰 장갑판, 청록색 선, 분홍색 장식 |
| 수상비행기 조종사 | `SeaplanePilot` | 황동 고글, 청록색 스카프, 양털 깃 가죽 재킷 |
| 별자리 마녀 | `StarWitch` | 초승달 모자, 별자리 자수 드레스, 별자리 지도집 |
| 심해 잠수사 | `DeepSeaDiver` | 물빛 누빔 잠수복, 황동 잠수 장비, 압력계 |

메이드복을 포함해 11벌 모두 전용 `Base`·`Clothing` 한 쌍을 쓴다. 몸체는 가려질 부분을 의상별로 제외한다. 의상은 몸체를 리더 포즈로 사용하며, 후드와 귀 끝이 잘리지 않도록 자체 경계를 쓴다. 기존 루나의 130본 스켈레톤과 애니메이션, 물리 에셋을 유지한다.

얼굴과 헤어, 머리띠, 양갈래와 리본은 [공용 머리](../TunaSweeper/SourceArt/Characters/LunaMk2/Portrait/README.md) `SKM_LunaFace`에 있다. 의상을 바꿔도 같은 머리와 양쪽 눈 깜빡임 값 `ClosedEye`를 유지한다. 토끼 잠옷은 후드 아래의 양갈래와 옆 리본만 가린다. 이 규칙은 플레이어, 옷장 미리보기와 잔상에 동일하게 적용된다. [구형 Mk2부터 현재까지의 비교와 파일 이력](luna_mk2_history.md)

저장된 의상을 복원할 수 없으면 새 메이드복을 먼저 시도한다. 카탈로그나 기본 메시까지 사용할 수 없을 때만 캐릭터의 원래 외형으로 복구한다. 착용 중 메시 로드가 실패하면 기존 상태를 유지한다. 저장에 실패하면 기존 ID와 실제 입고 있던 메시 쌍을 함께 복구한다.

## 저장과 해금

`SelectedOutfitId`는 게임 슬롯마다 저장한다. 새 슬롯, 빈 ID와 알 수 없는 ID의 기본값은 `Maid`다. 해금 목록은 계정과 배포 환경을 구분한 `CosmeticUnlocks_<DistributionNamespace>.sav`에 저장하며 새 게임, 슬롯 전환이나 슬롯 삭제의 영향을 받지 않는다. 기존 ID와 파일 형식을 유지한다. [저장 정책](save_persistence.md#outfit-selection-and-global-unlocks)

현재 `Config/DefaultGame.ini`의 `bUnlockAllOutfitsOverride=True`로 모두 착용할 수 있다. 이 옵션은 전역 파일의 해금 기록을 변경하지 않는다. 보상은 GameInstance의 `TryUnlockOutfit(OutfitId)`가 성공한 경우에만 지급 완료로 처리한다. 이미 해금한 ID는 성공으로 처리한다. 실제 해금 기록과 기본 메이드복만 허용하려면 아래와 같이 변경한다.

```ini
[/Script/TunaSweeper.TunaSweeperGameInstance]
bUnlockAllOutfitsOverride=False
```

## 검증

UE 5.8에서 `TunaSweeper.Wardrobe+TunaSweeper.Outfits+TunaSweeper.Gaze.LunaMk2EyeRig+TunaSweeper.Player.WristTwist+TunaSweeper.Character.Ragdoll+TunaSweeper.Save`를 실행한다. 렌더링을 켜고 `-WardrobeUIPreview -WardrobeMeshPreview`를 추가하면 `Saved/WardrobePreview`에 언어·해상도별 실제 HUD 캡처와 의상별 메시 캡처가 남는다. `TunaSweeper.Wardrobe.Panel`의 `-WardrobeUIPreview` 검사는 11벌을 차례로 선택해 투명도, 전신 잘림, 드레스룸 위에 모델이 표시되는지 확인하고 `Fitting_<ID>.png`를 남긴다.

2026-12-18 검증에서 27건이 모두 통과했다. 이 중 6건에 저장 실패·복구 경로와 공통 문자열 중복 키 관련 경고가 있었다. 6개 언어와 4개 해상도에서 11벌이 한 화면에 보이는지 확인하고 11벌의 착용 모습, 얼굴의 눈 뜸·절반·감음 상태를 캡처했다. 옷장 인스턴스 수, 충돌, 재질과 정면 100 cm·201 cm 상호작용 판정은 2026-12-12 배치 검증 결과다.

[검증 요약](../TunaSweeper/SourceArt/UI/Wardrobe/DressingRoom/validation.json) · [모델 원본과 자세 검사 범위](../TunaSweeper/SourceArt/Characters/LunaMk2/DressingRoom/README.md)
