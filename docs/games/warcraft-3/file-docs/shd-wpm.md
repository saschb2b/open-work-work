# war3map.shd — Shadow Map

No header. Raw byte array.

```
File size = 16 * map_width * map_height bytes
```

Each byte controls one **1/16-tile** cell (tiles are subdivided 4×4):

| Value | Meaning |
|-------|---------|
| `0x00` | No shadow |
| `0xFF` | Shadow; 1.29.2 draws any other byte but 0 the same |

Rows run south to north like the other map grids (row 0 is the bottom edge). The World Editor bakes doodad and cliff
shadows into it for the sun of `UI\MiscData.txt` `[Light] Direction` (in 1.29.2 they fall north-east). The game draws
it in Classic shadows only; see [the ground's shadow grid](../ground-shadows.md). How the bake
works (cliff models, doodads whose `Doodads.slk` `shadow` is 1, no destructables) and how close the editor's comes to
the 1.29.2 maps is in the [editor's notes](../../../editor/shadows.md).

---

# war3mapPath.tga — Image Path File (old, ≤ patch 1.21)

Standard 32-bit uncompressed RGB TGA with a black alpha channel.

- Image size: `(map_width * 4) × (map_height * 4)` pixels (each tile = 4×4 pixels)
- Top-left of image = upper-left corner of map

## TGA header (18 bytes)

```
byte    ID Length           0
byte    Color Map Type      0
byte    Image Type          2  (uncompressed RGB)
--- Color Map Specification (5 bytes) ---
byte[2] First Entry Index   0
byte[2] Color Map Length    0
byte    Color Map Entry Size 0
--- Image Specification (10 bytes) ---
byte[2] X Origin            0
byte[2] Y Origin            0
byte[2] Image Width         map_width * 4  (LE)
byte[2] Image Height        map_height * 4 (LE)
byte    Pixel Depth         32 (0x20)
byte    Image Descriptor    0x28  (0x20=top-left origin, 0x08=8-bit alpha)
```

Example header: `00 00 02 00 00 00 00 00 00 00 00 00 WW WW HH HH 20 28`

## Pixel format

4 bytes per pixel: `BB GG RR AA`  
Alpha channel = 0 (black) normally; white = blight.

## Color → pathing semantics

| Color | Build | Walk | Fly |
|-------|-------|------|-----|
| White (R+G+B) | no build | no walk | no fly |
| Red (R only) | build ok | no walk | fly ok |
| Yellow (R+G) | build ok | no walk | no fly |
| Green (G only) | build ok | walk ok | no fly |
| Cyan (G+B) | no build | walk ok | no fly |
| Blue (B only) | no build | walk ok | fly ok |
| Magenta (R+B) | no build | no walk | fly ok |
| Black (none) | build ok | walk ok | fly ok |

Rule: **Red channel set = no walk**, **Green channel set = no fly**, **Blue channel set = no build**.  
Alpha: `0x00` = normal ground, `0xFF` = blight.

---

# war3map.wpm — Path Map File (new, ≥ patch 1.30)

Replaces `war3mapPath.tga` in all modern WC3 versions.

## Header

```
char[4]  file ID            "MP3W"
int      version            0
int      width              map_width  * 4    (war3map.w3e width - 1, in tiles)
int      height             map_height * 4
```

## Data

`width * height` bytes, one per 1/16-tile cell.

## Flag byte

| Bit | Mask | Meaning (1 = restriction active) |
|-----|------|----------------------------------|
| 0 | `0x01` | Unused |
| 1 | `0x02` | No walk |
| 2 | `0x04` | No fly |
| 3 | `0x08` | No build |
| 4 | `0x10` | Unused |
| 5 | `0x20` | Blight |
| 6 | `0x40` | Unswimmable: not water (dry ground and shore have it) |
| 7 | `0x80` | Set by World Editor with every wall (cliffs, a footprint's red channel, the map edge); what the game reads it as is not known |

## Common flag values

| Value | Terrain type |
|-------|-------------|
| `0x00` | Bridge doodad (all passable) |
| `0x08` | Shallow water |
| `0x0A` | Deep water (no walk + no fly) |
| `0x40` | Normal ground |
| `0x48` | Shore (water at the cell's nearest corner, not under all four of its tile's) / unbuildable ground / unbuildable doodad parts |
| `0xCA` | Cliff edge / solid doodad (no build + no walk) |
| `0xCE` | Map boundary edges |

How World Editor 1.29.2 builds every cell from the terrain, the doodads and the game's tables, and how close the map
editor's rebuild comes on the retail maps: [the editor's pathing](../../../editor/pathing.md).
