# 튜토리얼 지하 연구시설

Unreal 맵은 `/Game/Maps/TutorialResearchFacilityMap`이고 게임용 메시·재질·텍스처는 `/Game/Environment/TutorialResearchFacility`에 있다. 서쪽 상부 대기실의 PlayerStart에서 출발해 철제 계단을 내려가면 S자 복도가 직원 준비실, 연구실, 자재실을 지난다. 동쪽 계단이 반대편 상부 대기실로 이어진다.

[전체 Blender 장면](TutorialResearchFacility.blend)은 [건축](Architecture/Architecture.blend), [연구·생활 소품](Furnishings/Furnishings.blend), [계단·보안 설비](Access/Access.blend) 원본을 상대경로로 연결한다. 각 폴더의 `Models`에 피벗과 충돌체를 갖춘 개별 FBX가 있고, `Textures`와 `manifest.json`에는 메시별 전용 베이스 컬러와 UV·치수·재질 사양이 있다. 각 고유 메시에는 한 가지 재질과 한 장의 텍스처를 사용한다. 동일한 모듈을 여러 곳에 배치할 때는 메시를 인스턴스로 재사용한다.

건축 10종과 계단·보안 설비 6종에는 각 1024 × 1024 텍스처를, 연구·생활 소품 12종에는 각 512 × 512 텍스처를 쓴다. 계기판 눈금, 카드 리더 전면, 잎맥, 문짝처럼 고유한 그림이 필요한 부분에 UV를 넓게 배정했다. 평평한 옆면과 단순한 명암, 반복되는 작은 부품에는 좁은 영역을 사용했다. 미세 흠집과 물통의 수면·굴절광은 텍스처로 표현했다. [가구·생활 소품 12종](Previews/Furnishings.jpg) · [금고·전력 제어판·자재박스](Previews/SecurityProps.jpg)

## 조립 규격

S자 복도의 직선 구간에는 이동식 정비 카트와 철제 적재함을 벽 쪽에 놓았다. 자재실 안쪽은 철망과 출입문으로 나누고 연구실의 복도 측과 실험대 옆에는 장비를 양쪽에서 볼 수 있는 유리벽을 조립했다. [철망 보관구역](FenceKit/FenceKit.blend) · [유리벽과 연구 장비](GlassLab/GlassLab.blend)

중앙 복도 난간에서 3 m 아래의 하부 설비층을 내려다볼 수 있다. 바닥 위 0.48 m까지 물이 차 있고, 대형 천막 화물의 고박끈과 밸브 배관, 펌프가 수면 위로 드러난다. 2 m 난간 세 개가 복도와 맞닿은 가장자리를 막는다. 난간 위에는 캐릭터만 막는 충돌 영역이 이어진다. [하부 설비 원본](FloodKit/FloodKit.blend)

[천을 씌우고 고박한 대형 화물](Previews/FreightPallet.png) · [침수된 하부층](Previews/FloodOverlook.png) · [유리벽 연구구역](Previews/GlassLab.png) · [철망 보관구역](Previews/FenceStores.png)

북쪽을 보는 게임 카메라에 실내면이 보이는 후면 벽 두 구간은 높이 4.4 m로 확장했다. 높이 3.54 m에 대형 팬과 수평 덕트를 연결했다. 복도 바닥의 케이블 다발은 걸어서 가로지를 수 있고, 복도와 자재실의 고정 가스 배관은 옆으로 돌아가야 한다. [후면 벽의 환기 설비](Previews/ExhaustWall.png) · [바닥 전선](Previews/FloorCables.png) · [고정 가스 배관](Previews/FloorServices.png)

| 부재 | 치수와 접합 기준 |
| --- | --- |
| 바닥 | 2 × 2 m. 피벗은 윗면 중앙이고 윗면이 보행 높이 0이다. |
| 직선 벽·관찰창 | 높이 3 m, 두께 0.2 m. 벽 길이는 2 m와 1 m, 관찰창 길이는 2 m. 로컬 +X로 늘어서고 실내 쪽이 −Y다. |
| 안·바깥 코너 | 꼭짓점에서 두 방향으로 1 m씩 차지한다. 양끝이 1 m 격자에 맞고 조립 회전 단위는 90°다. |
| 보안문 | 문틀은 벽 두 칸에 해당하는 4 m, 중앙 개구부는 2 × 2.4 m. 문짝은 경첩 피벗을 가진 별도 메시다. |
| 철제 계단 | 로컬 +X로 4 m 진행하며 15단으로 2.4 m 오른다. 이후 길이 2 m의 평참이 전용 문틀에 닿는다. 난간과 보행용 경사 충돌체를 분리했다. |
| 계단 전용 문 | 상부 문턱 중심에서 좌우로 열린 폭은 1.84 m, 높이는 2.32 m다. 문짝은 문틀과 별도로 회전한다. |

