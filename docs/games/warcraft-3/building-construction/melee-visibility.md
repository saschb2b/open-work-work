# Melee visibility versus campaign restrictions

Part of [Building construction](../building-construction.md).

The local `data/WarsmashModEngine` reference keeps a worker's full `Builds` list visible in a melee game,
including structures with unmet prerequisites. `AbstractCAbilityBuild.innerCheckCanUse()` compares each
requirement against the player's unlocked technology count; the command-card visitor's
`missingRequirement()` disables the icon and adds requirement text. Its `techtreeMaximumReached()` instead
sets `omitIconEntirely`. These are separate rules: missing a Keep does not hide an Arcane Sanctum.

The authoritative unit fields are `Builds` (`ubui`), `Requires` (`ureq`), and `Requiresamount` (`urqa`).

Requirement counting follows `UnitProfile.Upgrade` (`uupt`) transitively for completed structures. An upgraded structure therefore continues to satisfy prerequisites on its predecessor: a Keep satisfies a Town Hall requirement, while a Castle satisfies both Keep and Town Hall requirements. This is requirement equivalence only; exact unit-type counts and techtree maximums remain keyed to the actual current rawcode.

`G_PlayerRequirementCount()` builds that set once per requirement (`G_RequirementTypes()` in `g_building.c`): the required rawcode, then every type its `Upgrade` list names, breadth first, each type expanded once, at most `WC3_REQUIREMENT_TYPES` (256) of them. It then counts the player's units whose rawcode is in the set. Maps may make `Upgrade` lists cyclic. Footmen Frenzy 9.0 AI turns its Barracks, Scout Tower, Keep, Castle, the naga buildings and twelve custom copies into a building switcher where all 20 types upgrade into one another. An earlier search ran once per owned unit and only stopped at types already on its current path, so it walked every path through that cycle: about 2.6 million steps per unit. A Tavern's buttons check the next Hero's tier (`Requires1` = `TWN2`, which includes `hkee`) against every unit the player owns, so buying a first Hero froze the game. `wc3_items.tavern_second_hero_tier_settles_cyclic_upgrade_switcher` replays that purchase with the map's 20 rows and 24 Footmen.
They come from the race `*UnitFunc.txt` profiles and unit-object overrides; prerequisite rawcodes can denote
unit/building counts or researched upgrade levels. A missing amount means one. `Requirescount` / `Requires1`
and subsequent tiers are separate tier requirements, not a general hide-locked-buildings option.

Retail 1.29.2 keeps a completed hero in its owner's prerequisite history after JASS `RemoveUnit` (#1928).
With a fresh player, the Orc, Undead and Night Elf altars offer their first heroes without a town hall and
at zero food cap. After one level-1 Blademaster removal, both the Blademaster and Far Seer require Stronghold.
Adding a living Blademaster selects the Fortress tier. Repeated removals of the same type count individually,
and the final authored tier repeats when the history exceeds it. The original command-card survey reaches
Fortress, Black Citadel and Tree of Eternity after cycling through heroes and removing them.

When a scripted removal retires the hero's edict, the owner's history takes its place in the prerequisite
calculation. The altar button, its requirement tooltip and the train order use that same tier. Hero ownership
limits and the few-heroes XP bonus count their own roster as before. The history persists in the client record
of a save. `wc3_altar_hero_history.*` covers the tier transitions, a second player's altar and a reload.

Stock Human archive values checked in both editions:

| Structure | Rawcode | ROC `Requires` | TFT `Requires` |
|---|---|---|---|
| Blacksmith | `hbla` | `htow` (Town Hall) | `htow` |
| Workshop | `harm` | `hkee,hbla` (Keep, Blacksmith) | `hkee,hbla` |
| Arcane Sanctum | `hars` | `hkee` (Keep) | `hkee` |
| Gryphon Aviary | `hgra` | `hcas,hlum` (Castle, Lumber Mill) | `hkee,hlum` (Keep, Lumber Mill) |

ROC Peasants list ten structures; TFT adds `hvlt` (Arcane Vault), which has no prerequisite in the
inspected profile. Campaign omissions are authored restrictions. For example, ROC Human02's
`war3map.j:InitTechTree_Player1` sets `hbla`, `harm`, `hars`, and `hgra` maxima to zero, hiding them
independently of owned structures or research. Do not copy a campaign command-card subset into melee rules.

Bounded verification on Bandit Ridge used the following command, also without `-tft` for ROC:

```sh
build/bin/openwarcraft3 -data 'data/Warcraft III' -tft +map 'Maps/FrozenThrone/(2)BanditRidge.w3x' +idleworker +button CmdBuild +screenshot 10 +com_frame_limit 25
```

Temporary traces immediately after `G_GetBuildCommandState()` confirmed `wc3_build_all=0`, maxima `-1`,
and `BUILD_COMMAND_DISABLED` for Workshop, Sanctum, and Aviary. The Aviary reason was Keep in TFT and Castle
in ROC. The traces were removed after verification. `BUILD_COMMAND_UNAFFORDABLE` remains visible/clickable
so the attempted command can report a resource shortage, matching Warsmash's resource-preview behavior.

Disabled command buttons follow Warsmash's `AbilityDataUI.disable()`: `UI_SetCommandButtonImage()` resolves
the recipient's `CommandButtonDisabledArtPath` skin field and appends `DIS` plus the normal art basename
(for example `DISBTNWorkshop.blp`). The directory comes from `UI\war3skins.txt`, not a hardcoded path.
`UI_WriteCommandButtonFrame()` sends that texture with white modulation, replacing the previous normal
texture/gray tint, and retains the disabled click/hotkey behavior. Enabled buttons keep their original art.
Missing skin data or an overlong derived path produces an explicit diagnostic instead of substituting
enabled artwork.

**A map without the DIS art.** Custom maps often give a unit a model texture or an imported icon as its icon and ship
no `DIS` version (Battle Tanks' tanks use `Vulture.blp`, `SiegeTank.blp`, `Wraith.blp`, `GoliathFire2.blp`). When
`Game_FileExists` does not find the derived path, the button sends the enabled art multiplied by
`UI_DISABLED_ICON_SHADE` (96 of 255) and logs `UI_CommandButtonImage: no <path>; dimming the enabled icon` once per
path. Before, the client failed to load the path and drew its magenta missing-texture checkerboard. 1.29.2 draws its
own missing texture there; 1.32 generates every disabled icon from the enabled one, which this follows for the
missing case only. The `wc3_building.disabled_command_button*` tests cover texture selection, basename-only art,
unchanged input gating, and invalid skin/path handling in both editions (they stub the DIS art as present: the
fixture archive has none); `wc3_command_button_dis_art.*` covers the missing case.
