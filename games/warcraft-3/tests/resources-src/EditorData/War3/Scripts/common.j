// Test fixture for the map editor's script check (docs/editor/script.md): Scripts\common.j as Reign of Chaos's
// War3.mpq holds it, cut to what the fixture maps' scripts call (Maps/Launch-direct.w3m, the codec maps and the
// trigger test_editor_script.c types) and what the script the editor writes for a new map calls
// (docs/editor/map-script.md), which a save checks once a dialog's OK has rewritten it. The check reads the declarations only; the game reads the tests' own
// resources-src/Scripts/common.j. BJassAssert is the tests' native, not retail's. The Frozen Throne's War3x.mpq holds
// this file with EditorData/War3x-common.j after it (games/warcraft-3/game.mk).
type agent              extends handle
type event              extends agent
type player             extends agent
type trigger            extends agent
type triggeraction      extends handle
type triggercondition   extends handle
type boolexpr           extends agent
type conditionfunc      extends boolexpr
type mapcontrol         extends handle
type playerslotstate    extends handle
type playerstate        extends handle
type force              extends handle
type playercolor        extends handle
type racepreference     extends handle
type placement          extends handle

constant native ConvertMapControl       takes integer i returns mapcontrol
constant native ConvertPlayerSlotState  takes integer i returns playerslotstate
constant native ConvertPlayerState      takes integer i returns playerstate
constant native ConvertPlayerColor      takes integer i returns playercolor
constant native ConvertRacePref         takes integer i returns racepreference
constant native ConvertPlacement        takes integer i returns placement

globals
    constant mapcontrol         MAP_CONTROL_USER            = ConvertMapControl(0)
    constant mapcontrol         MAP_CONTROL_COMPUTER        = ConvertMapControl(1)
    constant mapcontrol         MAP_CONTROL_CREEP           = ConvertMapControl(4)
    constant mapcontrol         MAP_CONTROL_NONE            = ConvertMapControl(5)
    constant playerslotstate    PLAYER_SLOT_STATE_EMPTY     = ConvertPlayerSlotState(0)
    constant playerslotstate    PLAYER_SLOT_STATE_PLAYING   = ConvertPlayerSlotState(1)
    constant playerstate        PLAYER_STATE_RESOURCE_GOLD  = ConvertPlayerState(1)
    constant racepreference     RACE_PREF_HUMAN             = ConvertRacePref(1)
    constant placement          MAP_PLACEMENT_TEAMS_TOGETHER = ConvertPlacement(3)
    constant integer            CAMERA_MARGIN_LEFT          = 0
    constant integer            CAMERA_MARGIN_RIGHT         = 1
    constant integer            CAMERA_MARGIN_TOP           = 2
    constant integer            CAMERA_MARGIN_BOTTOM        = 3
endglobals

constant native Player                  takes integer number returns player
native SetPlayerController              takes player whichPlayer, mapcontrol controlType returns nothing
constant native GetPlayerController     takes player whichPlayer returns mapcontrol
constant native GetPlayerSlotState      takes player whichPlayer returns playerslotstate
native SetPlayerState                   takes player whichPlayer, playerstate whichPlayerState, integer value returns nothing
native GetPlayerState                   takes player whichPlayer, playerstate whichPlayerState returns integer
native CreateTrigger                    takes nothing returns trigger
native TriggerRegisterTimerEvent        takes trigger whichTrigger, real timeout, boolean periodic returns event
native Condition                        takes code func returns conditionfunc
native TriggerAddCondition              takes trigger whichTrigger, boolexpr condition returns triggercondition
native TriggerAddAction                 takes trigger whichTrigger, code actionFunc returns triggeraction
native BJassAssert                      takes boolean condition, string message returns nothing
native SetMapName                      takes string name returns nothing
native SetMapDescription               takes string description returns nothing
native SetTeams                        takes integer teamcount returns nothing
native SetPlayers                      takes integer playercount returns nothing
native DefineStartLocation             takes integer whichStartLoc, real x, real y returns nothing
native SetGamePlacement                takes placement whichPlacementType returns nothing
native SetPlayerTeam                   takes player whichPlayer, integer whichTeam returns nothing
native SetPlayerStartLocation          takes player whichPlayer, integer startLocIndex returns nothing
native SetPlayerColor                  takes player whichPlayer, playercolor color returns nothing
native SetPlayerRacePreference         takes player whichPlayer, racepreference whichRacePreference returns nothing
native SetPlayerRaceSelectable         takes player whichPlayer, boolean value returns nothing
native SetCameraBounds                 takes real x1, real y1, real x2, real y2, real x3, real y3, real x4, real y4 returns nothing
constant native GetCameraMargin        takes integer whichMargin returns real
native SetDayNightModels               takes string terrainDNCFile, string unitDNCFile returns nothing
native NewSoundEnvironment             takes string environmentName returns nothing
native SetMapMusic                     takes string musicName, boolean random, integer index returns nothing
native TriggerEvaluate                 takes trigger whichTrigger returns boolean
native TriggerExecute                  takes trigger whichTrigger returns nothing

// What the whole script the editor writes from a map's triggers calls for the Footman, the region and the camera of
// Maps/Launch-generated and for a timer variable (docs/editor/triggers.md): a save checks that script.
type unit               extends agent
type timer              extends agent
type rect               extends agent
type camerasetup        extends handle
type weathereffect      extends handle
type camerafield        extends handle

constant native ConvertCameraField      takes integer i returns camerafield

globals
    constant camerafield        CAMERA_FIELD_TARGET_DISTANCE = ConvertCameraField(0)
    constant camerafield        CAMERA_FIELD_FARZ           = ConvertCameraField(1)
    constant camerafield        CAMERA_FIELD_ANGLE_OF_ATTACK = ConvertCameraField(2)
    constant camerafield        CAMERA_FIELD_FIELD_OF_VIEW  = ConvertCameraField(3)
    constant camerafield        CAMERA_FIELD_ROLL           = ConvertCameraField(4)
    constant camerafield        CAMERA_FIELD_ROTATION       = ConvertCameraField(5)
    constant camerafield        CAMERA_FIELD_ZOFFSET        = ConvertCameraField(6)
endglobals

native CreateTimer                     takes nothing returns timer
native Rect                            takes real minx, real miny, real maxx, real maxy returns rect
native CreateCameraSetup               takes nothing returns camerasetup
native CameraSetupSetField             takes camerasetup whichSetup, camerafield whichField, real value, real duration returns nothing
native CameraSetupSetDestPosition      takes camerasetup whichSetup, real x, real y, real duration returns nothing
native CreateUnit                      takes player id, integer unitid, real x, real y, real face returns unit
native SetUnitColor                    takes unit whichUnit, playercolor whichColor returns nothing
