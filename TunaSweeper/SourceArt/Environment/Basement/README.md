# 지하 시설 모듈과 사격장

레벨: `/Game/Environment/Basement/Maps/L_Basement`

사다리실에서 북쪽(+X)으로 가면 사격장이 있고 동·서·남쪽에는 시설 확장용 통로가 있다. 통로와 방 입구에는 문·문틀·문턱·천장이 없다. 바닥 중앙의 참치 문양과 노란 화살표에서 사격장 방향을 확인할 수 있다. 전용 사다리 `SM_Basement_ServiceLadder` 아래의 메시 없는 `Hub_TravelToBunker`가 200cm 안에서 기지로 연결된다. 상호작용은 `ui.interaction.travel` 키를 사용하고, 목적지 `Bunker`의 맵 및 전환 연출은 기존 중앙 설정을 따른다. 사다리와 이동 액터, 옆의 디버그 보급 액터는 모두 `ROOT_LadderHub`에 연결된다. 상부 발판은 배치하지 않았다. 별도 `L_Facility_Basement` 샘플의 공용 에셋은 유지했다.

## 현행 환경 모델

해양 연구 시설을 테마로 한 환경 메시 37종의 편집 원본은 `Pelagic/`에 있다. 각 폴더의 Blender 파일에는 원점 피벗을 유지한 원본과 배치 확인용 인스턴스가 있다. `Models/`에는 메시별 GLB를, `manifest.json`에는 각 파일의 형상 정보와 SHA-256을 보관한다.

| 편집 원본 | 메시 수 | 구성 |
| --- | ---: | --- |
| [Hub.blend](Pelagic/Hub/Hub.blend) | 9 | 사다리실·통로 공용 벽, 바닥, 양쪽 코너, 모서리 채움, 끝벽 |
| [Gallery.blend](Pelagic/Gallery/Gallery.blend) | 6 | 사격장 외곽, 바닥과 다섯 사로의 선, 후면 패널, 표적 받침 |
| [Stations.blend](Pelagic/Stations/Stations.blend) | 11 | 책상, 칸막이, 수납 가구와 소품 |
| [Outfit.blend](Pelagic/Outfit/Outfit.blend) | 11 | 사다리, 바닥 문양과 유도선, 조명, 배관, 표지, 모니터, 진열대 |

UE에서 공용 도장 재질 `M_Pelagic_Enamel`은 버텍스 색에 콘크리트의 미세한 명암을 더한다. 발광부는 `M_Pelagic_Lens`를 쓴다. 모니터의 두 번째 슬롯에는 기존 화면 재질 `MI_Range_Props`를 연결했다. 사로별 드론 BP와 진열 소품, 삼각형 표시, 화면 그림은 유지했다. 바닥 문양과 조명 등 추가 배치는 [placement.json](Pelagic/placement.json), 전체 임포트 경로는 [source_references.json](source_references.json)에서 확인할 수 있다.

[플레이 시점](Previews/UE_Basement_RangeGameplay.png) · [사다리실](Previews/UE_Basement_Hub.png) · [전체 배치](Previews/UE_Basement_Overview.png) · [모니터 확대](RangeMonitor/Previews/UE_Basement_Range.png)

## 연습용 드론 표적

- `Target_01`~`Target_05`의 몸/머리 방어 등급은 각각 **맨몸(0) / 1 / 2 / 3 / 4**다. BP 기본값 및 각 배치 인스턴스의 `Practice Dummy > Armor`에서 `Body Armor Tier`, `Head Armor Tier`를 독립적으로 조절한다. 0은 해당 장비 해제다.
- 등급별 실제 방어구 아이템의 방어력·관통 계산을 사용하며, 현재 플레이어와 적처럼 두 부위의 유효 방어력을 합산한다. `RangeTarget/placement.json`이 배치 등급을 기록하고, `Tools/Basement/verify_target_armor.py`가 저장 맵과 PIE의 장착 아이템·피해·체력·회복을 검증한다. 결과는 `target_armor_validation.json`에 저장한다.

`/Game/Environment/Basement/Range/Blueprints/BP_RangePracticeTarget`은 `ATunaSweeperShootingPracticeDummyActor`를 상속한다. 레벨의 `Target_01`~`05`는 이 BP 인스턴스이며, `ROOT_Range`에 연결되어 방과 함께 이동·회전한다.

