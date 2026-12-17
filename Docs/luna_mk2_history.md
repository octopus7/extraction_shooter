# 루나 Mk2 외형 변경 이력

2026년 12월 18일 기준 · [원본과 파일별 이력](luna_mk2_history.json) · [의상 11벌 비교](../TunaSweeper/SourceArt/Characters/LunaMk2/DressingRoom/README.md) · [옷장 동작](wardrobe_system.md)

**Mk2의 원본 체형은 유지됐다.** 12월 12일부터 기본 의상에도 옷장용 몸체와 새 메이드복을 적용해 치마 길이와 실루엣이 달라졌다. 같은 날 얼굴과 헤어도 별도로 바뀌었다. 12월 18일에는 Mk3에서 머리 부분을 가져와 구형 Mk2의 눈·코·턱 위치에 맞추고, 11벌이 이 머리 하나를 공유하도록 바꿨다.

## 네 모델을 같은 조건에서 비교하기

왼쪽부터 **구형 Mk2 · 작업 전 Mk2 · Mk3 원본 · 작업 후 Mk2** 순서다. 세 번째 칸은 머리를 가져온 원본이다. 플레이어의 외형 이력은 첫 번째, 두 번째, 네 번째 칸을 따라가면 된다.

![눈 간격과 턱선, 앞머리, 리본을 비교한 네 모델의 정면](../TunaSweeper/SourceArt/Characters/LunaMk2/Archive/Luna_Face.png)

![원래 캡처와 같은 18도 방향에서 비교한 네 모델의 전신](../TunaSweeper/SourceArt/Characters/LunaMk2/Archive/Luna_FullAngle.png)

| 순서 | 비교에 사용한 Blender 파일 | 확인할 부분 |
| --- | --- | --- |
| 1 · 구형 Mk2 | [교복 원본](../TunaSweeper/SourceArt/Characters/LunaMk2/SchoolUniform/LunaMk2_SchoolUniform.blend)의 `00_Original_Maid_Preserved` | 짧은 치마, 둥근 앞치마, 길게 말린 양갈래와 작은 입 |
| 2 · 작업 전 Mk2 | `560402ed51af` 당시의 `DressingRoom/Maid/LunaMk2_Maid.blend` | 긴 치마, 주황색 두 줄과 별 장식 리본, 밝은 앞머리 |
| 3 · Mk3 | [머리의 출처](../ArtSource/Characters/LunaMk3/SKM_LunaMk3.blend) | 겹치는 머리카락과 잔머리, 프릴 머리띠, 검은 리본, 긴 턱선 |
| 4 · 작업 후 Mk2 | [현재 메이드복](../TunaSweeper/SourceArt/Characters/LunaMk2/DressingRoom/Maid/LunaMk2_Maid.blend)과 [공용 머리](../TunaSweeper/SourceArt/Characters/LunaMk2/Portrait/LunaMk2_Portrait.blend) | 짧아진 턱선, 구형에 맞춘 이목구비, 짙은 회색 천 매듭과 흰 치맛단 |

**다른 구도**　[정면 전신](../TunaSweeper/SourceArt/Characters/LunaMk2/Archive/Luna_Full.png) · [18° 얼굴](../TunaSweeper/SourceArt/Characters/LunaMk2/Archive/Luna_FaceAngle.png) · [조명 없는 얼굴 기본색](../TunaSweeper/SourceArt/Characters/LunaMk2/Archive/Luna_Albedo_Face.png) · [조명 없는 전신 기본색](../TunaSweeper/SourceArt/Characters/LunaMk2/Archive/Luna_Albedo_FullAngle.png)

Blender 5.2 LTS의 Cycles에서 네 모델을 기본 자세로 두고, 각 비교판 안에서 같은 직교 카메라와 배율을 썼다. Mk3의 정면 방향을 Mk2와 맞췄고 모델별로 키를 늘리거나 줄이지 않았다. 위 두 장은 촬영용 장면에서 기본색과 정점 색을 유지하고 광택과 노멀 효과를 뺀 디퓨즈 렌더다. 기본색만 보려면 조명 없는 두 장을 사용한다. 18° 전신은 [9월의 원본 캡처](../TunaSweeper/SourceArt/Characters/LunaMk2/UIPreviews/Captures/LunaMk2_Maid_Capture.png)와 같은 방향에서 다시 찍었으며 조명과 여백은 다르다.

