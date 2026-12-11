# 튜토리얼 지하 연구시설

Unreal 맵은 `/Game/Maps/TutorialResearchFacilityMap`이고 게임용 메시·재질·텍스처는 `/Game/Environment/TutorialResearchFacility`에 있다. 서쪽 상부 대기실에서 계단을 내려가면 S자 복도가 직원 준비실, 생물 연구실, 서버·전력실, 관제실, 자재실, 의무실을 잇는다. 동쪽 계단을 오르면 대기실 너머의 흙바닥 탈출 홀로 이어진다.

시설 스크린샷은 각 줄의 왼쪽부터 전경·진입 계단·관제실, 서버 및 전력실·생물 작업대·의무실, 유리 연구구역·철망 창고·침수 설비층 순서다. [시설 주요 장면 720p 그리드](Previews/FacilityGrid720p.png) · [각 컷이 720p인 전체 그리드](Previews/FacilityGridFull.png)

[튜토리얼 키오스크](../TutorialEntry/TutorialEntryKiosk.blend)는 기지 지하실 해치 옆, 꽃무늬 벽 쪽 구석에 있다. 기지의 두더지가 처음 출구를 알려준 뒤 출구 통로를 지나면 선택창이 열린다. ‘예’를 고르면 두더지가 키오스크를 가리킨 뒤 튜토리얼로 안내한다. ‘아니요’를 고른 슬롯에서는 키오스크의 푸른 후광이 밝아지며, 나중에 단말에 직접 상호작용해 들어갈 수 있다. 튜토리얼에 들어간 뒤에는 후광이 은은해진다. 선택창은 `/Game/UI/Astra/WBP_TutorialChoice_GPT62Astra`의 디자이너에서 편집한다. [튜토리얼 진입과 귀환 720p 그리드](../TutorialEntry/Previews/TutorialGatewayGrid720p.png)

[전체 Blender 장면](TutorialResearchFacility.blend)은 각 설비와 소품의 편집 원본을 상대경로로 연결한다. 각 폴더의 `Models`에는 개별 FBX, `Textures`에는 메시별 전용 이미지, `manifest.json`에는 피벗·치수·재질·UV·충돌 사양이 있다. 고유 메시마다 재질 하나를 쓰며, 같은 모듈을 반복 배치할 때만 그 에셋을 재사용한다.

시설은 밝은 콘크리트와 청록색 도장 철판, 크림색 계기판으로 통일했다. 시설 모듈 68종은 20개 Blender 파일로 나뉜다. 화면 12개가 있는 관제실 모니터 벽과 조작대, 인쇄된 문서처럼 가까이서 구별할 부분에 UV 면적을 넓게 배정했다. 단순한 옆면과 반복되는 부품에는 좁은 영역을 쓴다. 기지의 키오스크는 본체와 발광 화면을 별도 슬롯으로 관리한다. [가구·생활 소품 12종](Previews/Furnishings.jpg) · [금고·전력 제어판·자재박스](Previews/SecurityProps.jpg)

튜토리얼 맵의 배치와 개미 동굴 맵의 반복 배치가 일부 메시를 함께 참조한다. 메시를 교체할 때는 원점과 결합 치수, 충돌체, 인스턴스용 재질 설정을 함께 확인한다. 배전반의 방전 위치는 `SparkTerminal`, 지휘석의 회전축과 좌면은 [지휘석 조립 명세](CommandJib/manifest.json)의 `rig` 항목을 따른다.

## 조립 규격

실제 게임 화면 네 컷에서 원심분리기실 문틀과 유리 칸막이의 접합부, 콘크리트와 흙바닥의 경계, 지휘석의 ‘앉기’와 상승 후 ‘내리기’를 확인할 수 있다. [720p 그리드](Previews/WallJibAndJunctions720p.png) · [각 컷이 720p인 원본](Previews/WallJibAndJunctionsFull.png)

관제실은 12 × 12 m로 서버·전력실 또는 의무실 한 곳의 세 배 면적이다. 정면에는 4열 3단 모니터가 있고, 3인용 콘솔 두 줄과 여섯 좌석이 화면을 향한다. 뒷벽에 고정된 지휘석은 좌면 높이 48 cm에서 대기한다. 옆에서 ‘앉기’를 선택하면 크레인 팔이 탑승자를 205 cm까지 들어 올린다. 정상에서 나타나는 X ‘내리기’를 누르면 같은 궤도로 하강한 뒤 바닥에서 걸어 나올 수 있다. 모니터 양옆에 검은 서버랙을 한 대씩 두고 입구 반대쪽 벽에 네 대를 나란히 붙였다. 측면 통로가 출입문에서 화면 앞과 랙 정비 공간까지 이어진다. 시드가 바뀌면 화면·콘솔·좌석·출입 동선이 방과 함께 회전한다. [관제실 전경](Previews/UnrealControlRoom.png) · [모니터 벽](Previews/UnrealControlGrid.png) · [지휘석](Previews/CommandJib.png) · [지휘석 눈높이에서 본 모니터](Previews/CommanderView.png) · [관제실 주요 장면 720p 그리드](Previews/ControlRoomGrid720p.png) · [각 컷이 720p인 원본 그리드](Previews/ControlRoomGridFull.png)

