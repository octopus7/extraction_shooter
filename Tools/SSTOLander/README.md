# SSTO 검증

평원 착륙선 R01의 전장은 24.55m, 날개 폭은 19.57m, 착륙 상태의 높이는 8.75m다. 앞유리는 기수를 감싸며 양쪽 끝이 어깨 쪽으로 올라간다. 흰 동체와 날개가 하나의 곡면으로 이어지고 흑연색 방열판이 기수에서 하부로 연결된다. 선체 로컬 +X가 기수, -Y가 좌현이다. [기체 4면도](../../TunaSweeper/SourceArt/Environment/SSTO_Lander/Previews/SSTO_FourViews.png) · [편집용 Blender 원본](../../TunaSweeper/SourceArt/Environment/SSTO_Lander/SSTO_Lander.blend)

평원맵 중앙의 `TS_Plains_SSTOLander`는 항상 표시되는 선체·바닥·설비 10개와 상부 디졸브 대상 3개로 구성한다. 상부 ChildActor의 VerticalOcclusionReveal 컴포넌트가 기존 마스크를 사용하며, 재질 인스턴스의 배색을 유지한다. `M_SSTO_VerticalReveal`은 기존 `M_OcclusionVerticalRevealMasked`의 opacity 그래프를 복제하고 외관 매개변수만 추가한 재질이다.

FBX를 다시 가져올 때는 공통 원점과 원본 노멀·탄젠트, UV, FBX의 재질 슬롯 순서를 유지한다. `MI_SSTO_Ceramic`과 `MI_SSTO_Heat`는 `CeramicPlates` 매개변수로 같은 4K 패널 텍스처를 사용한다. 세 착륙 다리와 계단의 높이는 평원 지면에 맞춰 각 컴포넌트에서 조정한다.

객실 바닥은 선체 기준 높이 289cm다. 중앙 통로 폭은 190cm, 두 조종석 사이의 폭은 132cm다. 엔딩 단말기는 우현, 참치 보관함은 좌현 뒤쪽에서 통로를 바라본다. 두 장치는 맵에 배치한 상호작용 액터이며, 기체 원본에는 각 장치의 설치 공간과 바닥 표시가 있다.

좌현 계단 아래의 `TS_Plains_SSTO_Entry`와 객실 해치 안쪽의 `TS_Plains_SSTO_Exit`를 연결한다. 도착 지점은 바닥 좌표이며 실제 플레이어 캡슐의 높이·충돌·지면 지지를 검사한다. 기존 플레이어와 컨트롤러를 유지한다. UI 문구는 `ui.interaction.ssto_enter`, `ui.interaction.ssto_exit`로 조회한다.

UE 5.8에서 다음 명령으로 검사한다. 에디터는 명시된 프로젝트로 숨김 실행되며, 캐시 쓰기 권한이 필요하다.

```powershell
./Tools/SSTOLander/run_verify.ps1
./Tools/SSTOLander/run_review.ps1 -Mode Runtime
./Tools/SSTOLander/run_review.ps1 -Mode Capture
./Tools/SSTOLander/verify_ending.ps1
./Tools/SSTOLander/verify_ending.ps1 -RecordFilm
```

- 저장된 맵의 메시·재질·경계와 Pawn 캡슐 통로를 검사한다. 기체의 해치와 착륙 장치 기준점은 `Manifests/SSTO_Lander.json`에, 실제 지면에 맞춘 계단과 세 다리의 접점, 승하차 위치, 양쪽 장치의 위치·방향과 접근 경로는 `Manifests/SSTO_Placement.json`에 기록한다.
- Runtime: SIE의 테스트용 관전자 제한을 해제하고 게임 캐릭터를 제어해 실제 상호작용으로 두 번 왕복한다. 기존 컴포넌트의 틱이 배색을 보존한 MID에 활성화·절단 높이·디졸브 폭을 전달하는지 확인한다.
- 평원맵에서 외관, 앞유리 근접 화면, 상부 디졸브가 적용된 객실을 촬영한다.
- 엔딩 PIE 검사는 별도 슬롯에서 승선한 뒤 중앙 통로를 따라 각 장치 전면까지 플레이어 캡슐을 통과시킨다. 보관함 열기·아이템 이동과 기존 두 엔딩의 상호작용을 확인한다.
- `-RecordFilm`은 별도 UE 프로세스에서 30fps로 진 엔딩을 촬영하고 같은 시계로 오프라인 오디오 믹서를 구동한다. `TunaSweeper/Saved/SSTOEndingAutomation/Saved/SSTOEnding/Film`의 각 촬영 폴더에 프레임과 스테레오 `Ending.wav`를 저장한다. 각 JPEG 파일명은 단말기 상호작용 후 지난 밀리초다. 독백은 실제 읽기 시간을 사용하므로 영상 변환 시 파일명 기준으로 프레임을 선택한다. 화면 앞부분을 자르면 오디오도 같은 길이만큼 자른다. 독백이 완전히 보일 때 녹음을 마치므로 영상 끝까지 남은 구간은 무음으로 둔다.

