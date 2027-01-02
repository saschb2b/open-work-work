# Reforged Models

Reforged's high-definition models are MDX files of version 1800. The classic ones of 1.29.2 are version 800. The
renderer reads both. The game asks for a Reforged model only with [`fs_reforged 1`](reforged-art.md), through the
[reader for an install](../../architecture/casc-reader.md). No classic model takes any of the
paths below.

## What differs in the file

The version is the file's first block, so every later reader knows it. `r_mdx_reforged.inc` holds the parts that differ.

| Part | Version 800 | Version 1800 |
|---|---|---|
| A vertex's bones | A matrix group, its bones weighing alike | Four bones with weights of its own (`SKIN`) |
| Detail | One mesh | One mesh per level of detail. The finest is kept (`MDLX_DropFarGeosets`) |
| A layer's textures | One | Up to five: colour, normal, `ORM`, emissive, team colour |
| Tangents (`TANG`) | None | Skipped. The shader takes them from the picture's slope on the screen |
| Lights and cameras | | A few more bytes, skipped |

A mesh of more bones than a draw's palette holds is split, as a classic one is (`MDX_SplitGeosets`). Ray picking moves a
vertex by its heaviest bone alone.

A slot that is a flipbook is written as slot 0 with texture 0, so the reader knows it by its place in the list. The
ripples of 89 waters are such slots, a Fountain of Health's pool among them.

## How a layer is lit

`ORM` holds occlusion, roughness, metal and the share of team colour in its four channels. The layer's maps are bound to
texture units 7 to 10 (`MDLX_BindLayerMaps`), and that layer alone is drawn by a
[program of its own](../../architecture/model-shader.md#layers-with-maps-of-their-own).

- In every lighting: team colour, occlusion and the emissive map.
- With `r_lighting 1` also the normal map, roughness and metal, for the sun and for fires (`r_enhanced_surface.h`).
- 60 of about 4,700 `ORM` maps have no occlusion at all, 0 on every texel. Read as written, no light would reach those
  models, so such a map does not darken (`R_MapOcclusion`). What Reforged draws there is not measured.
- A layer whose colour is a tree's or a cliff's replaceable picture takes the maps of that picture, and is lit as paint
  when it has none.

Normal maps are two-channel BC5 files (`ATI2`), which `r_dds.c` reads for both OpenGL and Metal.

## Not drawn

The rim light (`KFC3`, `KFCA`, `KFTC`), particles of Reforged's own effect system and faces that move with the voice.

## Tests

None of them needs an install:

```sh
python3 tools/oww.py test renderer-model 'renderer_model.mdx_reforged*'
python3 tools/oww.py test renderer-model 'renderer_texture.a_dds_without_red*'
make test-mdx-texture
```