유리벽 생물 연구실에는 50 cm 무광 회백색 타일을, 서버·전력실과 의무실에는 25 cm 유광 타일을 깔았다. 작은 타일은 1 m마다 청록빛 포인트 무늬가 이어지므로 모듈 회전을 고정한다. 복도는 폭 2 m의 콘크리트 판을 돌려 배치해 표면 결을 바꾼다. 타일 모서리와 줄눈에는 전용 노멀·러프니스 맵을 쓴다. 노멀 원본은 OpenGL +Y이며 Unreal 임포트에서 녹색 채널을 뒤집는다. 점검 덮개와 난간 앞 6 m 배수구의 보행면은 바로 아래 콘크리트 판이 지지한다. [연구실 문턱](Previews/UnrealLabThreshold.png) · [게임 카메라 거리](Previews/UnrealFloorPlay.png)

서버·전력실의 랙과 배전반은 청록 조명 아래 두고, 의무실의 진찰대와 가림막에는 살구색 조명을 비췄다. 생물 연구실의 현미경 작업대는 연녹색 벽등으로 구분한다. 책상 위에는 펜과 어긋난 문서철을, 의자 옆에는 가장자리가 들린 낱장 서류를 배치했다. 복도 벽등은 직선과 꺾임, 문 앞 단말, 침수층 난간을 향해 각각 조사각과 도달 거리를 갖는다. 벽 밖의 빈 공간은 검은색이다. [서버·전력실](Previews/UnrealSystems.png) · [의무실](Previews/UnrealClinic.png) · [생물 작업대](Previews/BioWorkstation.png) · [복도 조명](Previews/UnrealCorridor.png) · [흩어진 서류와 업무 폴더](Previews/OfficeClutter.png) · [세 방의 조명 비교](Previews/RoomLighting.png)

S자 복도의 직선 구간에는 이동식 정비 카트와 철제 적재함을 벽 쪽에 놓았다. 자재실 안쪽은 철망과 출입문으로 나누고 연구실의 복도 측과 실험대 옆에는 장비를 양쪽에서 볼 수 있는 유리벽을 조립했다. [철망 보관구역](FenceKit/FenceKit.blend) · [유리벽과 연구 장비](GlassLab/GlassLab.blend)

서버·전력실의 책상 옆 벽에는 문이 열린 배전반이 있다. 네 가닥의 전선이 서로 다른 길이로 늘어지고, 노출된 단자에서 짧은 불꽃이 불규칙하게 튄다. 스파크 액터는 메시의 `SparkTerminal` 소켓에 붙어 시드 배치나 에디터에서 배전반을 옮길 때도 단자를 따라간다. [게임 화면 720p 그리드](Previews/OpenPanelGrid720p.png) · [스파크 재생 영상](Previews/OpenPanelSparks.mp4)

중앙 복도 난간에서 3 m 아래의 하부 설비층을 내려다볼 수 있다. 바닥 위 0.48 m까지 물이 차 있고, 대형 천막 화물의 고박끈과 밸브 배관, 펌프가 수면 위로 드러난다. 2 m 난간 세 개가 복도와 맞닿은 가장자리를 막는다. 난간 위에는 캐릭터만 막는 충돌 영역이 이어진다. [하부 설비 원본](FloodKit/FloodKit.blend)

[천을 씌우고 고박한 대형 화물](Previews/FreightPallet.png) · [침수된 하부층](Previews/FloodOverlook.png) · [유리벽 연구구역](Previews/GlassLab.png) · [철망 보관구역](Previews/FenceStores.png)

북쪽을 보는 게임 카메라에 실내면이 보이는 후면 벽 두 구간은 높이 4.4 m로 확장했다. 높이 3.54 m에 대형 팬과 수평 덕트를 연결했다. 복도 바닥의 케이블 다발은 걸어서 가로지를 수 있고, 복도와 자재실의 고정 가스 배관은 옆으로 돌아가야 한다. [후면 벽의 환기 설비](Previews/ExhaustWall.png) · [바닥 전선](Previews/FloorCables.png) · [고정 가스 배관](Previews/FloorServices.png)