검증·캡처는 에셋 패키지를 저장하지 않으며 전후 해시를 비교한다. 결과는 `TunaSweeper/Saved/SSTOLander_20261003`에 기록된다. 원본 FBX·GLB·배치 명세와 리뷰 이미지는 `TunaSweeper/SourceArt/Environment/SSTO_Lander`에 있다. 원본과 UE 빌드에서 제거된 미세 삼각형 수를 명세에 구분해 기록한다. 일회성 모델·에셋 생성 경로는 최종 소스에 포함하지 않는다.

## 진 엔딩 기구부

평원에 놓인 기체는 열린 채로 두고 연출용 기체에만 수납부가 열린 하부 선체, 8단 계단, 좌우 난간, 문턱과 수납부, 회전 덮개, 곡면 압력문을 적용한다. [수납부 치수](../../TunaSweeper/SourceArt/Environment/SSTO_TrueEnding/Mechanisms/SSTO_LaunchMechanisms.json)와 [압력문 치수](../../TunaSweeper/SourceArt/Environment/SSTO_TrueEnding/SM_SSTO_CinematicHatch.json)는 평원 기체와 같은 원점을 사용한다.

첫 컷에서 난간이 포개지며 계단이 들린다. 2.45초에 반대편 고정 카메라로 전환해 계단이 문턱 아래로 들어가는 마지막 구간을 보여준다. 3.72초에 계단 수납이 끝나면 하부 덮개가 닫히고, 압력문이 세워진 뒤 문턱과 덮개가 함께 77cm 안으로 들어간다. 5.4초부터 앞뒤 네 분사구로 부양하고, 기수를 세운 뒤 후방 쌍발 노즐로 상승한다.

## 진 엔딩 사운드

[48 kHz 스테레오 원본](../../TunaSweeper/SourceArt/Audio/SSTO/SW_SSTO_TrueEnding.wav)을 `/Game/Audio/SSTO/SW_SSTO_TrueEnding`으로 가져온다. 압축 설정은 PCM, 로딩 방식은 Force Inline이며 반복하지 않는다. 게임이 멈춘 동안에도 재생하도록 연출용 오디오 컴포넌트에서 첫 컷과 동시에 시작한다. 기구부와 이륙의 박자, 고도별 감쇠는 이 고정 길이 음원에 들어 있다. 비행 시간표를 바꾸면 아래 기준점에 맞춰 음원과 녹화 검사도 함께 조정한다.

| 첫 컷 기준 | 소리 |
| --- | --- |
| 0.08~2.45초 | 양쪽 난간의 핀 해제, 모터와 계단을 들어 올리는 구동음 |
| 2.45~3.72초 | 레일을 따라 들어가는 발판과 수납 끝의 걸림음 |
| 2.65~5.34초 | 압력문 회전, 하부 덮개와 문턱의 밀착, 공기가 빠지고 잠금쇠가 걸리는 소리 |
| 5.2~8.75초 | 하부 분사구의 점화와 지면을 치는 분사음 |
| 8.75~18.45초 | 기체가 서고 고도가 오르면서 먼저 고역이 줄고 저역의 울림까지 사라짐 |
| 18.45초 이후 | 궤도 진입 시 오디오 컴포넌트를 정지한다. 마지막 암전부터 독백이 끝날 때까지 게임 사운드 믹스를 음소거하고 연출을 해제할 때 복구한다. |
