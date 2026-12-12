# 연구소·보급 창고 가구 12종

[모델과 UE 화면 보기](../../TunaSweeper/SourceArt/Environment/LabSupplyProps/Review.html) · [규격](CONTRACT.md) · [검증 결과](VALIDATION.md)

기존 콘셉트를 참고해 12종의 메시와 단순 충돌을 새로 설계했다. 작업대의 각관, 카트의 접힌 가장자리, 의자의 휜 프레임, 싱크대 수조, 분석기 투입구와 팔레트의 포크 진입부는 실제 형상이다. 서랍, 문, 잠금쇠와 계기판 표시는 기존 아틀라스에 들어 있다. 모든 모델은 정적 메시다.

기존 에셋 이름, 외곽 치수, 피벗과 샘플 배치를 유지했다. 맵과 공유 재질은 그대로 사용한다.

## 산출물과 위치

- 원본: `TunaSweeper/SourceArt/Environment/LabSupplyProps/LabSupplyProps.blend`
- 재현 스크립트: `Tools/LabSupplyProps/build_props.py`, `parts/*.py`
- 모델별 UE FBX: `TunaSweeper/SourceArt/Environment/LabSupplyProps/Models/SM_LSP_<Key>.fbx`
- **ImageGen 컨셉**: `References/ImageGen_Concept12.png`, 실제 프롬프트 `References/concept.prompt.txt`
- **ImageGen 텍스처 원본**: `Textures/ImageGen_Atlas_v1.png`, `ImageGen_Atlas_Final.png`; 실제 생성·편집 프롬프트 `atlas.prompt.txt`, `atlas-edit.prompt.txt`; 사용본 `T_LSP_Atlas.png`
- **실제 모델 렌더**: `Previews/Models_12_Sheet.png`, `Model_<Key>.png`, `Lab_Oblique.png`, `Lab_PlayCamera.png`, `Warehouse_Oblique.png`, `Warehouse_PlayCamera.png`
- 낡음 비교: `Previews/Wear_BaseOnly.png`, `Wear_AdditionalDirt.png`; 작업대 확대 비교 `CloseWear_Base.png`, `CloseWear_Dust.png`
- UE: `/Game/Environment/LabSupplyProps/Meshes`, `/Materials`, `/Textures`; 전용 맵 `/Game/Environment/LabSupplyProps/Maps/L_LabSupplyProps`

위의 References·Textures·Previews 경로는 원본 폴더 기준이다. 컨셉 이미지는 모델 검증 렌더와 구분한다. 수치의 원본은 `model_manifest.json`이며 검증 상태는 [VALIDATION.md](VALIDATION.md)에 기록한다.

## 크기와 조합

원본 단위는 m, UE는 cm다. +X 북쪽, +Y 동쪽, +Z 위쪽, 정면은 -Y다. 벽걸이 제어함만 후면 하단 중앙 피벗이며 몸체가 -Y로 돌출한다. 나머지는 XY 중앙·바닥 Z=0이고 오브젝트 변환은 단위 변환이다. FBX는 UE 좌표계에 맞춰 Y 반전과 면 방향 보정을 적용하며 독립 재로드 검증에서 이를 되돌린다.

| Key | 종류 | X×Y×Z (m) | 삼각형 | 단순 충돌 박스 |
|---|---|---|---:|---:|
| Workbench | 빈 금속 작업대 | 1.60×0.70×0.90 | 276 | 9 |
| Shelf | 개방형 철제 선반 | 1.40×0.60×2.00 | 336 | 8 |
| Cabinet | 낮은 수납장 | 1.20×0.60×0.90 | 108 | 1 |
| Cart | 이동식 카트 | 0.80×0.50×0.85 | 404 | 11 |
| Chair | 낮은 등받이 의자 | 0.48×0.52×0.80 | 416 | 6 |
| ControlBox | 벽걸이 제어함 | 0.60×0.20×0.80 | 116 | 1 |
| Analyzer | 대형 분석 장비 | 1.20×0.80×1.50 | 340 | 7 |
| Sink | 실험 싱크대 | 1.60×0.70×1.20 | 460 | 8 |
| SampleTray | 시료 용기·트레이 묶음 | 0.45×0.30×0.219 | 612 | 3 |
| Pallet | 빈 팔레트 | 1.20×1.00×0.15 | 296 | 13 |
| SupplyCrate | 밀폐형 보급 상자 | 0.60×0.40×0.40 | 260 | 1 |
| BoxBundle | 박스 적재 묶음 | 1.00×0.70×0.70 | 132 | 3 |
| 합계 | 12종 | | **3,756** | **71** |