## 게임에서 옷과 얼굴이 바뀐 시점

| 12월 12일 08시 46분 · 옷장 개편 | 12월 12일 11시 54분 · 얼굴 개편 | 12월 18일 · 공용 머리 적용 |
| --- | --- | --- |
| ![구형 얼굴과 새 메이드복](../TunaSweeper/SourceArt/Characters/LunaMk2/Archive/UE_DressingRoom_First_Maid.png) | ![작업 전 얼굴과 주황색 리본](../TunaSweeper/SourceArt/Characters/LunaMk2/Archive/UE_Before_Maid.png) | ![작업 후 얼굴과 짙은 회색 리본](../TunaSweeper/SourceArt/Characters/LunaMk2/Archive/UE_After_Maid.png) |
| `83a4dfcb7f68`에서 새 메이드복을 사용했다. | `560402ed51af`에서 얼굴과 머리카락이 바뀌었다. | 옷의 길이와 앞치마는 유지하고 리본과 치맛단을 고쳤다. |

첫 두 장은 각 커밋에 있던 `DressingRoom/Maid/Unreal.png`를 그대로 보관한 것이다. 마지막 장은 변경한 메시를 UE 5.8에서 다시 불러와 촬영했다. 게임에서는 기본 의상 ID `Maid`에도 `SKM_LunaMk2_Maid_Base`와 `SKM_LunaMk2_Maid_Clothing`을 적용한다. 옷이 가리는 몸체 면을 제외하므로 실제로 표시하는 메시와 원본 몸체의 정점 수는 다르다.

8월 원본, 구형과 작업 전 보관본, 이번 공용 원본, 의상 11벌의 Blender 파일을 각각 열어 **모디파이어를 적용하기 전의 로컬 정점 3,808개**를 비교했다. 15개 파일에서 정점 순서대로 XYZ를 32비트 실수로 기록했을 때 SHA-256이 모두 같았다. 이 비교는 몸체 좌표에 한정된다. 머리, 의상, 가려지는 면과 재질은 따로 확인했다.

## Git과 원본 파일 이력

| 시점 | 커밋 | 파일과 작업 |
| --- | --- | --- |
| 8월 29일 · 31일 | `bfa395c2749f` · `d89ef8d5339d` · `64abdbbc2dac` | [구형 Mk2의 Blender 원본](../Blender/SKM_LunaMk2.blend)을 만들고 얼굴과 공유 본을 설정했다. 마지막 파일을 얼굴 비율 측정 기준으로 삼았다. |
| 8월 29일 · 31일 | `8ecdf031dafa` · `59a6b7588e82` | Mk2 몸체 `SKM_LunaMk2.uasset`과 얼굴 `SKM_LunaFace.uasset`이 각각 추가됐다. |
| 9월 1일 · 21일 | `55fb3df050ac` · `febf54cf2571` · `404928fe8b28` | 몸체의 리더 포즈, 시퀀스와 손목 보정 관련 변경이 이어졌다. |
| 9월 26일 18시 23분 | `701e3c6d14be` | [교복 원본](../TunaSweeper/SourceArt/Characters/LunaMk2/SchoolUniform/LunaMk2_SchoolUniform.blend)에 구형 메이드복을 `00_Original_Maid_Preserved` 컬렉션으로 보관했다. |
| 9월 26일 22시 | `8d33489d4364` | [캡처 기록](../TunaSweeper/SourceArt/Characters/LunaMk2/UIPreviews/capture_manifest.json)의 `captures.Maid`에 원본, 보이는 메시 6개, 촬영 조건과 이미지 해시를 기록했다. |
| 9월 26일 · 27일 | `fc9dceda36ab` · `8ee14c40b0ec` · `3b8418618f53` | 옷 교체와 전역 해금이 들어갔고 우의와 SF 슈트가 추가됐다. |
| 10월 20일 | `c7fd9e3bb370` · `71e57756a93c` · `bda06a6937cd` · `c9968c9309d8` | 별도 Mk3 모델을 만들고 얼굴, 양갈래 리그, 치마와 보행을 조정했다. 마지막 파일에서 `LunaMk3_Head`를 가져왔다. [홍채 원본](../ArtSource/Characters/LunaMk3/Textures/T_LunaMk3_IrisAnimeReference.png)은 `71e57756a93c`에서 추가됐다. |
| 12월 12일 08시 46분 | `83a4dfcb7f68` | 의상 11벌의 옷장에 `DressingRoom/Maid/LunaMk2_Maid.blend`와 전용 몸체·의상 한 쌍을 추가했다. |
| 12월 12일 11시 54분 | `560402ed51af` | `Portrait/LunaMk2_Portrait.blend`를 추가하고 얼굴 모프 19개, 헤어와 옷장 3D 미리보기를 반영했다. |
| 12월 18일 | 이번 작업본 | 공용 머리와 눈 깜빡임 하나를 적용하고 메이드복, 후드와 머리 장비, 옷장 아이콘을 수정했다. [파일별 기록](luna_mk2_history.json)에 결과 파일의 해시를 남겼다. |

