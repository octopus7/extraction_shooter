# 프레리 마을 정자 화단 최적화

2026년 12월 16일 · RaidVillage_Prairie · UE 5.8

정자 주변의 꽃 496묶음과 6,867송이를 유지했다. 꽃잎 윤곽은 메시로 남기고 주름, 꽃술, 잎맥을 256 × 256 RGB 텍스처 한 장에 담았다. 기존 줄기 바람과 종류별 인스턴싱 5개를 유지했다. 코스모스의 분홍과 양귀비의 붉은 중심부가 조금 더 진해졌다. 맵과 길가 들꽃, 공용 식생 재질은 그대로다.

[원형 화단](../../tuna-artifact/PrairieVillage/Progress/2026-12-16/ParkPetals/Garden.jpg) · [정자 입구](../../tuna-artifact/PrairieVillage/Progress/2026-12-16/ParkPetals/Posy.jpg) · [북쪽 벤치](../../tuna-artifact/PrairieVillage/Progress/2026-12-16/ParkPetals/North.jpg) · [공원 전경](../../tuna-artifact/PrairieVillage/Progress/2026-12-16/ParkPetals/Park.jpg)

![정자 주변 비교](../../tuna-artifact/PrairieVillage/Progress/2026-12-16/ParkPetals/Garden.jpg)

## 저장한 메시

| 꽃 종류 | 묶음 수 | 묶음당 송이 | 기존 삼각형 | 근거리 | 중거리 | 원거리 |
| --- | ---: | ---: | ---: | ---: | ---: | ---: |
| 코스모스 | 94 | 11 | 613 | 222 | 114 | 54 |
| 데이지 | 142 | 11 | 705 | 254 | 114 | 54 |
| 양귀비 | 35 | 11 | 545 | 230 | 114 | 54 |
| 루드베키아 | 142 | 11 | 659 | 238 | 114 | 54 |
| 스토크 | 83 | 28 | 602 | 266 | 168 | 84 |

모든 묶음을 같은 단계로 가정한 합계다. 실제 게임에서는 화면 점유율에 따라 단계가 달라진다. 각 메시의 모든 단계에 재질 슬롯 하나와 섹션 하나를 쓴다. 중·원거리 단계는 꽃 자체의 그림자 투사를 끈다.

| 화단 전체 | 기존 | 근거리 | 중거리 | 원거리 |
| --- | ---: | ---: | ---: | ---: |
| 삼각형 | 320,351 | 120,860 | 61,026 | 29,274 |
| 렌더 정점 | 959,895 | 169,055 | 83,433 | 58,548 |

근거리 삼각형은 62.3%, 정점은 82.4% 줄었다. 정점 합계는 배치별로 더한 값이며 공유 버퍼의 실제 메모리 사용량과는 다르다. 디스크 파일 8개는 원본 PNG를 포함해 458,136바이트다. 기존 메시 5개 대비 순증은 140,229바이트다.

## 게임 화면과 밀도

[시점 1](../../tuna-artifact/PrairieVillage/Progress/2026-12-16/ParkPetals/Game/Gazebo_01.jpg) · [시점 2](../../tuna-artifact/PrairieVillage/Progress/2026-12-16/ParkPetals/Game/Gazebo_02.jpg) · [시점 3](../../tuna-artifact/PrairieVillage/Progress/2026-12-16/ParkPetals/Game/Gazebo_03.jpg) · [시점 4](../../tuna-artifact/PrairieVillage/Progress/2026-12-16/ParkPetals/Game/Gazebo_04.jpg) · [시점 5](../../tuna-artifact/PrairieVillage/Progress/2026-12-16/ParkPetals/Game/Gazebo_05.jpg) · [시점 6](../../tuna-artifact/PrairieVillage/Progress/2026-12-16/ParkPetals/Game/Gazebo_06.jpg) · [지점별 측정값](../../tuna-artifact/PrairieVillage/Progress/2026-12-16/ParkPetals/Game/Comparison.csv)

![시점 1 비교](../../tuna-artifact/PrairieVillage/Progress/2026-12-16/ParkPetals/Game/Gazebo_01.jpg)

위쪽 사진은 실제 게임에서 동일한 캐릭터 좌표로 이동해 촬영했다. 커서 추적으로 구도가 약간 다르다. 아래쪽 밀도는 최적화 후 측정한 카메라 오프셋을 전후 모두에 적용했다. [앞선 마을 보고서](PrairieVillage_Spec.md)에서 커서에 따른 카메라 이동을 반영하지 않았으므로 당시 밀도 수치와 직접 비교하지 않는다.

정적 메시의 근거리 삼각형을 같은 화면에 투영해 깊이 검사 후 한 픽셀 이상 남은 고유 삼각형을 셌다. 타일마다 24 × 24픽셀에 걸친 고유 삼각형을 세기 때문에 인접 타일 수치를 더하면 중복이 생긴다. 캐릭터, 바람 변형, 반투명 재질, 그림자 등 추가 패스는 제외했다.

| 6곳 평균 추정치 | 기존 | 적용 후 | 감소율 |
| --- | ---: | ---: | ---: |
| 화면에 보이는 정자 꽃 삼각형 | 75,483 | 34,297 | 54.6% |
| 화면에 보이는 전체 정적 삼각형 | 94,557 | 53,383 | 43.5% |

## 전체 화면 실측

독립 게임 모드의 1920 × 1080 주간 화면에서 지점별 안정화 후 120프레임씩, 전후 각각 720프레임의 중앙값을 구했다. 첫 지점으로 복귀한 반복 프레임은 제외했다.

| 항목 | 기존 | 적용 후 |
| --- | ---: | ---: |
| 전체 드로 콜 | 748 | 746 |
| 전체 GPU 시간 | 10.00 ms | 10.42 ms |
| 전체 프레임 시간 | 18.51 ms | 18.30 ms |
| 그림자 깊이 패스 | 0.952 ms | 0.874 ms |
| 베이스 패스 | 0.534 ms | 0.507 ms |

두 실행에서 그림자 깊이와 베이스 패스의 중앙값은 줄었고 전체 GPU 시간은 늘었다. 전체 드로 콜은 비슷하다. 실행 간 변동과 구도 차이가 있고 전체 장면 비용이 섞이므로 FPS 개선은 확인되지 않았다.

UE 재질 통계에서 픽셀 셰이더 명령은 251개에서 214개로 줄었고 정점 셰이더 명령은 181개에서 186개로 늘었다. 이는 컴파일 통계이며 GPU 실측 시간과 구별한다.
