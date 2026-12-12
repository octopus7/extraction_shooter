# 루나 드레스룸 원본

[기지의 옷장과 의상 교체](../../../../../Docs/wardrobe_system.md) · [최종 UI](../../../UI/Wardrobe/DressingRoom/Korean.png) · [11종 검증 기록](../../../UI/Wardrobe/DressingRoom/validation.json)

[첫 번째 콘셉트 시트](Concepts/Atelier.png)와 [두 번째 콘셉트 시트](Concepts/Field.png)를 바탕으로 첫 여덟 벌을 제작했다. [추가 시안](Concepts/NextEight/README.md)에서 3번, 6번, 7번을 골라 세 벌을 더 만들었다. 아래에서 모델링 단계의 정면 렌더와 게임 엔진에 불러온 메시, 참고용 전신 일러스트와 현재 옷장 아이콘을 비교할 수 있다.

| 의상 | 저장 ID와 원본 | Blender | UE 5.8 | 이전 전신 일러스트 | 옷장 UI |
| --- | --- | --- | --- | --- | --- |
| 메이드복 | [Maid](Maid/) | [모델](Maid/Front.png) | [UE 캡처](Maid/Unreal.png) | [전신 PNG](Maid/T_UIOutfit_Maid.png) | [옷 아이콘](../../../UI/Wardrobe/DressingRoom/Garments/T_UIOutfit_Maid.png) |
| 교복 | [SchoolUniform](SchoolUniform/) | [모델](SchoolUniform/Front.png) | [UE 캡처](SchoolUniform/Unreal.png) | [전신 PNG](SchoolUniform/T_UIOutfit_SchoolUniform.png) | [옷 아이콘](../../../UI/Wardrobe/DressingRoom/Garments/T_UIOutfit_SchoolUniform.png) |
| 정비사 작업복 | [MechanicOutfit](MechanicOutfit/) | [모델](MechanicOutfit/Front.png) | [UE 캡처](MechanicOutfit/Unreal.png) | [전신 PNG](MechanicOutfit/T_UIOutfit_MechanicOutfit.png) | [옷 아이콘](../../../UI/Wardrobe/DressingRoom/Garments/T_UIOutfit_MechanicOutfit.png) |
| 운동복 | [Sportswear](Sportswear/) | [모델](Sportswear/Front.png) | [UE 캡처](Sportswear/Unreal.png) | [전신 PNG](Sportswear/T_UIOutfit_Sportswear.png) | [옷 아이콘](../../../UI/Wardrobe/DressingRoom/Garments/T_UIOutfit_Sportswear.png) |
| 토끼 잠옷 | [BunnyPajamas](BunnyPajamas/) | [모델](BunnyPajamas/Front.png) | [UE 캡처](BunnyPajamas/Unreal.png) | [전신 PNG](BunnyPajamas/T_UIOutfit_BunnyPajamas.png) | [옷 아이콘](../../../UI/Wardrobe/DressingRoom/Garments/T_UIOutfit_BunnyPajamas.png) |
| 모험가 의상 | [AdventurerOutfit](AdventurerOutfit/) | [모델](AdventurerOutfit/Front.png) | [UE 캡처](AdventurerOutfit/Unreal.png) | [전신 PNG](AdventurerOutfit/T_UIOutfit_AdventurerOutfit.png) | [옷 아이콘](../../../UI/Wardrobe/DressingRoom/Garments/T_UIOutfit_AdventurerOutfit.png) |
| 우의 | [Raincoat](Raincoat/) | [모델](Raincoat/Front.png) | [UE 캡처](Raincoat/Unreal.png) | [전신 PNG](Raincoat/T_UIOutfit_Raincoat.png) | [옷 아이콘](../../../UI/Wardrobe/DressingRoom/Garments/T_UIOutfit_Raincoat.png) |
| SF 슈트 | [SciFiSuit](SciFiSuit/) | [모델](SciFiSuit/Front.png) | [UE 캡처](SciFiSuit/Unreal.png) | [전신 PNG](SciFiSuit/T_UIOutfit_SciFiSuit.png) | [옷 아이콘](../../../UI/Wardrobe/DressingRoom/Garments/T_UIOutfit_SciFiSuit.png) |
| 수상비행기 조종사 | [SeaplanePilot](SeaplanePilot/) | [모델](SeaplanePilot/Front.png) | [UE 캡처](SeaplanePilot/Unreal.png) | — | [옷 아이콘](../../../UI/Wardrobe/DressingRoom/Garments/T_UIOutfit_SeaplanePilot.png) |
| 별자리 마녀 | [StarWitch](StarWitch/) | [모델](StarWitch/Front.png) | [UE 캡처](StarWitch/Unreal.png) | — | [옷 아이콘](../../../UI/Wardrobe/DressingRoom/Garments/T_UIOutfit_StarWitch.png) |
| 심해 잠수사 | [DeepSeaDiver](DeepSeaDiver/) | [모델](DeepSeaDiver/Front.png) | [UE 캡처](DeepSeaDiver/Unreal.png) | — | [옷 아이콘](../../../UI/Wardrobe/DressingRoom/Garments/T_UIOutfit_DeepSeaDiver.png) |

