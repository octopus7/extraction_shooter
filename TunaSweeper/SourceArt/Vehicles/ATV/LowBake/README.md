# ATV 로우 메시와 베이크

편집할 때는 [ATV_Low_Baked.blend](ATV_Low_Baked.blend)를 열면 된다. 원래 분리돼 있던 66개 부품을 차체, 조향부, 바퀴, 서스펜션, 짐받이, 하부로 정리했다. 모든 부품이 `ATV_UV`와 머티리얼 `M_ATV_Low` 하나를 공유한다. [ATV_Low_Baked.glb](ATV_Low_Baked.glb)는 같은 UV와 텍스처를 내장한 교환용 파일이다. 편집용 심 표시는 Blender 원본에 저장했다.

[전면](Previews/ATV_Front.png) · [후면](Previews/ATV_Rear.png) · [안장과 측면](Previews/ATV_Detail.png) · [UV 도면](Previews/ATV_UV.png)

## 좌표와 메시

- 길이 100.745cm, 폭 68.397cm, 높이 67.701cm로 제공된 로우 메시의 크기를 유지했다. Blender에서는 +X가 전방, +Z가 위쪽이다. GLB에서는 입력과 같이 +Z가 전방, +Y가 위쪽이다.
- Blender 정점 11,136개, 삼각형 21,211개다. 면적이 0인 삼각형 3개를 제외하고 짐받이의 평면 삼각형 한 쌍은 가느다란 면을 줄이도록 대각선을 바꿨다. 기존 부품의 열린 경계와 비다양체 구조는 유지했다.
- 위 치수는 본과 충돌체가 없는 베이크 원본 기준이다. 게임에서는 아래 리그를 사용한다.

## 게임용 리그

[편집용 Blender 파일](Rigged/SKM_ATV_Low.blend)과 [UE 임포트용 FBX](Rigged/SKM_ATV_Low.fbx)는 기존 ATV의 본 35개와 계층을 계승한다. 안장 위 골반 기준점 `rider_pelvis`를 포함해 총 36개다. 기존 리그의 기준 자세를 보존하기 위해 전용 `SKM_ATV_Low_Skeleton`을 사용한다. 66개 부품은 원본 UV와 텍스처를 공유하고 정점마다 한 본에 가중치 1로 연결된다. 블렌더 파일은 옆의 `Textures` 폴더를 상대 경로로 참조한다.

UE의 `/Game/Meshes/Props/ATV/LowBake/SKM_ATV_Low`와 `M_ATV_Low`는 창고의 고장·수리 표시와 실제 주행 차량이 공유한다. 고장·수리 표시는 충돌만 사용한다. 주행 차량은 기존 `PA_ATV`의 루트 차체, 질량 340kg, 무게중심, 구동계와 서스펜션 설정을 유지한다. 바퀴 위치는 스켈레탈 메시의 기준 자세에서 읽으며 바퀴 치수는 `TunaSweeperATVWheel.cpp`에서 설정한다.

| 기준 자세의 부품 | UE 로컬 중심 (cm) | 반경 (cm) | 폭 (cm) |
| --- | --- | ---: | ---: |
| 앞바퀴 FL / FR | (54.5, ∓46.5, 29) | 29 | 30 |
| 뒷바퀴 RL / RR | (−54.75, ∓36, 31) | 31 | 28 |

- 전체 크기는 약 181.34 × 123.00 × 119.05cm이며 접지면은 Z=0이다. +X가 전방, +Z가 위쪽이다. 좌측은 Blender에서 +Y, UE에서 −Y다.
- `seat`는 캐릭터 부착점이다. 탑승 중 골반과 양발은 차체 기준 `rider_pelvis`, `foot_l/r`를 사용한다. 손목은 조향부 `handlebar`의 자식인 `grip_l/r`를 따라간다. 물리 휠이 앞바퀴 조향, 각 바퀴의 구름과 서스펜션 이동을 구동한다.
- 파손 부품은 [앞바퀴](Rigged/SM_ATV_Low_wheel_FL.fbx), [뒷바퀴](Rigged/SM_ATV_Low_wheel_RR.fbx), [핸들](Rigged/SM_ATV_Low_handlebar.fbx)이다. 각 부품은 해당 본의 회전축이 원점이다.
- Blender 4.5에서 단위를 cm로 설정하고 FBX 전방 −Y, 위쪽 Z, 본 주축 X, 보조축 −Y로 내보낸다. 끝 본과 애니메이션은 내보내지 않는다. 메시 오브젝트의 `ATV_` 접두사는 UE에서 부품 이름이 본과 충돌해 바뀌는 것을 방지한다.

## 텍스처

하이 메시를 로우 좌표계로 정렬하고 양방향으로 광선을 쏘아 원본 2K 텍스처를 새 4K UV에 베이크했다. 하이 표면이 없는 접합부와 안쪽은 같은 UV 섬 또는 같은 부품에서 가까운 표면을 참조했다. 안장 상단 스티치와 양쪽 아이보리 패널은 내장 이미지 생성 도구로 보정한 정사영 이미지를 색상 맵에만 다시 투영했다.

| 파일 | 해석 |
| --- | --- |
| [Base Color](Textures/T_ATV_Low_BaseColor.png) | sRGB |
| [Metallic Roughness](Textures/T_ATV_Low_MetallicRoughness.png) | 선형 데이터. G는 거칠기, B는 금속성이다. R은 1로 고정했다. |
| [Normal](Textures/T_ATV_Low_Normal.png) | 선형 데이터. 탄젠트 공간 +Y다. UE에서 외부 PNG를 DirectX 방식으로 사용할 때는 녹색 채널을 한 번 뒤집는다. |

## 검사 결과

Blender 4.5.12에서 저장 파일을 다시 열고 GLB도 새 장면에 임포트했다. 두 파일 모두 66개 메시와 4K 맵 3장이 있으며 GLB 내장 PNG와 외부 PNG는 바이트 단위로 일치한다. 원본 로우와의 최대 정점 위치 차이는 두 파일 모두 0.000001m 미만이다.

UV 섬은 813개, 심 표시는 7,843개다. UV 도면의 밝은 외곽선은 섬의 경계다. 4K 기준 섬 사이 간격은 최소 12.59픽셀, 이미지 가장자리까지는 최소 6.87픽셀이다. 면적 기준 UV 점유율은 51.13%다. 두 파일 모두 UV 겹침, 뒤집힘, 면적이 0인 UV 삼각형이 없었다.
