# Title forest foreground

Open `TitleForest_Foreground.blend` through the saved camera to see the three foreground collections in the 16:9 title composition. The camera looks down Blender +X. Its horizontal field of view is 58.05275 degrees. One Blender unit represents one centimeter. The scene uses vertex paint for the broad shapes of light and shade and a shared texture atlas for details.

Each FBX in `Meshes` has its own local pivot. The preview level at `/Game/EditorOnly/TitleForest/ForestIntroMap` stores placement. Use the original transforms if reimporting. Import vertex colors with Replace, import normals and tangents, and keep UV channel 0. The meshes are two-sided and use the `M_Glade` material instances. The water ripple and the temporary light reflected during the title reveal are Unreal effects.

`Reference/TitleForest_NanoBanana3.png` is the supplied composition. The [complete woodland](Woodland/README.md) uses `Reference/TitleForest_Background_NanoBanana3.png` as the reference for the scenery behind the characters. Neither image is used as a mesh texture.

## Texture source

`Textures/T_ForestDetail.png` was generated with the built-in ImageGen tool. Its four tiles are bark, stone, moss and leaf veins, in reading order. The material mirrors the UVs inside each tile with a small inset.

## Generation prompt

Create a SQUARE game texture atlas, a precise borderless 2 by 2 grid of FOUR full-bleed equal square material textures. This is a digital file to UV map actual fantasy forest 3D meshes, no mockup, no lettering, no perspective. All quadrants meet directly at the exact center of the canvas. Each quadrant reads like a hand-painted AAA anime JRPG environment artist painted it with layered confident gouache strokes, clear medium details and small accents. Flat diffuse albedo, uniform mid value and soft color contrast in each square with no cast shadows, no specular highlights, no vignetting or gradients across the entire image.
Top left: seamless straight-on aged tree bark, sinuous mostly VERTICAL bands of softly chipped umber brown bark, warm cool variation and angular thin dark splits.
Top right: seamless closeup of the flat SURFACE of a single weathered blue grey slate stone, subtle broken planes, thin pale mineral veins, fine chisel marks, faint mottling, occasional flecks, no cobbles or blocks.
Bottom left: seamless velvety green forest cushion moss seen from above, tiny clusters of fresh green and olive, springy tufted texture, fine irregular chartreuse botanical flecks. No stones.
Bottom right: macro green broadleaf surface filling its entire square, no outline, one thin pale straight central vein exactly down the vertical middle of that quadrant, base at bottom and tip upwards, graceful diagonal side vein pairs branching toward upper sides, satin forest-green blade, delicate texture. No edge visible. One continuous field of green leaf tissue.
The four textures touch edge to edge at 50 percent width and height. No gap, no border, no frames, no dividers, no labels, no symbols, no scene or environment, no 3D render. Paint every pixel, opaque.
