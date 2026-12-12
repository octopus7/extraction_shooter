# Wildwood 지면 원화

`/Game/MainRaid/RaidForest_Wildwood` 전용이다. 중앙 랜드스케이프의 `Layer`에서 아래 네 레이어를 직접 칠할 수 있다. 이 폴더의 같은 이름을 가진 R8 파일은 초기 페인트를 보관한 사본이다. 각 파일은 505 × 505, 부호 없는 8비트 한 채널로 헤더가 없다. 첫 샘플의 월드 위치는 X와 Y 모두 −10,000 cm이고 행 안에서 X가 증가한다. 네 채널의 합은 각 지점에서 255다.

| 페인트 | 쓰임 | 원화 |
| --- | --- | --- |
| Grass | 햇빛이 드는 빈터 | [T_Wildwood_Sward.png](T_Wildwood_Sward.png) |
| GrassDark | 나무 아래와 옛 기지 앞의 짙은 풀밭 | 같은 풀밭 원화를 다른 크기와 방향으로 혼합 |
| Dirt | 오솔길과 물가의 젖은 흙 | [T_Wildwood_Loam.png](T_Wildwood_Loam.png) |
| Rock | 경사지와 자갈이 드러난 곳 | [T_Wildwood_Slate.png](T_Wildwood_Slate.png) |

`/Game/Environment/Wildwood/MI_Wildwood_Glade`에서 풀밭의 두 색과 붓결 강도, 마른 흙과 젖은 흙의 색, 암반색, 원화별 반복 간격을 조절한다. `Ground/M_Wildwood_Landscape`는 월드 좌표를 사용해 외곽 지형과 절벽 아랫단에도 이어진다. 잔디는 `RVT_LawnGroundColor`에서 지면색과 흙 마스크를 읽는다. 원화 재임포트 경로는 각 텍스처의 소스 파일에 연결돼 있다.

## 생성 기록

내장 이미지 생성 도구로 제작했다. 아래는 파일별 생성 프롬프트다.

### T_Wildwood_Sward.png

Create a single full bleed, square, seamless tile of ORIGINAL hand-painted game ground diffuse texture, camera exactly straight down orthogonal, texture for wrapping in both directions on Unreal landscape. High quality Japanese animation background art, confident economical gouache paint shapes with soft washes underneath. One continuous material edge to edge. EVEN COLOR at all four edges, wrap seamlessly, flat diffuse ambient lighting. No scenery, horizon, shadows, focal feature, vignette, frame, text, UI or grid. No photo-realistic noise. This texture represents about five metres squared seen from a high top down adventure game camera. An even carpet of mid-dark emerald meadow undergrowth, rich natural cool forest green and gentle warmer jade-green. Smooth airbrush-soft masses and a scattering of very restrained grouped blade-shaped tapered marks as if placed with a flat brush, mostly quiet and restful. Shifts of hue are more important than brightness. Groups of strokes about 1/40 the image width each, sparse little leaves clustered here and there. A soft painterly understated grass albedo map, no big plants, no rocks, no flowers, no dirt or paths. No lime green. No bright highlights or individual strands of grass everywhere.

### T_Wildwood_Loam.png

Create a single full bleed, square, seamless tile of ORIGINAL hand-painted game ground diffuse texture, camera exactly straight down orthogonal, texture for wrapping in both directions on Unreal landscape. High quality Japanese animation background art, confident economical gouache paint shapes with soft washes underneath. One continuous material edge to edge. EVEN COLOR at all four edges, wrap seamlessly, flat diffuse ambient lighting. No scenery, horizon, shadows, focal feature, vignette, frame, text, UI or grid. No photo-realistic noise. This texture represents about five metres squared seen from a high top down adventure game camera. A texture of the surface of compact woodland earth, warm muted chestnut to cinnamon brown packed loam with soft broken earthy umber patches, occasional little chipped flat ochre-gray gravel flecks and a few fallen sienna leaf fragments. Mostly quiet soft painted surfaces. Punctuate with tiny muted stones, each no larger than one fiftieth the width of the image. Broad, low-contrast horizontal brushwork and small tapered broken accents. No large rocks. No grass or green. No actual road edges, no directions or boundaries, only continuous packed earth.

### T_Wildwood_Slate.png

A single original square, full bleed seamless game diffuse texture, straight-down orthographic plane of weathered slate bedrock with sparse wisps of gray-green lichen, gently broken into broad chamfered angular planes. Japanese animation background art, matte stylized hand-painted gouache, thin quiet seams and short broad brush accents on some edges. Earthy muted slightly cool smoky gray stone, natural uneven interlocking bedding, subdued contrast, about 8 to 10 irregular stone forms across, no black gaps. Tileable in both directions with the same colour and scale around all edges. Continuous rock surface only. Diffuse unlit albedo, no cast shadows, no vignetting or lighting direction, no large objects, no plants, no text, no grid or paths, no perspective, no illustration borders.