- 원래 토끼 얼굴과 전면 과녁판을 드론 전면 광학 센서로 교체했다. 머리 위에는 원래 높이 54.09cm의 절반인 27.05cm 토끼 귀 두 개를 다시 붙였다. 귀 밑면은 Z=125cm, 끝은 Z=152.05cm이며, 짧고 둥근 비율과 기존 흰색·청회색 아틀라스를 유지한다. 몸체와 다리는 변경하지 않았다.
- `BodyMesh`: 몸체·다리의 일반 피격 부위. `HeadMesh`: 중앙·보조 렌즈와 짧은 귀 두 개. `HeadshotPlateMesh`: 렌즈를 감싸는 사각 센서 하우징. 두 헤드 컴포넌트는 부모 클래스의 헤드 판정을 사용한다.
- 센서를 조준한 투사체가 같은 표적의 센서에 실제 명중하면 기존 공통 헤드샷 배율(현재 2배)을 적용한다. 단순히 센서에 우연히 맞은 경우는 부모 클래스 규칙대로 처리한다.
- 체력 100, 최저 체력 1, 초당 50 회복(최대 회복 시간 2초), 화면 공간 체력바를 상속한다. 체력바는 짧은 귀와 겹치지 않게 Z=180cm에 배치했다.
- `RangeTarget/RangePracticeTarget.blend`와 `RangeTarget/Models/`에 편집 원본과 부위별 GLB를 보관한다. `RangeTarget/mesh_manifest.json`에 메시·부위별 재질·범위 정보를 기록했다. `Range/Assets/GLB/SM_RobotTarget.glb`는 수정 전 원본 보관용이며 레벨 표적에서는 사용하지 않는다.
- 센서의 전용 재질은 부모의 디버그 색상 파라미터를 사용하지 않으므로 PIE에서도 드론 외형을 유지한다.

## 디버깅용 무기고

`WeaponRack_001`은 `/Game/Blueprints/Debug/BP_DebugArmory` 인스턴스다. `SM_WeaponRack` 메시와 `ROOT_Range` 부모 관계를 유지하며 현재 오른쪽 벽 UE (1528, 855, 0), yaw 180°에 배치했다. 개발 빌드에서는 200cm 안에서 **무기고** 상호작용으로 창을 열어 무기(근접 무기·부착물 포함), 탄약, 보호장비(머리·몸통·얼굴·귀)를 선택하고 1~999개씩 무료로 지급받을 수 있다. 재고나 비용은 없으며 가방·음식·재료·화폐·설계도는 목록에서 제외한다. 지급 아이템은 인벤토리에 들어가며 공간이 부족하면 요청 전체를 취소한다.

좌우 벽의 무기고·진열 총기·상자/소품과 캐비닛·드럼통·케이블 릴 총 22개는 양쪽 위치를 맞바꾸고 각각 180° 회전했다. 새 오른쪽 상자들은 140cm 접근 통로 밖으로 정렬했다. `side_furniture_placement.json`에 이동 전후 좌표·회전·메시·충돌·부모 관계를 기록하며, `verify_stations.py`는 배치와 무기고까지의 추가 접근 경로를 검증한다.

Shipping에서는 선반 메시와 충돌만 남는다. 상호작용 컴포넌트/마커가 제거되고, 상호작용 후보·무기고 창·카탈로그·직접 지급 함수도 각각 차단한다. BP에서 표시 설정을 바꿔 Shipping 차단을 해제할 수 없다. 창 상태는 저장하지 않으며 지급된 아이템은 기존 인벤토리 저장 규칙을 따른다.

`Tools/Basement/verify_armory.py`가 저장 BP·메시·상호작용 키·배치를 확인한다. 네이티브 `TunaSweeper.DebugArmory.InteractionAndSupply` 자동화는 실제 상호작용과 UI, 무료 지급, 수량/종류 제한, 공간 부족 시 원상 복구, 거리·사망·탑승·닫기 검증을 수행한다.

## 사격대와 안전 칸막이

컨트롤 모니터는 현재 표적 수와 같은 `01 READY`~`05 READY` 다섯 줄을 표시한다. 기존 Props 아틀라스의 512×512 screen 영역에서 BaseColor와 Emissive만 갱신했으며 다른 가구 영역·Normal·ORM은 유지했다. 이는 실시간 상태 UI가 아닌 모델의 정적 화면 그림이다. `RangeMonitor/`에 화면 원본·생성 프롬프트·영역별 무변경 해시와 확대 캡처를 보관한다. `verify_monitor.py`는 실제 표적 수와 표시 행 수, 저장 재질의 두 텍스처 연결을 검사한다.

사격장 내부는 폭 14.3m, 깊이 11.6m다. 오른쪽(UE +Y)에 다섯 번째 사로 210cm와 별도 이동 공간 140cm가 있다. 이 통로로 사격대 옆을 돌아 표적 앞까지 걸어갈 수 있다. 바닥에 통합한 다섯 사로의 안내선 위에는 각각 노란 삼각형을 놓았다. 삼각형의 폭은 약 45cm이고 꼭짓점이 표적(+X)을 향한다. 공용 256×256 투명 PNG·마스크 재질·충돌 없는 평면 메시를 재사용하며 `RangeMarkers/`에 원본과 배치·검증 정보를 보관한다. 방 외곽과 우측 이동 공간 치수는 `RangeExpansion/layout_manifest.json`에 있다.

