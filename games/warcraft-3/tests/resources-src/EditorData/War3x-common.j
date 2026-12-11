// Test fixture for the map editor's script check (docs/editor/script.md): what The Frozen Throne's War3x.mpq adds in
// its Scripts\common.j after EditorData/War3/Scripts/common.j (games/warcraft-3/game.mk joins them). Retail 1.29.2's
// War3x.mpq and War3.mpq hold the same common.j; this native is the fixture's own, so a script calling it passes
// only when the check reads War3x.mpq's copy, in The Frozen Throne.
native FrozenThroneFixtureNative takes nothing returns nothing
