# 기지 드레스룸 UI

[한국어](DressingRoom/Korean.png) · [영어 울트라와이드](DressingRoom/English_Ultrawide.png) · [일본어 소형 화면](DressingRoom/Japanese_Small.png) · [러시아어 소형 화면](DressingRoom/Russian_Small.png)

`DressingRoom/T_Wardrobe_DressingRoom.png`는 전체 화면 배경 원본이다. 왼쪽 4열 3행에 옷 아이콘과 이름을 배치하고, 선택과 착용 상태를 구분한다. 오른쪽 러그 위에는 선택한 옷을 입은 루나의 실제 3D 모델을 표시한다. 의상을 바꿔 살펴보는 동안에도 현재 입고 있는 옷에 착용 상태가 표시된다. [기지에 놓인 실제 옷장](../../Environment/Wardrobe/OrangeOak/UE_Bedside.png)은 별도 정적 메시다.

## 원본과 편집

- [옷 아이콘 11종](DressingRoom/Garments/)은 각 의상의 UE 또는 Blender 모델 캡처와 콘셉트 시트를 참고해 내장 이미지 생성 도구로 그린 투명 RGBA PNG다. [생성 지시문](DressingRoom/Garments/prompts.json)에 참고 파일과 제작 조건을 기록했다.
- 재임포트 원본은 `DressingRoom/Garments/T_UIOutfit_<ID>.png`이며 대상은 `/Game/UI/Wardrobe/T_UIOutfit_<ID>`다. [캐릭터 쪽 원본](../../Characters/LunaMk2/DressingRoom/README.md)에 남은 같은 이름의 전신 일러스트는 참고용이다.
- `/Game/UI/Wardrobe/WBP_Wardrobe_GPT63Astra`와 `WBP_OutfitCard_GPT63Astra`의 디자이너에서 위젯 트리와 배치를 편집할 수 있다. [조작·저장·해금 안내](../../../../Docs/wardrobe_system.md)
- 오른쪽 `WardrobeModelFit`과 `WardrobePreviewImage`가 전신 구도를 정한다. `M_WardrobePreview`에 독립 장면의 렌더 타깃을 연결해 루나와 접지 그림자를 배경 위에 합성한다. 레벨 조명과 노출은 적용되지 않는다. [얼굴과 표정](../../Characters/LunaMk2/Portrait/README.md)

## 검증

UE 5.8 자동 검사 `TunaSweeper.Wardrobe+TunaSweeper.Outfits+TunaSweeper.Save`에 `-WardrobeUIPreview`를 추가하면 `Saved/WardrobePreview/Panel_<언어>_<해상도>_Garments.png`에 캡처가 저장된다. 같은 폴더에 11벌을 각각 선택한 `Fitting_<ID>.png`도 남긴다. 렌더링이 활성화된 상태에서 실행한다. [검증 결과](DressingRoom/validation.json)는 6개 언어와 960 × 540, 1280 × 720, 1920 × 1080, 2560 × 1080 화면을 포함한다.

`Previews/`와 이 폴더 최상위의 JSON들은 이전 의상과 화면의 검증 이력이다.