바닥 전선은 느슨한 여유분이 한쪽에 고인 모양, 설비 쪽으로 돌아가는 모양, 여러 가닥이 비스듬히 모이는 모양 세 가지다. 기본 맵에는 복도 세 곳과 생물 연구실·서버 전력실·관제실에 하나씩 놓였다. 모두 바닥 위로 걸어서 건널 수 있다. [게임 화면 720p 그리드](Previews/FloorCablesGrid720p.png) · [각 컷이 720p인 원본](Previews/FloorCablesGridFull.png)

| 부재 | 치수와 접합 기준 |
| --- | --- |
| 바닥 | 2 × 2 m. 피벗은 윗면 중앙이고 윗면이 보행 높이 0이다. |
| 직선 벽·관찰창 | 높이 3 m, 두께 0.2 m. 벽 길이는 2 m와 1 m, 관찰창 길이는 2 m. 로컬 +X로 늘어서고 실내 쪽이 −Y다. |
| 안·바깥 코너 | 꼭짓점에서 두 방향으로 1 m씩 차지한다. 양끝이 1 m 격자에 맞고 조립 회전 단위는 90°다. |
| 보안문 | 문틀은 벽 두 칸에 해당하는 4 m, 중앙 개구부는 2 × 2.4 m. 문짝은 경첩 피벗을 가진 별도 메시다. |
| 철제 계단 | 로컬 +X로 4 m 진행하며 15단으로 2.4 m 오른다. 이후 길이 2 m의 평참이 전용 문틀에 닿는다. 난간과 보행용 경사 충돌체를 분리했다. |
| 계단 전용 문 | 상부 문턱 중심에서 좌우로 열린 폭은 1.84 m, 높이는 2.32 m다. 문짝은 문틀과 별도로 회전한다. |

서로 맞닿은 방에는 공유벽을 한 번만 배치한다. 계단실 측벽은 상부 바닥과 같은 높이인 2.4 m에서 끝난다. 출입문은 열린 상태이며 위에서 이동 경로를 볼 수 있게 천장을 열어 두었다. [조립 전경](Previews/FacilityOverview.png) · [계단 출입구](Previews/StairAccess.png)

탈출 홀은 마지막 대기실과 같은 높이에 있는 16 × 12 m 굴착 공간이다. 입구의 흙바닥은 폭 20 cm인 콘크리트 턱의 바깥 모서리에 같은 높이로 맞댄다. 가장자리를 암반 단면과 흙막이로 감싸고 중앙은 걸어서 가로지를 수 있게 비워 두었다. 가장자리가 부드러운 5,400 K 스포트라이트가 녹색 연막을 비춘다. 월드 아웃라이너의 `TutorialResearchFacility/ExtractionHall/Tutorial_ExtractionPoint`에서 탈출 범위와 대기 시간을 편집할 수 있다. [게임 화면](Previews/ExtractionHall.png) · [굴착 지형과 흙막이 Blender 원본](Excavation/Excavation.blend)

## 코드로 다시 조립하기

[배치 입력](tutorial.json)은 중심선, 방의 경계, 문틀 위치, 집기 배치를 미터 단위로 기술한다. 평면 좌표 순서는 북쪽인 +X, 동쪽인 +Y다. 방의 집기 좌표는 각 방의 최소 X·Y 모서리를 기준으로 한다. `door_offset`은 복도에서 방을 볼 때 4 m 문틀이 시작되는 벽 접점까지의 거리다.

[조립 코드](../../../../Tools/TutorialResearchFacility/assemble_layout.py)는 2 m 바닥 칸을 채우고 외곽의 안·바깥 코너와 방의 문틀 자리를 예약한 다음 남은 벽을 2 m·1 m 모듈로 채운다. 중복 바닥, 대각선으로만 닿는 모서리, 공간이 부족한 문틀은 입력 오류로 처리한다. 다음 명령은 프로젝트 루트에서 실행한다.

```powershell
$trfEngine = 'C:/Program Files/Epic Games/UE_5.8/Engine'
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

[Unreal 조립기](../../../../Tools/TutorialResearchFacility/assemble_unreal.py)는 프로젝트 메시를 사용해 새 맵에 조명, 플레이어 시작점, 탈출 지점을 배치한다. 기본 튜토리얼 보행 검증은 서쪽 대기실에서 출발해 마지막 계단과 흙바닥 홀을 지나 연막 중심에서 끝난다. [에셋·삼각형·충돌 명세](validation.json) · [보행·렌더링·시드 검증 결과](assembly_validation.json)