## 파일 구성

- `LunaMk2_<ID>.blend`는 의상별 편집 원본이다. `SKM_LunaMk2_<ID>_Base.fbx`에는 노출되는 몸체와 머리, `SKM_LunaMk2_<ID>_Clothing.fbx`에는 옷·신발·장신구가 들어 있다. 둘 다 루나의 130본 리그를 공유한다. [얼굴과 표정 19종](../Portrait/README.md)은 공용 얼굴 메시를 사용한다. 홍채는 얼굴 메시에서 양쪽 눈 본을 따른다. 검은 헤어 리본은 같은 천으로 만든 매듭과 고리, 끈으로 구성했다. 토끼 잠옷은 후드 아래에 양갈래를 감추고 SF 슈트는 전용 연결 장치를 쓴다.
- `materials.json`은 재질 슬롯과 색상 정보를 기록한다. 헤어 리본의 재질은 `/Game/Characters/Player/LunaMk2/Portrait/M_Luna_HairRibbon`이다. [체크 패턴](T_LunaUniform_Plaid_BaseColor.png)은 교복 스커트에 사용한다.
- `Front.png`는 Blender에서 촬영한 모델의 정면 모습이다. 처음 여덟 벌에만 있는 `T_UIOutfit_<ID>.png`는 모델 캡처와 콘셉트를 참조해 처음부터 투명 배경으로 생성한 1024 × 1536 전신 일러스트다. 옷장 텍스처를 재임포트할 때는 위 표의 옷 아이콘을 사용한다. [이미지 생성 지시문](prompts.json)에 콘셉트, 재질, 전신 이미지 제작 조건을 보관한다.
- `Unreal.png`는 최종 자동 검사에서 캡처한 실제 메시다. 검은 바탕은 검증용 뷰의 배경이다.

## 검증 범위

각 폴더의 `validation.json`에 원본과 FBX의 SHA-256, 본 기준 행렬, UV, 웨이트와 삼각형 검사가 있다. UE FBX 임포터가 일부 바인드 포즈를 재구성했다. 재로딩 후 22개 메시에서 공유 스켈레톤, 130본 순서·부모 관계와 재질 슬롯을 확인했다.

`pose_validation.json`은 `AS_LunaMk2_Title_A`, `B`, `C`의 의상별 39개 샘플을 기록한다. `character_preview`에는 얼굴·홍채와 본의 위치 오차, 머리카락을 비롯한 몸체 각 부위의 최대 이동 거리도 기록했다. 모든 샘플에서 좌표가 유효하고 토폴로지가 유지됐으며 추가 검토 대상으로 표시된 변형은 없었다. 모든 전투 동작에서 천과 몸체의 교차 여부를 판정한 결과는 아니다.