서로 맞닿은 방에는 공유벽을 한 번만 배치한다. 계단실 측벽은 상부 바닥과 같은 높이인 2.4 m에서 끝난다. 출입문은 열린 상태이며 위에서 이동 경로를 볼 수 있게 천장을 열어 두었다. [조립 전경](Previews/FacilityOverview.png) · [계단 출입구](Previews/StairAccess.png)

## 코드로 다시 조립하기

[배치 입력](tutorial.json)은 중심선, 방의 경계, 문틀 위치, 집기 배치를 미터 단위로 기술한다. 평면 좌표 순서는 북쪽인 +X, 동쪽인 +Y다. 방의 집기 좌표는 각 방의 최소 X·Y 모서리를 기준으로 한다. `door_offset`은 복도에서 방을 볼 때 4 m 문틀이 시작되는 벽 접점까지의 거리다.

[조립 코드](../../../../Tools/TutorialResearchFacility/assemble_layout.py)는 2 m 바닥 칸을 채우고 외곽의 안·바깥 코너와 방의 문틀 자리를 예약한 다음 남은 벽을 2 m·1 m 모듈로 채운다. 중복 바닥, 대각선으로만 닿는 모서리, 공간이 부족한 문틀은 입력 오류로 처리한다. 다음 명령은 프로젝트 루트에서 실행한다.

```powershell
$trfEngine = 'C:/Program Files/Epic Games/UE_5.7/Engine'
$trfPython = "$trfEngine/Binaries/ThirdParty/Python3/Win64/python.exe"
$trfBlender = 'C:/Program Files/Blender Foundation/Blender 4.5/blender.exe'
& $trfPython Tools/TutorialResearchFacility/assemble_layout.py --output layout.json
& $trfBlender -b --factory-startup -P Tools/TutorialResearchFacility/assemble_blender.py -- --output facility.blend
```

[시드 생성기](../../../../Tools/TutorialResearchFacility/generate_variant.py)는 복도 길이와 꺾이는 방향, 방이 붙는 위치를 바꾼다. 문, 가구, 벽 조명은 방 방향에 맞춰 함께 회전한다. 같은 시드는 같은 평면을 만든다. 다음 예시는 시드 42를 Blender 장면과 편집 가능한 Unreal 맵으로 각각 저장한다. 새 시드를 Unreal에 저장할 때는 `TRF_MAP`에 새 맵 이름을 지정한다.

```powershell
& $trfPython Tools/TutorialResearchFacility/generate_variant.py --seed 42 --output variant42.json
& $trfBlender -b --factory-startup -P Tools/TutorialResearchFacility/assemble_blender.py -- --spec variant42.json --output variant42.blend
$env:TRF_SPEC = (Resolve-Path 'variant42.json').Path
$env:TRF_MAP = '/Game/Maps/TutorialVariant042'
$trfScript = (Resolve-Path 'Tools/TutorialResearchFacility/assemble_unreal.py').Path
$trfProject = (Resolve-Path 'TunaSweeper/TunaSweeper.uproject').Path
& "$trfEngine/Binaries/Win64/UnrealEditor-Cmd.exe" $trfProject -run=pythonscript "-script=$trfScript" '-EnablePlugins=PythonScriptPlugin,EditorScriptingUtilities' -unattended -nullrhi -nop4 -ddc=InstalledNoZenLocalFallback
```

[Unreal 조립기](../../../../Tools/TutorialResearchFacility/assemble_unreal.py)는 프로젝트의 기존 메시를 사용해 새 맵에 조명과 플레이어 시작점까지 배치한다. 기본 튜토리얼은 서쪽 계단에서 동쪽 계단까지 실제 프로젝트 캐릭터로 걸어 검증했다. [에셋·삼각형·충돌 명세](validation.json) · [보행·렌더링·시드 검증 결과](assembly_validation.json)
