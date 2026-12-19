# Unit Vertex Color

## Contract

`SetUnitVertexColor(unit, red, green, blue, alpha)` is a persistent per-unit presentation override. The Warcraft III game module owns the requested RGBA value and the client caches that presentation state by entity number; the MDX renderer multiplies it with the model's evaluated geoset colour.

The native clamps every component to `0..255`. Alpha `0` is a valid explicit value and must not be confused with an unset tint. The override changes rendering only; it does not change ownership, selection, collision, pathing, targeting, fog visibility, or simulation lifetime.

Current scope is intentionally narrow:

- `SetUnitVertexColor` is implemented end-to-end, including 3D unit portraits ([Unit Portraits](unit-portraits.md)).
- `UnitUI.slk` `red`/`green`/`blue` values initialize the authored default tint;
  omitted columns resolve to white. `SetUnitVertexColor` overrides it until
  [a state or a new type](#script-colours-and-states) ends that.
- `SetWaterBaseColor` is implemented separately through the scene water-color contract; see [Water Base Color](water-base-color.md).
- JASS `texttag` / `SetTextTagColor` store registry state and publish generic keyed texttag presentation updates ([multiboard-and-texttag.md](multiboard-and-texttag.md)).
- Gameplay visibility/detection remains independent from vertex alpha. Shadow Meld and active gameplay invisibility reuse the same per-client tint transport, for every player who sees the unit; a state's [measured fade](#faded-units-and-their-portraits) replaces the authored alpha.

## Data Flow

```text
JASS SetUnitVertexColor
    -> games/warcraft-3/game/api/api_unit.h
    -> edict->vertex_color + vertex_color_set
    -> WC3 per-frame game datagram (entity number + COLOR32)
    -> client centity_t tint cache
    -> client/cl_view.c V_AddClientEntity
    -> renderEntity_t.tint + tint_valid
    -> games/warcraft-3/renderer/mdx/r_mdx_geoset.c
    -> evaluated geoset RGBA multiplied by instance RGBA
```

The transport deliberately does **not** widen `entityState_t`. `AGENTS.md` treats that structure as a bandwidth-sensitive network contract; the game datagram is the existing extension path for WC3 presentation state that must converge for reconnects and dropped packets.

The datagram's weather count reserves its high bit (`BZ_GAME_DATAGRAM_ENTITY_TINTS`) for a following tint section.
That section is a `USHORT` count followed by repeated `USHORT entity number + COLOR32` records. If the complete
visible tint set exceeds `MAX_GAME_DATAGRAM_SIZE`, all ordinary tints are omitted for that frame. The complete
set of [camp colours](weather.md#client-datagram-tint-packing) can still travel on its own.

## Alpha-Zero Sentinel

Before script-controlled tinting, `renderEntity_t.tint.a == 0` meant "no tint supplied" and the MDX renderer substituted opaque white. That sentinel cannot represent an explicit `SetUnitVertexColor(..., 0)` alpha.

The same transport can also carry recipient-specific presentation tint. Shadow Meld and active gameplay invisibility use this without mutating the authoritative `edict_t.vertex_color`: everybody who sees the unit gets the ghost alpha, and an illusion is blue for its owner alone.

The client cache and `renderEntity_t.tint_valid` disambiguate the two cases:

- no cached override: use the renderer's default white tint;
- cached override: copy all four supplied bytes exactly, including alpha `0`, and mark the render tint valid.

When a full tint section is received, active client entities are first returned to the unset state and then the current visible overrides are applied. Entity removal also clears the cached tint. The renderer still accepts older transient callers that set a non-zero `renderEntity_t.tint.a` without `tint_valid`, so move/attack confirmation and other existing tint producers retain their current behavior.

## Opaque MDX Layers

The Warcraft III MDX renderer already supports fading models whose authored layers are normally `None` or `AlphaKey`. When the instance alpha is below `1.0`, those layers use standard source-alpha blending and disable depth writes for the translucent pass. `SetUnitVertexColor`, Shadow Meld, and gameplay invisibility presentation reuse that existing path; none introduces a second fade renderer.

## Faded units and their portraits

Measured 2026-12-19 in 1.29.2 ([#2943](https://github.com/saschb2b/open-work-work/issues/2943)) with
`tools/parity/probes/portrait-fade.j`. Its units are plain white squares on black ground, and their portraits a white
square before a green wall, so a colour on screen is the tint. **The portrait always had the body's colour**, whatever
made it:

| State | What a player who sees it sees, R G B of 255 | Opacity |
|---|---|---|
| `SetUnitVertexColor` alpha 128 | 126, 126, 126 | half |
| Permanent Invisibility (`Apiv`, also an ally's), Ghost (`Agho`), Invisibility, Wind Walk, Shadow Meld | 126, 126, 126 | half |
| Banish, the ethereal Spirit Walker | 94, 189, 62 over a wall of 126 | half, tint 0.75, 1, 0.5, [added](ghost-draw.md) |
| Permanent Invisibility and Banish at once | as Banish alone | half, not a quarter |
| An illusion of one's own or an ally's | 19, 95, 254 | whole |
| Phase Shift | nothing, body and portrait | none |

The fades run evenly from whole to half:

| State | Time |
|---|---|
| Permanent Invisibility | its transition (`Dur1`, 2 s), and invisible at the end of it; back at once when the ability goes |
| Wind Walk | 0.6 s (`DataA`), and [invisible only at the end of it](invisibility.md#the-fade-before-wind-walk-hides) |
| Invisibility (the spell) | at once |
| Shadow Meld | 1.5 s after a walk at night, 2.5 s as night falls, 2.5 s back at dawn |

`G_UnitTint` (`world/unit_tint.c`) holds these rules for both the datagram's tints and the portrait
([how the portrait follows](unit-portraits.md#implementation-contracts)).

To repeat it (the second line films 1.29.2, the third shoots ours):

```sh
python3 tools/parity/probes/portrait-fade.py build/parity/portrait-fade.w3x
python3 tools/oww.py retail "$PWD/build/parity/portrait-fade.w3x" --result portrait-fade.txt --timeout 200 --video build/fade.mkv
python3 tools/oww.py shot "Maps/portrait-fade.w3x" --home "$PWD/build/home" --do "wait 4; shot a; wait 4; shot b"
```

## Script colours and states

**A state's look takes the place of the script's, and the script's alpha never comes back.** Measured 2026-12-19 in
1.29.2 ([#2989](https://github.com/saschb2b/open-work-work/issues/2989)) with `tools/parity/probes/tint-order.j`, white
squares on black coloured 200, 100, 50 with alpha 64 unless noted. The engine multiplied the two, so such a unit was
nearly gone while invisible, and Banish was not green on it.

| Unit | While the state lasts | Afterwards |
|---|---|---|
| Permanent Invisibility, Ghost, Invisibility, Wind Walk, Shadow Meld | 200, 100, 50 at half, also from alpha 0; the fade starts from whole | 200, 100, 50, whole |
| Banish, the ethereal form | its plain green at half | 200, 100, 50, whole |
| A colour set during either | an invisible unit shows its RGB, a Banished one none; no alpha | the new RGB, whole |
| Permanent Invisibility and Banish, then Banish alone | as Banish alone, both times | |
| Phase Shift | nothing | 200, 100, 50, whole |
| A Hero dies | alpha 64 while he falls (2.4 s), then from whole to none in 2.47 s | revived whole, 200, 100, 50 |
| One's own illusion, whatever its source's or its own colour | 19, 95, 254; Banished 10, 48, 127 | |
| An enemy's illusion of a coloured unit | white; the copy does not take the script's colour | |
| A type with its own colour (`UnitUI` 50, 100, 200) | as a script's colour | its own |

**A new type ends a script's colour.** `tools/parity/probes/tint-morph.j` changes the forms of seven kinds of unit and
back, coloured once or again before each change, and upgrades two Town Halls:

| Change | 1.29.2 |
|---|---|
| Bear Form, Storm Crow Form, Stone Form, Metamorphosis, Chemical Rage | RGB kept, whole |
| the next change of the same unit, not coloured since | its type's own colour |
| the next change of a unit coloured since | RGB kept, whole |
| Burrow; the ethereal Spirit Walker turns corporeal | its type's own colour |
| a burrowed Crypt Fiend, for its owner | whole, also one a script gives alpha 64 |
| a Town Hall is ordered to become a Keep | its type's own colour from the order on |

`unit_look` (`world/unit_tint.c`) says which state draws a unit and at what alpha. `G_UnitTint` takes it instead of the
script's, and `G_SettleUnitTint`, each frame, sets the stored alpha to 255 for good. `G_InitializeUnitVertexColor`
(`g_teamcolor.c`) is the new type's part: the first change clears `UNIT_FLAG_VERTEX_COLOR_OVERRIDE_SET` and leaves the
RGB, so the second sets the type's colour. `G_BeginBuildingUpgradeLook` drops the colour as an upgrade starts.

Not measured: an enemy's burrowed Fiend seen through detection, other units that burrow or submerge, and whether a
state after a change of form ends the RGB that change left (here it stays).

```sh
python3 tools/parity/probes/tint-order.py build build/parity/tint-order.w3x
python3 tools/parity/probes/tint-order.py build build/parity/tint-morph.w3x --probe tint-morph
python3 tools/oww.py retail "$PWD/build/parity/tint-order.w3x" --result tint-order.txt --timeout 300 --video build/tint.mkv
python3 tools/parity/probes/tint-order.py read PHASE0.png PHASE1.png PHASE2.png PHASE3.png
```

## Persistence

`vertex_color` and `vertex_color_set` live in the Warcraft III `edict_t`, so save/load preserves both the RGBA value and the distinction between unset and explicit alpha zero. Save format version 17 accompanies the changed WC3 edict layout and rejects older incompatible records rather than interpreting shifted bytes.

## Verification

Automated coverage is provided without retail assets:

- `wc3_api.set_unit_vertex_color_publishes_clamped_rgba` checks JASS argument consumption, clamping, alpha zero, and WC3 datagram publication;
- `wc3_save.field_vertex_tint_round_trip` checks persistence;
- `wc3_tint_fades.*`, `wc3_shadowmeld.*` and `wc3_portrait_anim_tint.*` check the states' tints, fades and portraits;
- `wc3_tint_fades.*`, `wc3_burrow_invisible.*` and `wc3_bot_building_upgrade.an_upgrade_ends_a_scripts_colour` check
  what states and new types leave of a script's colour.

Manual map check:

```jass
call SetUnitVertexColor(u, 255, 255, 255, 128)
call TriggerSleepAction(2.00)
call SetUnitVertexColor(u, 255, 255, 255, 0)
call TriggerSleepAction(2.00)
call SetUnitVertexColor(u, 255, 255, 255, 255)
```

Expected result: the unit becomes approximately half-transparent, then visually transparent, then opaque again while remaining the same simulation entity throughout.