`FiringBench_001`~`005`는 표적 01~05와 중심을 맞춘 5개 사수 자리다. 사로 간격은 210cm이며, `LanePartition_001`~`004`가 사수 사이를 구획한다. 칸막이는 높이 170cm, 받침 포함 길이 110cm인 독립 메시다. 중심을 원본 Y=-4.09m에 두어 사수가 서는 자리만 보호한다. 받침과 테이블 사이에는 8cm를 띄웠고 입구 쪽 패널은 받침 끝에서 9.8cm 안쪽으로 물렸다. 탄환과 캐릭터 충돌을 모두 유지한다.

사격대 위 장식 탄약 상자 `AmmoBox_001`~`003`은 렌더링을 유지하되 인스턴스 컴포넌트를 `NoCollision`으로 설정하고 overlap도 끈다. 탄환·조준 및 캐릭터 충돌에 관여하지 않는다. 공유 `SM_AmmoBox` 메시와 다른 위치의 상자, 사격대·칸막이 충돌은 유지한다.

모니터 `ControlConsole_001`은 왼쪽 전용 책상 `RangeControlDesk_001`에 연결되어 책상을 옮기면 함께 이동한다. 책상은 기존 사격대와 같은 높이 93.5cm, 폭 120cm이며 공유 재질을 사용한다. 사로 뒤쪽에는 116cm 깊이의 진입 통로가 남는다. 칸막이·사격대는 각각 이동할 수 있고 모두 `ROOT_Range`에 속한다.

최신 사격대 배치는 `RangeStations/placement_manifest.json`을 참고한다. `Tools/Basement/verify_stations.py`를 별도 렌더 에디터의 `-ExecutePythonScript`로 실행하면 저장된 레벨의 10개 사로 진입 경로와 7개 표적 접근 경로, 무기고 접근, 5개 사격 시야, 칸막이 충돌, 테이블 구간 24개 투시선과 8cm 이격, 표적 정렬과 모니터 받침을 검사한다.

## 이동과 확장

- Outliner `Basement/` 아래의 `ROOT_Range`, `ROOT_LadderHub`, 각 통로 `ROOT_*`를 이동하면 연결된 자식 액터가 함께 이동한다. 공유 Static Mesh를 사용하므로 개별 부품도 교체할 수 있다.
- `ROOT_Connector_East`, `ROOT_Connector_West`, `ROOT_Connector_South`는 끝단의 바닥 중앙 스냅 기준이다. 초기 UE 좌표는 각각 (0, 960, 0), (0, -960, 0), (-800, 0, 0)cm다. 새 시설 바닥의 Z=0과 출입구 중심을 해당 커넥터에 맞춘다.
- 연결 기준점과 임시 끝벽 묶음은 해당 통로 루트의 자식이고, 시설 조명도 각 시설 루트에 연결되어 함께 이동한다. 통로 루트 피벗은 사다리실 쪽 연결부 중앙이다.
- 연결부는 240cm 유효 폭이며, 모듈 배치 기준은 40cm이다. 임시 막음벽은 `*_RemovableCap` 묶음으로 분리되어 있어 확장 시 해당 묶음만 제거한다. 문은 없다.
- 기본 벽 길이는 40/80/160/240cm, 높이는 280cm, 두께는 26cm이다. 바닥은 80cm 단위, 두께 22cm, 완성 상면 Z=0이다. 북쪽 통로의 마지막 바닥만 길이 40cm로 조정한다.
- `SM_Basement_CornerConvex`, `SM_Basement_CornerConcave`는 90도를 3개 평면으로 나누는 외측·내측 코너다. 안쪽 반경 40cm이며 평벽 접합점까지의 거리는 40cm이다. 미러링 없이 90도씩 회전해서 재사용한다.
- 원본 모델 좌표는 X=가로, Y=사격 방향, Z=높이(m)이다. 레벨에서는 원본 +Y → UE +X, 원본 +X → UE +Y, 1m → 100cm로 변환했다. 배치 정보는 `layout_manifest.json`에 있다.

## 카메라와 투명벽

사격장은 기존 `/Game/Camera/BP_LocationBlendCamera` 인스턴스 `Basement_RangeLocationBlend`가 `Basement_RangeCamera`를 참조한다. 플레이어가 UE (1700, 175, 0) 기준 반경 1400cm에 들어오면 기본 시점에서 부드럽게 전환하고, 1000cm 안에서는 사선 카메라를 완전히 적용한다. 사격장 바닥 전체가 완료 반경에 포함된다. 사다리실 중심에서는 가중치 0이며 퇴장하면 플레이어 카메라로 복귀한다. 우선순위는 10이다. 카메라는 UE (90, -1225, 2265)에서 (1490, 175, 65)를 향하며 FOV 55°, yaw 45°로 사격장 전체를 보여 준다.

