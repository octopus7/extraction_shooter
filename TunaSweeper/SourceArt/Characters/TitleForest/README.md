# 타이틀 숲의 소녀와 두더지

[Blender 원본](TitleForest_Companions.blend)에는 앉은 자세의 정적 모델, 광원, 카메라 두 대와 표면 텍스처 원본 일곱 장이 들어 있다. Blender 5.2에서 작업했으며 편집용 메시 38개를 유지했다.

[원화 구도](Previews/TitleForest.jpg) · [정면](Previews/Studio.jpg) · [사선](Previews/ThreeQuarter.jpg) · [후면](Previews/Reverse.jpg) · [소녀와 SMG](Previews/Detail.jpg) · [얼굴](Previews/Face.jpg) · [SMG](Previews/SMG.jpg)

## 파트 편집

아웃라이너에서 `CTRL_`로 시작하는 상위 오브젝트를 선택해 각 파트를 움직인다. 총 소품 두 개의 회전 중심은 각 캐릭터의 손에 있다. 캐릭터와 소품을 함께 옮길 때는 두 상위 오브젝트를 함께 선택한다.

| 컬렉션 | 상위 오브젝트 | 정적 메시 | 삼각형 수 | 맵 해상도 |
| --- | --- | --- | ---: | ---: |
| 바위와 식생 | `CTRL_Rocks` | [Rocks](Models/SM_TitleForest_Rocks.fbx) | 206,144 | 2,048² |
| 소녀 | `CTRL_Girl` | [Girl](Models/SM_TitleForest_Girl.fbx) | 370,888 | 4,096² |
| 소녀의 SMG | `CTRL_PropGirl` | [PropGirl](Models/SM_TitleForest_PropGirl.fbx) | 21,520 | 1,024² |
| 두더지의 권총 | `CTRL_PropMole` | [PropMole](Models/SM_TitleForest_PropMole.fbx) | 8,296 | 1,024² |
| 두더지 | `CTRL_Mole` | [Mole](Models/SM_TitleForest_Mole.fbx) | 100,820 | 2,048² |

## 기존 모델에서 분리한 파트

[소녀](Previews/Girl.jpg) · [몸의 면 구성](Previews/BodyTopology.jpg) · [옷깃 안감](Previews/CollarTopology.jpg) · [밑창 안쪽](Previews/SoleTopology.jpg) · [두더지](Previews/Mole.jpg) · [두더지의 면 구성](Previews/MoleTopology.jpg) · [바위와 식생](Previews/Rocks.jpg)

- 소녀 몸은 `tuna_title`에서 분리해 `Girl_Body_Retopo`로 재구성했다. 원래 옷의 색과 주름을 살리기 위해 기존 UV 경계를 따라 사각면과 삼각면을 섞었다. 목과 소매, 밑창 등 분리한 경계를 메우고 현재 머리와 손 위치에 맞게 자세를 잡았다. 피부는 `Skin`, 신발은 `Mary Janes`, 밝은 천과 검은 천은 `Dress`로 시작하는 두 정점 그룹으로 선택한다.
- 두더지 `Mole_Retopo`는 기존 실루엣을 따라 사각면 50,410개로 재구성했다. `Mole_ChestnutFur`에서 털의 색과 결을 조절한다. `Tint_Rosy`와 `Tint_Eyelids` 속성으로 코 주변과 손발, 눈을 구분한다.
- `Rock_Ruins`는 기존 모델의 돌계단, 잎과 꽃을 유지하고 캐릭터가 닿던 자리를 메웠다. `Vegetation`과 `Infills` 정점 그룹으로 식생과 메운 부분을 선택할 수 있다. 돌에는 `Rock_Granite` 재질을 쓴다. [Stone](Textures/T_TitleForest_Stone.png)을 서로 다른 두 크기로 세 축에서 투영하고 표면 기울기와 노이즈에 따라 이끼와 거칠기를 더했다. 잎과 꽃은 별도 재질이다.
- 옷깃 안감은 `Collar | Lining`, 아래쪽 신발의 앞·뒤 접지면은 `Sole | Inset` 정점 그룹에서 선택할 수 있다. 확대 미리보기에서 청록색으로 표시한 부분이다. 옷깃은 흰 드레스와 같은 직조 무늬를 사용한다.
- 착석 자세로 만든 정적 모델이다. Blender 원본과 FBX를 다시 불러와 소녀 몸에서 정점을 공유하지 않는 삼각형끼리의 교차를 검사했다. 옷깃과 밑창 안쪽에는 교차가 없다. 소매와 치마 안쪽은 일부 면이 겹치며, 옷과 몸이 바위에 닿는 부분도 조금 겹친다. 와이어프레임 미리보기는 Blender 편집 메시의 면 경계를 표시한다. FBX는 삼각형으로 내보냈다.