### 구형과 작업 전 Mk2를 복원한 방법

1. **구형 Mk2**는 옷장 개편 직전인 `b1227474d859`에서 교복 원본과 캡처 기록을 꺼냈다. 원본의 Git 객체가 최초 추가본 `701e3c6d14be`와 같고 SHA-256도 당시의 `input_sha256`과 일치했다. 구형 메이드복 컬렉션의 메시 6개와 리그만 남기고 오브젝트 이름에 `Classic_`을 붙였다. 텍스처를 파일 안에 담았으므로 복원본의 파일 해시는 교복 원본과 다르다.
2. **작업 전 Mk2**는 이번 작업 직전 기준점 `e2f29604c5ad`에서 메이드복 Blender 파일을 꺼냈다. `560402ed51af`와 동일한 파일임을 확인하고 이름과 경로만 바꿨다. 원본과 보관본의 SHA-256이 일치한다.
3. 두 촬영용 복원본은 로컬에만 보관한다. [Archive의 Git 제외 규칙](../TunaSweeper/SourceArt/Characters/LunaMk2/Archive/.gitignore)은 이 두 Blender 파일에만 적용된다. [비교 화면과 아이콘](../TunaSweeper/SourceArt/Characters/LunaMk2/Archive/)은 Git에 보관한다. 기존 교복과 Mk3 원본은 유지했고 UE 카탈로그에는 비교용 모델을 등록하지 않았다.

## 이번 작업에서 바뀐 부분

### 얼굴과 눈 깜빡임

| 작업 전 Mk2 | 작업 후 Mk2 |
| --- | --- |
| ![작업 전 UE 얼굴](../TunaSweeper/SourceArt/Characters/LunaMk2/Archive/UE_Before_Portrait.png) | ![작업 후 UE 얼굴](../TunaSweeper/SourceArt/Characters/LunaMk2/Archive/UE_After_Portrait.png) |

8월의 [Mk2 원본](../Blender/SKM_LunaMk2.blend)과 9월 메이드복 복원본의 기본 자세에서 얼굴 1,020개, 눈 66개 정점의 위치를 각각 대조했다. 두 파일의 좌표가 모두 일치해 8월 원본에서 잰 값을 사용했다.

Mk3에서 얼굴, 헤어, 프릴 머리띠, 양갈래와 옆 리본을 가져왔다. 입과 턱의 위치를 올리고 눈썹과 눈 주변을 구형 Mk2의 비율에 맞췄다. 아래 수치는 [얼굴 원본 검증 기록](../TunaSweeper/SourceArt/Characters/LunaMk2/Portrait/validation.json)의 `reference_mm`을 소수점 둘째 자리로 반올림한 값이다.

| Blender 기준 · mm | 구형 Mk2 | 작업 후 Mk2 |
| --- | ---: | ---: |
| 양 눈 중심의 가로 간격 | 99.28 | 99.10 |
| 코끝 높이 | 1,242.89 | 1,242.89 |
| 턱끝 높이 | 1,182.47 | 1,182.47 |

| 눈 뜸 · 0 | 절반 · 0.5 | 눈 감음 · 1 |
| --- | --- | --- |
| ![눈 뜸](../TunaSweeper/SourceArt/Characters/LunaMk2/Archive/UE_After_Portrait.png) | ![절반까지 감은 눈](../TunaSweeper/SourceArt/Characters/LunaMk2/Archive/UE_After_HalfBlink.png) | ![눈 감음](../TunaSweeper/SourceArt/Characters/LunaMk2/Archive/UE_After_Blink.png) |

