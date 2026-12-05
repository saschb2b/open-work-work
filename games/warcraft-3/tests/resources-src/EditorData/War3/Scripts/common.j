// Test fixture for the map editor's script check (docs/editor.md#script): Scripts\common.j as Reign of Chaos's
// War3.mpq holds it, cut to what the fixture maps' scripts call (Maps/Launch-direct.w3m, the codec maps and the
// trigger test_editor_script.c types). The check reads the declarations only; the game reads the tests' own
// resources-src/Scripts/common.j. BJassAssert is the tests' native, not retail's. The Frozen Throne's War3x.mpq holds
// this file with EditorData/War3x-common.j after it (games/warcraft-3/game.mk).
type agent              extends handle
type event              extends agent
type player             extends agent
type trigger            extends agent
type triggeraction      extends handle
type mapcontrol         extends handle
type playerslotstate    extends handle
type playerstate        extends handle

constant native ConvertMapControl       takes integer i returns mapcontrol
constant native ConvertPlayerSlotState  takes integer i returns playerslotstate
constant native ConvertPlayerState      takes integer i returns playerstate

globals
    constant mapcontrol         MAP_CONTROL_USER            = ConvertMapControl(0)
    constant mapcontrol         MAP_CONTROL_COMPUTER        = ConvertMapControl(1)
    constant mapcontrol         MAP_CONTROL_CREEP           = ConvertMapControl(4)
    constant mapcontrol         MAP_CONTROL_NONE            = ConvertMapControl(5)
    constant playerslotstate    PLAYER_SLOT_STATE_EMPTY     = ConvertPlayerSlotState(0)
    constant playerslotstate    PLAYER_SLOT_STATE_PLAYING   = ConvertPlayerSlotState(1)
    constant playerstate        PLAYER_STATE_RESOURCE_GOLD  = ConvertPlayerState(1)
endglobals

constant native Player                  takes integer number returns player
native SetPlayerController              takes player whichPlayer, mapcontrol controlType returns nothing
constant native GetPlayerController     takes player whichPlayer returns mapcontrol
constant native GetPlayerSlotState      takes player whichPlayer returns playerslotstate
native SetPlayerState                   takes player whichPlayer, playerstate whichPlayerState, integer value returns nothing
native CreateTrigger                    takes nothing returns trigger
native TriggerRegisterTimerEvent        takes trigger whichTrigger, real timeout, boolean periodic returns event
native TriggerAddAction                 takes trigger whichTrigger, code actionFunc returns triggeraction
native BJassAssert                      takes boolean condition, string message returns nothing
