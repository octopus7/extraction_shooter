# Woodland title preview

Open **TunaSweeper → Open Level → Intro - Full Forest** in Unreal Editor 5.8. The preview lives at `/Game/EditorOnly/TitleForest/Woodland/GladeIntroMap`. Play from the level to see the fixed title camera, depth of field, original title characters and interface. In the Outliner, the **Woodland** folder groups the new trees, forest floor, ruins, lighting and flowers. **Foreground** holds the 40 meshes from the first preview.

## Editing the forest

`TitleForest_Woodland.blend` contains the camera and all 106 forest meshes. Look through the camera for the intended 16:9 composition. Mesh proportions, painted light, fog and the visibility of gaps between trunks are composed for this angle. Close leaves and bells, the path, the arch opening and steps, roots, trees and canopy use geometry. The distant mist beyond the modeled trees uses an illustrated texture on a curved surface. The character, menu, post processing and final light effects belong to the Unreal level.

Keep the parent folder's `Textures` directory beside `Woodland` for the shared atlas. The light shafts and glow meshes use wire display in Blender so the viewport remains readable. Their Unreal materials handle the soft edges and movement. The second preview retains the original foreground geometry and materials. Editing a shared Unreal asset changes both previews.

The 66 new FBX files have individual local pivots. Use the saved level transforms on import, import normals and tangents, replace vertex colors, and keep UV channel 0. The material uses vertex colors for the light and shade and samples the detail atlas within a single quadrant. The foreground FBX files remain in [the original mesh folder](../Meshes).

The **Mossy threshold** collection contains three small groups of stones, moss and grass. They sit along the bottom edge of the central pedestal. When replacing the character mesh, use this collection to adjust the transition between the pedestal and forest floor.

## Pool lighting

In `GladeIntroMap`, the water, sun ripples and wet stones use component overrides from `Woodland/Materials`. The shared meshes retain their original materials. The three instances of `M_WoodlandPool` use `SurfaceLayer` values 0, 1 and 2 respectively. Keep those assignments when tuning the effect.

Adjust `DeepLight` for the glow under the surface, `SunGlints` for the broken gold reflections and `Starlight` for the small four-point highlights. `DropRings` changes the strength of the elliptical ripples and their distortion. The material shares a coordinate system across the three meshes using their world positions and the original camera projection.

`TransferReflection` controls the iridescent light during the character reveal. It follows `MPC_TitleTransfer.TransferSeconds`, fading out by 3.2 seconds. A negative clock value disables this layer, including during background snapshots. The color is calculated in the shader without a scene capture.

## Texture prompts

Both files were created with the built-in ImageGen tool. The materials use the first three tiles of the surface texture for soil, fallen leaves and carved stone. The last tile is available for additional canopy detail.

### T_WoodlandSurfaces.png

A production 3D material texture atlas, SQUARE format. Divide the canvas into an exact 2 x 2 equal grid, edge to edge, four equal-sized square texture swatches, four distinct illustrated tiling material surfaces for an atmospheric anime game in a green forest. Separate tiles meet at the exact center. Hand-painted richly detailed JRPG watercolor and layered gouache shading, subtle contrast, diffuse albedo with no directional cast shadows, small sharp brush marks and larger soft tonal masses. Medium luminance. Not a scene.
UPPER LEFT quadrant: seamless natural compacted rich umber earth of a forest path seen directly from above; uneven packed soil flecked with a few little gray stones, fine cracks and subtle grit.
UPPER RIGHT quadrant: densely overlapping layer of damp decomposing forest leaf litter shot from directly above. Small leaves in mossy olive brown, ochre and umber, tiny twigs, dark earth showing in little gaps.
LOWER LEFT quadrant: single continuous flat plane of weathered pale blue grey ancient cut limestone with a few shallow chips, chisel marks and faint green lichen, broken chalky mineral brushwork. No edges of the block visible, smooth enough for carved architecture, no masonry grid or wall pattern.
LOWER RIGHT quadrant: full frame tightly packed canopy of small varied blue green tree leaves seen from below, clusters of dark teal and touches of pale cyan where light gets through, edges overlapping to fill the entire tile.
No writing, letters, numbers, gaps or borders. All four materials square, laid out exactly 50/50 horizontally and vertically. NO frame, NO test spheres, NO labels, NO landscape, NO sky, no color wheels, top-down orthographic texture flat maps.

### T_WoodlandDistance.png

A 16:9 very wide cinematic texture painting for the FARTHEST sky and fog layer of a hand-painted anime woodland scene. We are inside a vast forest looking ahead through a very long distance of moist luminous air. A soothing patchwork of diffuse misty blue-green and turquoise glow and layers of hazy, slender, barely visible, tall tree silhouettes extending past the edges, diffused cyan skylight glinting behind soft clumps of out-of-focus leaves in the upper portion. All shapes obscured by thick teal atmosphere, subtle low contrast. The warmest and brightest faint pale gold-white blue-green sky holes are at 42 percent across near the upper edge and another slightly smaller cool cyan area at 77 percent across the upper edge. The vanishing point is cool deep misty petrol teal just right of center at 62 percent down. Large soft desaturated muted blue and green color fields, edges all soft like a master gouache landscape painting viewed through a defocused lens. The lower third blends into a very dark muted green-blue tone. Only atmosphere and the far distant layers of indistinct trees, ABSOLUTELY NO foreground, no sharply defined leaves or trunks, no strong sun shafts, no direct sunlight, no land features, no path, no rocks, no flowers, no buildings, no people or characters, no sign or text. This will sit 30 meters BEHIND the modeled 3D scene. No border.
