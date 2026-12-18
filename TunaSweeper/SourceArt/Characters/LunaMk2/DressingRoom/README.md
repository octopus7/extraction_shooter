# 루나 드레스룸 원본

[기지의 옷장과 의상 교체](../../../../../Docs/wardrobe_system.md) · [네 버전 비교와 파일 이력](../../../../../Docs/luna_mk2_history.md) · [최종 UI](../../../UI/Wardrobe/DressingRoom/Korean.png) · [11종 검증 기록](../../../UI/Wardrobe/DressingRoom/validation.json)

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

- `LunaMk2_<ID>.blend`는 의상별 편집 원본이다. 각 파일에서 [공용 머리](../Portrait/README.md)의 `SKM_LunaFace` 메시를 링크한다. `SKM_LunaMk2_<ID>_Base.fbx`는 노출되는 몸체만, `SKM_LunaMk2_<ID>_Clothing.fbx`는 옷·신발·장신구를 담는다. 얼굴과 헤어는 [공용 FBX](../Portrait/SKM_LunaFace.fbx) 한 개를 쓴다. 모두 130본 리그를 공유한다.
- 토끼 잠옷은 후드 안쪽의 양갈래와 옆 리본만 숨긴다. SF 슈트의 연결 장치, 수상비행기 조종사의 고글, 별자리 마녀의 모자는 새 머리에 맞게 조정했다. 메이드복은 치맛단의 두 줄과 가슴 리본의 별을 뺐고 앞뒤 리본에 짙은 회색을 썼다.
- `materials.json`은 실제 FBX의 재질 슬롯과 옷 색상을 기록한다. 메이드복의 `M_Maid_Pumpkin`과 `M_Maid_Amber`는 호환성을 위해 유지한 리본 재질 이름이다. [체크 패턴](T_LunaUniform_Plaid_BaseColor.png)은 교복 스커트에 사용한다.
- `Front.png`는 Blender에서 촬영한 모델의 정면 모습이다. 처음 여덟 벌에만 있는 `T_UIOutfit_<ID>.png`는 모델 캡처와 콘셉트를 참조해 처음부터 투명 배경으로 생성한 1024 × 1536 전신 일러스트다. 옷장 텍스처를 재임포트할 때는 위 표의 옷 아이콘을 사용한다. [이미지 생성 지시문](prompts.json)에 콘셉트, 재질, 전신 이미지 제작 조건을 보관한다.
- `Unreal.png`는 최종 자동 검사에서 캡처한 실제 메시다. 검은 바탕은 검증용 뷰의 배경이다.

## 메이드복과 교복의 치마 물리

UE 5.8의 `/Game/Characters/Player/LunaMk2/Outfits/<ID>/SKM_LunaMk2_<ID>_Clothing` 안에서 치마 전용 섹션에만 Chaos Cloth를 연결했다. 두 의상 모두 허리를 고정하고 밑단으로 갈수록 움직일 수 있는 거리를 늘렸다. 각 의상의 `PA_*_Skirt`는 양쪽 허벅지와 종아리를 따라가는 캡슐 네 개로 천과 다리의 충돌을 처리한다.

| 의상 | 천 에셋 / 충돌 에셋 | 고정 정점 | 움직이는 정점 | 밑단 최대 이동 거리 |
| --- | --- | ---: | ---: | ---: |
| 메이드복 | `CA_Maid_Skirt` / `PA_Maid_Skirt` | 120 | 440 | 10.25 cm |
| 교복 | `CA_Uniform_Skirt` / `PA_Uniform_Skirt` | 160 | 320 | 6.3 cm |

치마 섹션과 천 바인딩은 UE 에셋에만 있다. 의상 FBX를 다시 가져올 때는 기존 섹션, 정점 색상, 천 바인딩을 보존하고 위 표와 대조한다. 메이드복은 치마와 속치마 프릴, 앞치마와 그 테두리를 한 섹션으로 묶었다. `M_Maid_Skirt`의 정점 색상은 검정이 Charcoal, R이 Lace, G가 Cream, B가 Biscuit이다. 교복은 `Uniform_Pleated_Plaid_Skirt`만 `M_Uniform_Skirt`로 분리했다. 같은 체크무늬를 쓰는 장식은 기존 섹션에 남아 있다.

## 검증 범위

각 폴더의 `validation.json`에 원본과 FBX의 SHA-256, 본 기준 행렬, UV, 웨이트와 삼각형 검사가 있다. 2026년 12월 18일 UE에서 공용 머리와 기본 몸체, 의상별 몸체 11개, 의상 5개를 다시 임포트했다. 일부 바인드 포즈를 재구성했다는 경고가 있어 18개 모두 다시 열어 130본의 기준 자세 변화가 0임을 확인했다. 자동 검사에서 의상 11쌍과 공용 머리, 착용 시 눈 깜빡임 가중치 유지와 후드 표시를 확인했다.

`pose_validation.json`은 `AS_LunaMk2_Title_A`, `B`, `C`의 의상별 39개 샘플을 기록한다. `character_preview`에는 얼굴의 스키닝 오차와 눈 깜빡임, 양갈래의 본별 웨이트, 머리카락을 비롯한 몸체 각 부위의 최대 이동 거리도 기록했다. 모든 샘플에서 좌표가 유효하고 토폴로지가 유지됐으며 추가 검토 대상으로 표시된 변형은 없었다. 모든 전투 동작에서 천과 몸체의 교차 여부를 판정한 결과는 아니다.
