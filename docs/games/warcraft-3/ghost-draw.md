# Ghost draw: dissipating Heroes and ethereal units

Warcraft III 1.29.2 draws some units as light added onto the scene: what lies under them only ever brightens, and
the model's dark texels vanish. Open Work Work draws them the same way through one entity flag, `EF_ADDITIVE`.

## Who is drawn additive

| Unit | Why | Alpha |
|---|---|---|
| A Hero in its Dissipate move (after the Death clip) | its spirit rising or sinking | `wait / duration`, from `DissipateTime` in `Units\MiscData.txt` |
| An ethereal unit: Spirit Walker's ethereal form (`ospm`), a Banished unit (`BHbn`) | `WC3_STATUS_STATE_ETHEREAL` | 0.5 (`WC3_FADED_ALPHA`), tinted [0.75, 1, 0.5](unit-vertex-color.md#faded-units-and-their-portraits) |

An illusion's Hero, which does not dissipate, keeps the normal draw. Phase Shift, invisibility and Shadowmeld keep
the alpha fade of the [tints](unit-vertex-color.md): their units are not additive.

## What 1.29.2 shows

Measured with probes on an empty map (`maptool -newmap`), every unit owned by the viewer, frames paired by the game
clock (#2177, #2215):

- **Under a dissipating Hero** (Paladin, Blademaster, Death Knight, Demon Hunter) and **under an ethereal unit**, no
  ground pixel darkens except in the unit's shadow, which stays. The Demon Hunter's black parts and the Footman's
  armour do not show; the bright red team colour and cape do.
- **No data selects it.** `Units\MiscData.txt` holds only `DissipateTime=3`; nothing in MiscData, UnitUI or the skin
  tables names an ethereal, ghost or translucent colour, and the models carry no extra material for it (HeroPaladin,
  spiritwalker: TeamColor, Blend and Additive layers only). It is the engine's draw mode, chosen by the unit's state.

## Where it lives

- **Game.** `G_UnitDrawsAdditive` (`units/ghost_draw.c`) decides; `G_CustomizeEntity` (`core/g_main.c`) sets
  `EF_ADDITIVE` in each recipient's copy of the entity state. The alpha still travels in the per-recipient tint
  (`G_UnitTint`), so nothing new goes on the wire: the bit sits in the existing `flags` field.
- **Client.** `V_AddClientEntity` (`client/cl_view.c`) maps `EF_ADDITIVE` to `RF_ADDITIVE`, as it does every other
  entity flag.
- **Renderer.** `MDLX_RenderGeosets` (`r_mdx_geoset.c`) draws an `RF_ADDITIVE` entity in the alpha pass, and
  `MDLX_ApplyLayerState` blends every layer `GL_SRC_ALPHA, GL_ONE` without depth writes or fog. A layer's colour
  is not faded (`BLEND_MODE_ADDALPHA` rules), so the tint's alpha weighs the light. Modulate layers, which can only
  darken, are skipped. The shadow pass (`RENDER_PHASE_LIGHTS`) draws the entity as before, so the shadow stays. The
  instanced path refuses such entities.