얼굴의 모프 타깃은 양쪽 눈을 함께 감는 `ClosedEye` 하나다. 446개 정점이 움직이며 0부터 1까지 0.01씩 바꾼 101개 상태에서 삼각형 뒤집힘이 없었다. 의상 교체 중에도 값을 보존한다. 눈동자는 머리를 따라가고, 자동으로 깜빡일 시점을 정하는 타이머는 추가하지 않았다.

### 메이드복과 옷장

치맛단의 주황색 두 줄과 가슴 리본 가운데의 별을 제거했다. 앞뒤 리본은 검은색에 가까운 회색으로 바꾸고 중앙에는 천 매듭을 남겼다. 메이드복 의상 메시는 삼각형 102,593개에서 98,085개로, 재질 슬롯은 10개에서 9개로 줄었다. [이전 아이콘](../TunaSweeper/SourceArt/Characters/LunaMk2/Archive/UI_Before_Maid.png)과 [새 아이콘](../TunaSweeper/SourceArt/Characters/LunaMk2/Archive/UI_After_Maid.png), [제작 기록](../TunaSweeper/SourceArt/UI/Wardrobe/DressingRoom/Garments/prompts.json)을 함께 볼 수 있다.

![기본 메이드복을 입은 루나와 아이콘 11개가 표시된 옷장](../TunaSweeper/SourceArt/Characters/LunaMk2/Archive/UE_Wardrobe_Maid.png)

같은 의상을 입혀 머리만 비교하려면 아래의 심해 잠수사 화면을 본다. 첫 칸의 메이드복 아이콘도 함께 바뀌었다.

| 작업 전 · 심해 잠수사 선택 | 작업 후 · 심해 잠수사 선택 |
| --- | --- |
| ![기존 옷장의 심해 잠수사](../TunaSweeper/SourceArt/Characters/LunaMk2/Archive/UE_Before_Wardrobe.png) | ![현재 옷장의 심해 잠수사](../TunaSweeper/SourceArt/Characters/LunaMk2/Archive/UE_Wardrobe_DeepSeaDiver.png) |

[토끼 잠옷](../TunaSweeper/SourceArt/Characters/LunaMk2/Archive/UE_Wardrobe_BunnyPajamas.png)은 후드를 썼을 때 양갈래와 옆 리본만 숨긴다. 다른 옷을 고르면 다시 보인다. SF 슈트의 머리 장치, 수상비행기 조종사의 고글, 별자리 마녀의 모자는 공용 머리에 맞췄다.

## 파일을 수정하거나 검증할 때

| 작업 | 기준 파일과 반영 범위 |
| --- | --- |
| 공용 머리 편집 | [Portrait](../TunaSweeper/SourceArt/Characters/LunaMk2/Portrait/README.md)의 `LunaMk2_Portrait.blend`에서 수정한다. 11개 의상 파일이 같은 `SKM_LunaFace` 메시를 링크한다. |
| 머리 재질 | [기본색](../TunaSweeper/SourceArt/Characters/LunaMk2/Portrait/T_Luna_Head_BaseColor.png) 4096², [노멀](../TunaSweeper/SourceArt/Characters/LunaMk2/Portrait/T_Luna_Head_Normal.png) 2048², [ORM](../TunaSweeper/SourceArt/Characters/LunaMk2/Portrait/T_Luna_Head_ORM.png) 1024²를 머리 전용으로 구웠다. [홍채](../TunaSweeper/SourceArt/Characters/LunaMk2/Portrait/T_Luna_Iris.png) 1254²는 Mk3의 원본을 유지했다. 네 텍스처는 옷장 첫 렌더를 위해 로드 중 고해상도 밉을 메모리에 유지한다. |
| 몸체와 의상 | [DressingRoom](../TunaSweeper/SourceArt/Characters/LunaMk2/DressingRoom/README.md)의 의상별 `Base`는 몸체, `Clothing`은 의상과 장비다. `materials.json`에 실제 재질 순서가 담겨 있다. [메이드복 검사](../TunaSweeper/SourceArt/Characters/LunaMk2/DressingRoom/Maid/validation.json) |
| UE 에셋 | [공용 머리](../TunaSweeper/Content/Characters/Player/LunaMk2/SKM_LunaFace.uasset), [기본 몸체](../TunaSweeper/Content/Characters/Player/LunaMk2/SKM_LunaMk2.uasset), [머리 재질](../TunaSweeper/Content/Characters/Player/LunaMk2/Portrait/), [의상 11쌍](../TunaSweeper/Content/Characters/Player/LunaMk2/Outfits/)을 사용한다. 기존 의상 ID와 저장 형식을 유지했다. |
| 후드 표시 | [공용 규칙](../TunaSweeper/Source/TunaSweeper/Private/Character/TunaSweeperOutfitHead.h)을 [플레이어](../TunaSweeper/Source/TunaSweeper/Private/Component/TunaSweeperOutfitComponent.cpp)와 [옷장](../TunaSweeper/Source/TunaSweeper/Private/UI/Astra/WardrobeGPT63Astra.cpp)에서 사용한다. [잔상](../TunaSweeper/Source/TunaSweeper/Private/Component/TunaSweeperScratchComponent.cpp)도 원본의 숨긴 부분을 유지한다. |

