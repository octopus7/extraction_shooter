# CottageInteriors

[기지 맵](../../TunaSweeper/Content/Maps/BunkerMap.umap)의 각 방에 새 가구와 소품 28종을 31개 배치했다. 아웃라이너에서 `Cottage_`를 검색하거나 각 방의 `Cottage` 폴더를 열면 찾을 수 있다. 겹치는 기존 가구 21개는 원래 위치에 보존하고 에디터 표시와 게임 표시, 충돌을 껐다. 침대와 곰인형, 작업실 스툴은 그대로 두었다.

기존 가구의 중심과 방 방향에 맞춰 바닥 높이, 상판 높이와 벽 간격을 조정했다. 스툴은 식탁 양쪽에, 수납장과 수건은 침실과 세탁실에 배치했다. 퀘스트 냄비와 촛대는 기존 액터를 유지해 새 화구와 협탁에 맞췄다. 찻잔과 접시 등 7개 소품은 높이만 조정했다. [배치 기록](../../TunaSweeper/SourceArt/Environment/CottageInteriors/room_placement_validation.json)에 숨긴 액터와 옮긴 소품의 전후 좌표가 있다.

- [기지 전경](../../TunaSweeper/SourceArt/Environment/CottageInteriors/Previews/Room_Overview.png)과 `Previews/Room_*.png`는 저장된 기지 맵을 UE 5.8에서 촬영한 화면이다. `capture_rooms.py`는 촬영 중에만 전력 복구 후 조명을 표시하고 레벨을 저장하지 않는다.
- `verify_rooms.py`는 배치, 표시, 충돌 상태를 다시 읽고 반경 34cm, 반높이 88cm의 플레이어 캡슐로 진입 경로 8곳을 검사한다. 열린 문을 가정해 미닫이문 액터를 검사에서 제외한다.

[별도 쇼케이스](../../TunaSweeper/Content/Environment/Bunker/CottageInteriors/Maps/L_CottageInteriors_Showcase.umap)는 `/Game/Environment/Bunker/CottageInteriors`에 있다. 기존 `InteriorAdditions`의 크기와 피벗을 기준으로 새 메시를 만들고 기존 쇼케이스와 같은 위치, 회전, 배율로 배치했다. 침대 자리는 비워 두었고 곰인형은 포함하지 않았다. 개요 카메라는 같은 위치에서 전시 중앙을 향한다. 디렉셔널 라이트는 `Showcase_Key` 하나이며 Source Angle은 45°다.

| 묶음 | 수량 | 구성 |
| --- | ---: | --- |
| Kitchen | 10 | 냉장고, 싱크대, 오븐 레인지, 수납 선반, 양념통 세트, 전기 주전자, 냄비, 냅킨, 커튼 달린 창문, 우유통 |
| BathroomLaundry | 8 | 세탁기, 세탁기 선반, 빨래 바구니, 좌변기, 욕조, 세면대, 수건 더미, 세제 세트 |
| Furniture | 10 | 식탁, 스툴, 소파, 커피 테이블, 협탁, 탁상등, 수납장, 원형 러그, 타원형 러그, 방석 |

[원본 폴더](../../TunaSweeper/SourceArt/Environment/CottageInteriors)에는 텍스처를 내장한 Blender 파일 3개와 개별 FBX가 있다. `References`와 `Textures`에 이미지 생성으로 만든 시안과 텍스처 원본, 프롬프트를 보관한다.

- [Cottage.png](../../TunaSweeper/SourceArt/Environment/CottageInteriors/Previews/Cottage.png)는 실척 모델의 조합을 보여 주는 Blender 렌더다. 받침대와 벽면은 촬영용이다. 세탁기와 전용 선반은 같은 위치와 방향에 놓으면 맞물린다.
- `Previews`의 묶음별 그림은 각 물체가 잘 보이도록 개별 크기를 조정했다. `UE_*.png`는 저장된 쇼케이스에서 촬영한 언리얼 화면이다.

## Blender 4.5에서 다시 만들기

저장소 루트에서 실행한다. `build.py`는 해당 묶음의 Blender 파일, FBX, 명세와 미리보기를 갱신한다. 묶음 이름 뒤에 `--draft`를 붙이면 `Saved/CottageInteriors`에 미리보기만 만든다.

```powershell
$blender = 'C:/Program Files/Blender Foundation/Blender 4.5/blender.exe'
foreach ($group in 'Kitchen','BathroomLaundry','Furniture') {
    & $blender -b --factory-startup --python-exit-code 1 -P Tools/CottageInteriors/build.py -- $group
    if ($LASTEXITCODE -ne 0) { throw $group }
}
& $blender -b --factory-startup --python-exit-code 1 -P Tools/CottageInteriors/verify_fbx.py
& $blender -b --factory-startup --python-exit-code 1 -P Tools/CottageInteriors/render_rooms.py
```

`verify_fbx.py`는 FBX를 다시 열어 치수, 면 방향, UV, 정점 색상, 충돌 형상을 검사하고 `model_manifest.json`과 `fbx_validation.json`을 작성한다.

## 언리얼에서 확인하기

Blender 작업은 언리얼 패키지를 자동으로 갱신하지 않는다. UE 5.8에서 다시 임포트할 때는 FBX의 UCX 충돌, `Import Normals and Tangents`, 정점 색상 `Replace`를 사용한다. UV0은 4×4 아틀라스, UV1은 라이트맵용이다. 공용 머티리얼 `M_Cottage_Surface`는 정점 색상 R을 금속성에, G를 거칠기에 연결한다.

`verify_unreal.py`는 원본과 새 레벨을 차례로 로드하므로 별도 UE 5.8 Python 명령렛에서 실행한다. PythonScriptPlugin, EditorScriptingUtilities, GeometryScripting이 필요하다. 배치, 조명, 메시의 바운드와 렌더 데이터, 충돌 및 머티리얼 검사 결과가 `unreal_reload_validation.json`에 기록된다. `capture.py`는 별도의 무인 오프스크린 에디터에서만 실행하며 촬영용 카메라와 그림자 샘플 설정은 맵에 저장하지 않는다.