## 소녀의 얼굴과 머리카락

- 기존 타이틀 캐릭터의 `SK_FaceBlink` 얼굴과 `tuna_title`의 양갈래 머리, 리본, 프릴을 사용했다. 얼굴은 원본 정점 위치와 UV를 유지하며 사각면으로 재구성했다. 머리카락은 경계와 곡률이 높은 곳을 보존하며 면을 줄인 뒤 가르마와 컬의 흐름을 따라 정리했다.
- `CTRL_Girl` 아래 `CTRL_Head`를 선택하면 얼굴과 머리카락이 함께 움직인다. 얼굴과 앞머리는 `Girl  |  Face` 컬렉션에서 편집한다. `Girl  |  Hair`의 `Girl_Hair_Retopo`에는 양갈래, 정수리와 뒷머리 선택용 정점 그룹이 있다.
- Blender에서 `CTRL_Head`의 사용자 정의 속성 `Blink`를 조절한다. 0은 눈을 뜬 기본 상태이고 1은 감은 상태다. 완전히 감을 때 원본 속눈썹 무늬가 약간 늘어난다. 소녀 FBX는 눈을 뜬 정적 자세로 저장했다.
- 얼굴과 머리카락의 원본 색상은 [FaceSource](Textures/T_TitleForest_FaceSource.png)와 [HairSource](Textures/T_TitleForest_HairSource.jpg)에 있다. 두 텍스처 모두 Blender 파일 안에도 포함했다.

## 구도와 재질

- [참고 원화](../../Environment/TitleForest/Reference/TitleForest_NanoBanana3.png)의 1280×720 구도에 맞추려면 `Title  |  16x9` 카메라와 16∶9 출력 비율을 사용한다. 기본 `Portrait` 카메라는 정사각형이다.
- 타이틀 미리보기에서만 [기존 숲 배경](../../Environment/TitleForest/Reference/TitleForest_Background_NanoBanana3.png)을 카메라 배경으로 사용했다. 스튜디오 미리보기의 바닥은 촬영용이다.
- FBX는 같은 원점을 사용한다. 다섯 파일을 같은 위치, 회전, 배율로 불러오면 원래 배치를 재현할 수 있다. 리깅과 애니메이션은 포함하지 않는다.
- 각 FBX는 재질 슬롯 1개와 UV 채널 1개를 사용한다. [텍스처 폴더](Textures/)의 같은 이름에 붙은 `_BaseColor`는 sRGB로, `_ORM`은 선형으로 읽는다. ORM의 R은 앰비언트 오클루전, G는 거칠기, B는 금속성이다. ORM은 별도로 연결한다.
- 메인 대화에서 내장 imagegen으로 만든 원본은 `T_TitleForest_Stone`, `Fur`, `Silk`, `Weave`, `Enamel` 다섯 장이다. 기존 모델의 색상 아틀라스인 `T_TitleForest_HairSource.jpg`는 머리카락과 몸, 잎과 꽃에도 사용했다. Blender에서 원래 색에 새 옷감, 털, 돌의 질감을 더해 FBX용 맵을 구웠다.

[부위별 수치와 파일 경로](model_manifest.json) · [텍스처 생성 프롬프트](Textures/prompts.json)
