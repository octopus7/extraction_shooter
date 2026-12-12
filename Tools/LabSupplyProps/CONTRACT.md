# LabSupplyProps authoring contract

## Units and placement

Use meters in Blender and centimeters in Unreal. The project uses +X north, +Y east, +Z up and fronts facing -Y. Center each mesh in XY with its bottom at Z=0. The control box uses a rear-bottom pivot at Y=0 with its body extending toward -Y. Keep the source transform at identity. The FBX exporter compensates for the coordinate conversion, including winding and the reading direction of printed panels.

Match the silhouettes in `TunaSweeper/SourceArt/Environment/LabSupplyProps/References/ImageGen_Concept12.png`. Preserve the asset paths and the envelopes in [README.md](README.md).

## Geometry

Each group in `parts/` exports `assets()`. The shared helpers in `_profiles.py` accept millimeters. They return vertices in meters, polygon index tuples and one finish per face. Loft matching sections for pressed panels, lips and wells. Use mitred sweeps for bent tubing. Keep each solid closed. The Blender build sets outward normals, projects UVs, writes corner colors and triangulates each mesh.

The asset records contain `key`, `label`, `dimensions`, `parts`, `collision` and `notes`. Collision entries are axis-aligned lower and upper corners in meters. Export each box as a numbered UCX mesh. Preserve the gaps below the workbench, between shelves and cart trays, under the pallet deck, inside the sink and in the analyzer.

## Surface

All meshes use one slot for the opaque `M_LSP_Surface`. UV0 selects tiles on the 4×4 atlas with a local gutter of 0.025 at each edge. A finish is a tile number or a tuple of tile, local UV bounds and optional quarter turns. Subregions isolate the warning triangle, vents, painted metal and handles.

| Row from top | Left | Center left | Center right | Right |
|---|---|---|---|---|
| 1 | 0 painted steel | 1 graphite frame | 2 teal | 3 steel |
| 2 | 4 doors | 5 gauges | 6 display | 7 grille |
| 3 | 8 wood | 9 cardboard | 10 shipping print | 11 latches |
| 4 | 12 lid | 13 label | 14 rubber | 15 basin |

UV1 (`DirtUV`) is planar position in meters divided by two. UE generates lightmap UV2. The active `SurfaceParams` corner attribute carries metallic in red and roughness in green. Reuse the shared `T_MI_DirtMask` and `T_LSP_Atlas`.

## Fit

The workbench and sink are 1.60 × 0.70 m with decks at 0.90 m. The cart decks are at 0.175 and 0.735 m. The sample tray is 0.45 × 0.30 m. The 1.40 × 0.60 × 2.00 m rack has four shelves at 0.12, 0.72, 1.32 and 1.92 m. Its posts leave 1.298 × 0.498 m for two 0.60 × 0.40 × 0.40 m cases. The 1.00 × 0.70 × 0.70 m carton bundle fits the 1.20 × 1.00 m pallet at 0.15 m.
