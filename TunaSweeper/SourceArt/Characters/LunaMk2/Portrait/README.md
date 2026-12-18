# 루나 Mk2 공용 머리

[네 버전 비교와 파일 이력](../../../../../Docs/luna_mk2_history.md) · [의상 11벌](../DressingRoom/README.md) · [옷장 화면](../../../UI/Wardrobe/DressingRoom/Korean.png) · [FBX 검증 기록](validation.json)

[LunaMk2_Portrait.blend](LunaMk2_Portrait.blend)의 `SKM_LunaFace` 메시를 편집한다. 각 의상의 Blender 파일이 이 메시를 상대 경로로 참조하므로 `Portrait`와 `DressingRoom`의 상대 위치를 유지한다. [Blender 정면 렌더](Portrait.png)에서 기본 모습을 확인할 수 있다.

## 얼굴 음영

얼굴 피부의 커스텀 노멀을 지운 뒤에도 볼과 입 주변에 음영이 얼룩처럼 남았다. Blender에서 중심이 (0, 0.034, 1.265) m이고 반지름이 0.114 m인 매끄러운 구를 기준으로, 가장 가까운 삼각형의 정점 노멀을 보간해 얼굴과 눈꺼풀에 전사했다. 적용 범위는 정점 802개, 삼각형 모서리점 4,263개다. 머리카락과 리본, 눈동자는 기존 노멀을 유지했다.

편집 원본과 `SKM_LunaFace.fbx`에 이 노멀을 저장했다. UE에서 다시 가져올 때는 FBX 노멀을 사용한다. 얼굴 위치와 UV, `ClosedEye`의 정점 이동량은 그대로이며, 눈을 감을 때의 노멀 변화량도 구 표면에 맞췄다.

## 눈 깜빡임

| 눈 뜸 · 0 | 절반 · 0.5 | 눈 감음 · 1 |
| --- | --- | --- |
| ![UE에서 눈을 뜬 상태](UE_Portrait.png) | ![UE에서 눈을 절반 감은 상태](UE_HalfBlink.png) | ![UE에서 눈을 감은 상태](UE_Blink.png) |

Blender의 `Basis`는 기본 형태다. 유일한 모프 타깃 `ClosedEye`가 양쪽 눈꺼풀을 함께 움직인다. UE에서는 얼굴 메시 컴포넌트에 `SetMorphTarget(TEXT("ClosedEye"), Weight)`를 호출한다. 의상 교체 시 현재 가중치를 유지한다. 깜빡임 주기를 정하는 별도 타이머는 추가하지 않았다. [Blender에서 세 단계 비교](Blink.png)

## 원본과 게임 파일

- [SKM_LunaFace.fbx](SKM_LunaFace.fbx)에 얼굴, 눈썹, 눈꺼풀, 홍채, 입, 앞머리, 머리띠, 양갈래와 리본을 담았다. Mk3의 머리를 구형 Mk2의 눈 간격, 코와 턱 위치에 맞췄다. 기존 130본 리그를 사용하며 홍채는 머리를 따라간다. 양갈래는 좌우 여섯 개씩 기존 본을 쓴다.
- [SKM_LunaMk2.fbx](SKM_LunaMk2.fbx)와 의상별 `Base`에는 몸체만 들어 있다. UE의 `/Game/Characters/Player/LunaMk2/SKM_LunaFace` 하나를 플레이어와 옷장 미리보기에서 사용한다.
- 얼굴과 헤어는 `M_Luna_Head`, 홍채는 `M_Luna_Iris`를 사용한다. 양갈래와 옆 리본은 같은 머리 재질을 쓰되 `M_Luna_Tails` 슬롯에 분리했다. 토끼 잠옷의 Blender 원본에서는 `M_HoodConcealedHair`로 이 부분을 가린다. UE에서는 토끼 후드를 쓸 때만 이 슬롯을 숨긴다.

## 텍스처

| 원본 | 해상도 | 용도와 UE 설정 |
| --- | --- | --- |
| [머리 기본색](T_Luna_Head_BaseColor.png) | 4096 × 4096 | 얼굴과 헤어 색, sRGB |
| [머리 노멀](T_Luna_Head_Normal.png) | 2048 × 2048 | 탄젠트 공간, UE에서 녹색 채널 반전 |
| [머리 ORM](T_Luna_Head_ORM.png) | 1024 × 1024 | R 가림, G 거칠기, B 금속성, 선형 |
| [홍채](T_Luna_Iris.png) | 1254 × 1254 | Mk3 홍채 원본, sRGB |

옷장은 의상을 선택할 때 독립된 장면을 한 번 렌더한다. 첫 프레임에서도 세부가 보이도록 이 네 텍스처에 `Never Stream`을 사용한다. 머리가 로드된 동안 고해상도 밉이 메모리에 상주한다.

## 검사와 이전 자료

UE 5.8에서 `TunaSweeper.Wardrobe.Assets`에 `-WardrobeMeshPreview`를 붙이면 `Saved/WardrobePreview`에 `Portrait.png`, `HalfBlink.png`, `Blink.png`가 생성된다. 각 의상의 `pose_validation.json`에는 타이틀 동작 A·B·C에서 검사한 39개 시점이 담겨 있다.

[이전 기본 표정](../Archive/UE_Before_Portrait.png), [윙크](UE_Wink.png), [걱정](UE_Concern.png), [표정 조합 예시](Expressions/)는 2026년 12월 12일의 19개 모프를 쓴 작업 전 자료다. 당시 모델은 `560402ed51af`의 `DressingRoom/Maid/LunaMk2_Maid.blend`에서 확인할 수 있다. [원본과 복원 과정](../../../../../Docs/luna_mk2_history.md)