촬영 카메라와 거리 판정 BP는 서로 독립적으로 조정할 수 있으며 둘 다 `ROOT_Range`의 자식이다. 구도만 바꿀 때는 `Basement_RangeCamera`를 Pilot하고, 전환 범위는 BP의 `Blend Start Distance`와 `Blend Complete Distance`에서 조정한다. `range_camera_manifest.json`에 최종 배치와 추가로 숨긴 벽·부착물 목록을 기록한다.

기본 UE -X 방향의 앞쪽 벽에 더해 사선 카메라를 가리는 UE -Y 쪽 사격장 측벽과 입구 복도 서쪽 벽의 Visibility를 끄고 Hidden In Game을 켰다. 그림자도 끄되 BlockAll과 QueryAndPhysics 충돌은 유지한다. `BasementCollisionOnly` 태그로 찾을 수 있다. 해당 측벽의 배관·등기구·환기 패널도 숨겼으며, 광원과 독립 가구는 유지한다. 에디터에서도 숨김 상태로 저장된다.

`Tools/Basement/verify_range_camera.py`는 저장된 범위·구도·투명벽 충돌과 실제 PIE 진입/접근/5개 사로/표적 측면/퇴장 위치의 카메라 가중치·시점·복귀를 확인한다. `range_camera_validation.json`과 `Previews/UE_Basement_RangeGameplay.png`가 검증 결과다.

방 전체를 다른 방향으로 회전·재배치할 때는 새 카메라 방향에 맞게 앞쪽 벽의 표시 상태를 다시 지정한다. 자동 카메라 추적 숨김 로직은 사용하지 않는다. 충돌까지 제거하거나 액터를 삭제하면 투명벽 기능도 사라지므로 표시 설정만 변경한다.

## 원본과 텍스처

- `Basement_Modules.blend`, 기존 `Models/`와 `RangeExpansion/`, `RangeStations/` 안의 예전 형상은 이전 버전 보관용이다. 환경 모델을 수정할 때는 위의 `Pelagic/` 원본을 사용한다.
- `Range/`에는 최초 사격장의 모델, 공유 텍스처, 원래 배치 정보가 있다. 임시 입력 폴더가 없어도 된다.
- `Textures/T_Basement_Concrete.png`는 벽·바닥·가구 도장의 미세한 표면 변화에 사용하는 기존 콘크리트 텍스처다.

생성 프롬프트: “Use case: stylized-concept. Asset type: seamless base color texture for modular underground corridor walls and floors in an Unreal Engine stylized game. Generate a square, completely flat orthographic albedo texture of pale desaturated blue-grey smooth cast concrete matching a clean softly stylized shooting range. Target average color approximately sRGB #A8BCC9. Very subtle broad cloudy tonal variation, sparse shallow tiny concrete pores, quiet low-contrast surface. Smooth matte poured concrete. No panels, no seams, no edge borders, no bolts, no stripes, no cracks, no text, no lighting, no shadows, no perspective, no objects. Seamless tile on all edges, restrained clean readable game material. Surface should look almost flat and quiet, not gritty or photorealistically busy. Opaque square texture.”

## 검증

`Tools/Basement/verify_source.py`는 Blender 원본 4개를 다시 열어 메시, 버텍스 색, UV와 GLB 해시를 검사하고, 허브 모듈의 체적과 코너 분할을 확인한다. 결과는 `source_validation.json`에 저장한다. `Tools/Basement/verify_unreal.py`는 저장된 레벨을 다시 열어 37종의 실제 사용 여부와 재질, 부모 관계, 통로 중앙과 양 가장자리, 투명벽 충돌과 바닥 연결을 확인한다. 6개 루트를 각각 이동·회전하고 원위치로 되돌려 하위 그룹도 확인한다. 결과는 `unreal_validation.json`에 저장한다. `Tools/Basement/capture_unreal.py`는 실제 에디터 뷰포트를 캡처한다. 임포트와 생성 스크립트는 일회성 작업 후 제거하며, 시작 시 자동 생성하는 코드는 없다.

`Tools/Basement/verify_target.py`는 저장된 BP의 상속·부위·재질·충돌 기본값과 절반 높이 귀를, `verify_target_runtime.py`는 5개 배치의 센서·몸체·양쪽 짧은 귀 충돌, 원래 긴 귀 끝 위치의 빈 공간, PIE 피해·체력바·최저 체력·회복을 검증한다. 결과는 `target_asset_validation.json`, `target_runtime_validation.json`에 저장한다. 헤드샷 조준 의도 규칙은 기존 네이티브 자동화 테스트 `TunaSweeper.Combat.PracticeDummy.HitDamage`로 함께 검증한다.