### 확인 결과와 범위

- **Blender**에서 타이틀 동작 A·B·C를 의상별로 39개 시점씩 총 429개 검사했다. 좌표와 메시 구조 검사를 통과했다. 이 범위에는 전투 동작 전체의 옷 관통 검사는 포함되지 않는다. [자세 검사 예시](../TunaSweeper/SourceArt/Characters/LunaMk2/DressingRoom/Maid/pose_validation.json)
- **UE 5.8.4**에서 공용 머리와 기본 몸체, 의상별 몸체 11개, 의상 5개를 다시 임포트했다. 바인드 포즈 재구성 경고가 있어 18개를 다시 열어 130본의 기준 자세를 비교했다. 최대 차이는 0이었고 보호 대상 패키지 30개도 그대로였다.
- **옷장**은 6개 언어와 4개 해상도, 착용 모습 11종을 확인했다. 메이드복 아이콘을 처음 저장한 UE 세션은 종료 중 오류가 발생했다. 이후 새 세션에서 에셋을 불러와 투명도와 화면을 확인했고 전체 아이콘 11개와 머리 텍스처 4개의 임포트 해시를 원본과 대조했다.
- **자동 검사**는 27건 모두 통과했다. 이 중 6건에 저장 실패·복구 경로와 공통 문자열 키 `ui.common.confirm` 중복 관련 경고가 있었다. [검사별 결과와 파일 해시](../TunaSweeper/SourceArt/UI/Wardrobe/DressingRoom/validation.json)

### 기록 다시 확인하기

[파일별 이력 JSON](luna_mk2_history.json)에는 두 복원 기준점, 원본 경로, 비교 이미지의 출처, 과거 커밋별 변경 파일, 이번 작업 전후의 Git 객체 ID와 SHA-256이 들어 있다. 경로는 저장소 루트 기준이다. 이번 결과는 파일 내용으로 식별하며 별도 커밋 번호를 지정하지 않았다. 텍스트는 Git과 같은 LF 줄바꿈으로 비교하고 이미지·모델·UE 패키지는 파일 바이트를 그대로 비교한다.

아래 명령은 저장소 루트에서 원본 이력과 두 시점의 파일 객체를 조회한다. 작업 중인 파일은 변경하지 않는다.

```powershell
git log --no-renames --format="%h %ci %s" -- TunaSweeper/SourceArt/Characters/LunaMk2/DressingRoom/Maid/LunaMk2_Maid.blend
git rev-parse 701e3c6d14be:TunaSweeper/SourceArt/Characters/LunaMk2/SchoolUniform/LunaMk2_SchoolUniform.blend
git rev-parse b1227474d859:TunaSweeper/SourceArt/Characters/LunaMk2/SchoolUniform/LunaMk2_SchoolUniform.blend
git rev-parse 560402ed51af:TunaSweeper/SourceArt/Characters/LunaMk2/DressingRoom/Maid/LunaMk2_Maid.blend
git rev-parse e2f29604c5ad:TunaSweeper/SourceArt/Characters/LunaMk2/DressingRoom/Maid/LunaMk2_Maid.blend
```
