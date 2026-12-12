# RaidForest 자연물

[절벽과 숲](Previews/Headland.png) · [무너진 터널 앞](Previews/Pass.png) · [터널 입구](Previews/Entry.png) · [기지 입구 암반](Previews/StartRocks.png)

[관목과 들꽃](Previews/Shrub.png) · [수국](Previews/Hydrangea.png) · [고사리와 초롱꽃](Previews/Ferns.png) · [수련](Previews/Lakeside.png) · [야생 고구마](Previews/WildPotato.png)

UE 5.8의 `/Game/MainRaid/RaidForest`에서 사용하는 정적 메시 72종을 기존 경로에 갱신했다. 애니풍 나무 1,021그루, 랜드스케이프 높이, 수면과 물가의 거품, 자동 배치 규칙은 그대로 유지했다. 터널 입구 사진은 중앙 낙석을 가려 목재 지지대와 갱도를 보여 준다. 레벨과 진행 상태에는 이 표시 변경을 저장하지 않았다.

## 원본 찾기

| 대상 | 메시 수 | Blender 원본 |
| --- | ---: | --- |
| 잔디, 관목, 들꽃, 수국, 야생 고구마 | 5 | [잔디](../ForestScatter/ForestLawnGrass.blend) · [하층 식생](Blender/Understory.blend) |
| 수련 잎과 꽃, 물가의 고사리와 초롱꽃 | 4 | [호숫가](../ForestWater/LakeBotany/ElephantLakeBotany.blend) |
| 큰 바위, 자갈, 수중 돌무더기, 유목, 수초 | 7 | [들판](Blender/Meadow.blend) · [자갈과 수중 소품](../ForestWater/BedProps/ForestWaterBedProps.blend) |
| 강, 호수, 웅덩이의 바닥 | 7 | [수역](../ForestWater/RaidForest_Water.blend) |
| 외곽 절벽과 내부 경사지의 암반 | 36 | [외곽 20구간](../ForestScatter/CliffSections/ForestCliffSections.blend) · [경사지 16구간](../ForestScatter/ForestSlopeFaces.blend) |
| 갱도, 입구의 암산, 양쪽 절벽, 중앙 낙석 | 4 | [터널 조립본](Blender/ForestPassage.blend) |
| 기지 차고 주변의 개별 바위 | 9 | [기지 입구 조립본](../GarageDoorTidegate/Surround/ForestSurround.blend) |

[검증 결과와 에셋별 경로](validation.json)의 `source`와 `blender`는 `SourceArt/Environment` 기준이다. 새 경사지와 터널의 교환용 파일은 [Banks](Banks)와 [Passage](Passage)에 있다. Blender 원본은 cm 단위다. 조립본에서 메시 하나를 내보낼 때는 레벨에 놓인 회전과 위치를 제외하고 로컬 원점을 유지한다. 기지 바위는 [입구 원본의 내보내기 규칙](../GarageDoorTidegate/README.md)을 따른다.

## 편집 시 참고할 점

- 잔디는 세 단계의 거리별 모델을 사용한다. 정점 색의 R은 성장 위치, G는 바람에 휘는 정도, B는 포기별 변화를 나타낸다. 들꽃의 첫 번째 재질 슬롯은 줄기와 잎, 두 번째는 자동 배치에서 4색을 바꿔 쓰는 꽃잎이다.
- 암석의 정점 색은 바탕색의 밝기와 색조를 조절하고 알파는 이끼의 양을 나타낸다. 외곽 절벽은 구간당 끝 단면의 점 40개를 이웃 구간과 공유한다. 강이 빠져나가는 양 끝은 열어 두었다.
- 터널 양쪽 절벽은 하나의 메시를 두 번 배치한다. 중앙 낙석과 그 앞의 부스러기는 제거 후 함께 사라진다. 암산과 목재 입구는 그대로 남는다.

## 검증

UE 5.8.4에서 레벨을 다시 불러와 40,328개 배치의 수량과 구성, 원본 경로, 재질 슬롯, 충돌과 렌더링 표면 방향을 확인했다. 낙석이 있을 때 9개 검사선 모두 막혔고 제거 미리보기에서 30개 모두 통과했다. 열린 차고문의 통로에서도 25개가 모두 통과했다.

숲 배치, 차고문, 낙석 관련 자동 테스트 13개가 통과했다. 낙석 복원 테스트에서 격리한 저장 파일과 저장 재시도, 중복 문자열 키, 게임 뷰포트 부재에 관한 경고가 기록됐다.