모델마다 재질 슬롯은 1개다. 싱크대 전체 높이 1.20m는 수도꼭지 포함이며 상판은 작업대와 같은 Z=.90m다. 두 가구의 폭·깊이가 같아 옆으로 연결할 수 있다. 카트 상판 Z=.735m, 하단 선반 Z=.175m, 손잡이 상단 Z=.85m다. 의자 좌면 Z=.45m다.

선반 상면은 바닥에서 120, 720, 1,320, 1,920mm 높이다. 기둥 안쪽 간격은 1,298×498mm이고 단 사이의 빈 높이는 545mm다. 보급 상자 두 개가 한 단에 나란히 들어간다. 높은 선반은 두 샘플 모두 벽면에 둔다. 시료 트레이는 작업대·수납장·카트에 별도로 올리고, 싱크대에서는 수조를 피해 배치한다. 팔레트 상면 Z=.15m에 박스 묶음을 얹거나 보급 상자를 가로로 두 개 배치하고 .40m씩 적층할 수 있다. 빈 공간을 가로지르는 단일 충돌 헐 대신 부재별 박스를 사용한다.

## 공유 표면과 오염

`M_LSP_Surface` 하나를 사용하는 Opaque·단면 재질이다. ImageGen 기본 낡음이 포함된 2048² 아틀라스와 기존 `ModularInteriorPreview/Textures/T_MI_DirtMask` 1024² 마스크를 사용한다. 연결된 실제 텍스처 샘플 노드는 2개이며 일반 가구와 시료 병 모두 투명 셰이딩을 쓰지 않는다. 작은 병은 탑다운에서 투명 내부보다 실루엣·뚜껑·라벨이 중요하므로 불투명 도장 표현으로 비용을 줄였다.

UV0는 4×4 아틀라스와 타일 내부 .025–.975 여백, UV1 `DirtUV`는 평면 미터/2 좌표다. UE 생성 라이트맵 UV는 UV2다. 활성 버텍스 색상 `SurfaceParams`는 R=금속성, G=거칠기, B=0, A=1이다. 추가 오염은 마스크로 색과 거칠기를 혼합하며 넓은 데칼이나 투명도 마스크를 사용하지 않는다.

| UE Custom Primitive Data 인덱스 | 값 | 기본값 |
|---:|---|---:|
| 0 | DirtStrength, 추가 오염 강도 | .35 |
| 1 | DirtScale, 반복 크기 | 1 |
| 2 | DirtOffsetU, 분포 위치 U | 0 |
| 3 | DirtOffsetV, 분포 위치 V | 0 |

## 원본 재생성과 UE 검증

저장소 루트에서 실행한다. Blender 4.5에서 처음 세 명령을 실행하면 원본, FBX, Blender 미리보기가 갱신된다. UE 패키지를 갱신하는 과정은 별도다. 마지막 두 명령은 저장된 UE 패키지를 새 에디터에서 읽고 검증 보고서를 갱신한다.

```powershell
& 'C:/Program Files/Blender Foundation/Blender 4.5/blender.exe' --factory-startup --background --python-exit-code 1 --python Tools/LabSupplyProps/build_props.py
& 'C:/Program Files/Blender Foundation/Blender 4.5/blender.exe' --factory-startup --background --python-exit-code 1 --python Tools/LabSupplyProps/validate_source.py
& 'C:/Program Files/Blender Foundation/Blender 4.5/blender.exe' --factory-startup --background --python-exit-code 1 --python Tools/LabSupplyProps/render_details.py
./Tools/LabSupplyProps/run_unreal.ps1 -Mode Assets
./Tools/LabSupplyProps/run_unreal.ps1 -Mode Map
```

UE 5.8.4에서 같은 이름의 FBX를 재임포트할 때는 임포트 노멀과 버텍스 색상 교체 설정을 사용한다. UV0과 UV1을 보존하고 라이트맵은 UV2에 생성한다. 자동 충돌 생성은 끈다. 임포트된 UCX에 해당하는 단순 충돌은 `model_manifest.json`의 상자 좌표를 cm로 바꿔 `KBoxElem`으로 저장했다. 재질과 텍스처는 임포트하지 않는다.

`build_review.py`는 저장된 렌더와 매니페스트에서 `Review.html`을 만들고 `audit_cleanup.py`는 파일과 보고서를 대조한다. 두 스크립트는 일반 Python 3에서 실행한다. 검토용 시트는 개별 확대율을 사용한다. 실척은 위 표와 공간 배치에서 확인할 수 있다.
