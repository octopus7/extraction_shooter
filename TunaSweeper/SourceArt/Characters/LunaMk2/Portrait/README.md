# 루나 얼굴과 헤어

[UE 기본 표정](UE_Portrait.png) · [윙크](UE_Wink.png) · [걱정](UE_Concern.png) · [눈 감기](UE_Blink.png) · [Blender 렌더](Portrait.png) · [옷장](../../../UI/Wardrobe/DressingRoom/Korean.png)

## 구성

- [LunaMk2_Portrait.blend](LunaMk2_Portrait.blend)는 머리카락, 양갈래와 리본, 눈썹, 눈꺼풀, 홍채, 입 안과 혀를 편집하는 파일이다. 기존 130본 리그와 머리 경계는 유지했다. [의상 11벌](../DressingRoom/README.md)의 편집 파일에도 동일한 얼굴을 넣었다.
- `SKM_LunaFace.fbx`는 모든 의상이 공유하는 얼굴이다. 피부는 `M_Luna_001`, 눈썹·속눈썹·입·볼 등은 정점 색을 읽는 `M_Luna_FaceTint`, 눈동자는 [홍채 텍스처](T_Luna_Iris.png)를 쓰는 `M_Luna_Iris`를 사용한다. 얼굴은 기존 얼굴용 스켈레톤을 유지한다. 양쪽 눈동자는 각각 `eye_l`, `eye_r`를 따른다.
- `SKM_LunaMk2.fbx`는 원래의 기본 몸체에 새 헤어와 천 리본을 적용한 파일이다. 런타임 의상별 몸체와 기본 몸체 모두 양쪽 눈동자를 공용 얼굴에 맡긴다. 헤어 리본은 검은 천으로만 구성했다. 운동복, 정비사, 모험가, 수상비행기 조종사의 버튼과 심해 잠수사의 머리핀도 의상 메시에서 제거했다.

## 표정

Blender에서는 `SKM_LunaFace`의 셰이프 키로 확인한다. UE에서는 캐릭터의 얼굴 메시 컴포넌트에 같은 이름으로 `SetMorphTarget`을 호출한다. 기본값은 0이며 1에서 표정이 완성된다. 왼쪽과 오른쪽은 캐릭터 기준이다.

| 부위 | 모프 |
| --- | --- |
| 기존 표정 | `Merong`, `HalfClosedEye`, `Smile`, `Mouth_Wa`, `Mouth_O`, `ClosedEye` |
| 눈꺼풀 | `Eye_Blink_L`, `Eye_Blink_R` |
| 눈썹 | `Brow_Raise_L`, `Brow_Raise_R`, `Brow_Worry`, `Brow_Angry` |
| 입 | `Mouth_Smile_L`, `Mouth_Smile_R`, `Mouth_Frown` |
| 시선 | `Look_Left`, `Look_Right`, `Look_Up`, `Look_Down` |

| 윙크 | 걱정 | 웃음 |
| --- | --- | --- |
| ![윙크](Expressions/Wink.png) | ![걱정](Expressions/Concern.png) | ![웃음](Expressions/Joy.png) |
| ![메롱](Expressions/Merong.png) | ![토라짐](Expressions/Pout.png) | ![놀람](Expressions/Surprise.png) |

위 6개는 조합 예시를 확인하는 Blender 렌더다. UE 5.8에서는 `TunaSweeper.Wardrobe.Assets`에 `-WardrobeMeshPreview`를 붙여 실제 플레이어의 표정 네 가지를 촬영한다. [FBX 재검사](validation.json)에 원본 해시, 바인드 포즈 오차와 표정별로 이동하는 정점 수를 남겼다. 각 의상의 `pose_validation.json`에 타이틀 동작 3종 총 39개 시점의 변형 검사가 있다.
