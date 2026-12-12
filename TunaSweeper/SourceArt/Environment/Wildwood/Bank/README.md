# Wildwood 물가

와일드우드 맵의 `Wildwood/Water/Banks` 폴더에서 구간별로 편집한다. 정적 메시와 재질은 `/Game/Environment/Wildwood/Bank`에 있다. 장식은 충돌, 오버랩, 내비게이션 영향을 끈 HISM 컴포넌트로 묶었다. 식물은 `M_RillMeadow`의 잎맥과 바람을 사용한다.

| 아웃라이너 | 배치 | 인스턴스 수 |
| --- | --- | ---: |
| Riverbank_01_TwinFalls | 폭포 주변 이끼 바위, 층이 갈라진 판석, 고사리와 넓은 잎 | 270 |
| Riverbank_02_Ford | 징검다리 양옆의 잔자갈과 유목 | 238 |
| Riverbank_03_MiddleBend | 굽이에 쌓인 자갈과 돌, 부들, 드러난 뿌리 | 437 |
| Riverbank_04_Estuary | 물길이 넓어지는 하류의 갈대, 골풀, 뿌리와 유목 | 401 |
| Riverbank_05_StarLake | 별빛 호수의 붓꽃 군락과 낮은 습지 식생 | 390 |
| Riverbank_06_LakeCove | 호수의 얕은 만 양쪽에 배치한 돌과 물잎 | 175 |

## 지면 재질

`MI_Wildwood_Glade`에서 `Bank gravel`로 자갈 무늬의 강도, `Bank stone span (cm)`로 한 타일의 실측 크기, `Bank wetness`로 젖은 흙의 색과 거칠기, `Bank contact shade`로 바닥에 닿는 부분의 음영을 조절한다.

- [T_Bank_Coverage.png](T_Bank_Coverage.png)는 지형 높이, 하천과 호수의 수면 높이, 배치 좌표에서 계산한 2048 × 2048 선형 데이터다. 월드 XY의 −10,000~10,000 cm가 UV 0~1이다. R은 젖음, G는 자갈, B는 접지 음영으로 사용한다. 물가 위치나 큰 군락을 옮길 때 이 마스크도 함께 조정한다.
- [T_Bank_Riverbed.png](T_Bank_Riverbed.png)는 불투명한 자갈 원화다. 재질에서 월드 좌표를 회전하고 굴곡을 줘 물 밖의 흙에서 얕은 물 안으로 이어지게 한다. UE에서 미러 주소 지정과 밉맵을 사용한다.

## 물길을 따라 놓인 자갈과 이끼

49개 구간에서 자갈 무늬와 실제 돌의 폭, 크기, 간격을 물가 곡선에 맞췄다. 여섯 구역에는 HISM 컴포넌트 76개와 인스턴스 1,911개가 있다. 기존 하층 식생에 포함된 물가 자갈 무더기 66개를 걷어냈다. 식생은 자갈의 가장자리와 빈 곳으로 옮겼다.

- [T_Bank_Riverbed.png](T_Bank_Riverbed.png)는 지면의 자갈 원화다. 지면 재질에서 넓은 부분은 굵은 자갈로, 가늘게 사라지는 부분은 잔돌로 보이도록 마스크의 G값을 이용해 같은 원화를 두 크기로 섞는다.
- [T_Bank_MossGrain.png](T_Bank_MossGrain.png)는 바위의 이끼와 암석 결 원화다. `M_Bank_RiverStone`은 메시의 UV0을 따라 결을 입히고 UV1의 이끼 가중치와 표면 노멀을 이용해 수직에 가까운 면에서 이끼가 약해지도록 한다.

## 이끼 원화 생성 기록

내장 이미지 생성 도구를 사용했다. 최종 프롬프트는 아래와 같다.

> Create a square seamless tileable 1:1 hand-painted moss on slate diffuse base color map for a stylized fantasy woodland game. Orthographic flat texture, camera perpendicular to a single solid broad sheet of weathered rock. Aim for an expressive gouache painting for a Japanese animation background. Thin trailing brush strokes of moss stretch along its mineral grain in loosely diagonal long, torn and tapered swathes, mostly left to right with gently curving broken tips. About 55 percent surface coverage in deep forest green moss in shadow, fresh olive and soft golden chartreuse in the light, tiny flecks of muted yellow lichen and a few feathered fern-like filaments. Let broken-edged bands of cool blue grey slate show between moss swathes, with delicate hairline fractures and restrained planar facets, painterly flecks large enough to read at a distance. Entire image must read as ONE continuous rock surface. No pebbles, no individual stones, no round blobs, no boulder outlines, no cobbles or tiles, no grass blades, no flowers, no detached leaves, no shoreline, no water, no dirt, no scenery. Matte diffuse albedo under neutral ambient light, no baked strong shadows, no gloss, no border, no text, no perspective. Full bleed, same scale throughout, the directional strokes continue over edges for tiling.

## 자갈 원화 생성 기록

내장 이미지 생성 도구를 사용했다. 최종 프롬프트는 아래와 같다.

> Create one seamless square 1:1 tileable diffuse albedo ground texture for a hand-painted Japanese anime fantasy woodland game. Exact orthographic top-down view of a patch of damp earthy taupe ochre silt strewn with small flat stream pebbles. Use clean confident opaque gouache brushstrokes with irregular graphic facets and restrained color variation, charming and readable even from a distant isometric camera. Layer smooth rounded flat stones of various sizes in loose broken fans, mainly small and medium, with a sprinkling of tiny chips. Muted warm grey, cool slate, sandy beige and a few olive gray and rusty honey stones, with one lighter top edge and painterly mottling, soft brown contact accents. About 18 to 25 pebbles across, coverage about 55 percent stones, open areas of clay between stones. Consistent scale edge to edge with some stones cropped at all four edges. Matte, flat diffuse lighting, low contrast, no harsh shadow, no black outlines. Full bleed square, no decorative border. No water, no plants, no text, no humans, no horizon or perspective. This is a tileable game texture, not a scene. No photographic noise.
