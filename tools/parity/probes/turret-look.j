//===========================================================================
// PROBE (issue #2900): which way a tower's head points while its target circles it, after the target jumps to the
// other side, and after the target is gone. Cannon Tower, Guard Tower, Serpent Ward and Ancient Protector stand in a
// row; one Knight of Neutral Hostile circles them. A text tag shows the game time. Record it with
// tools/oww.py retail MAP --video; the findings are in docs/games/warcraft-3/turret-heads.md.
//===========================================================================
globals
    unit foe = null
    real clock = 0.0
    texttag tag = null
    constant real ORBIT = 560.0
endglobals

function Place takes real degrees returns nothing
    call SetUnitX(foe, ORBIT * Cos(degrees * bj_DEGTORAD))
    call SetUnitY(foe, ORBIT * Sin(degrees * bj_DEGTORAD))
endfunction

function Tick takes nothing returns nothing
    set clock = clock + 0.02
    call SetTextTagText(tag, R2S(clock), 0.03)
    if clock < 13.0 then
        if clock > 1.0 then
            call Place((clock - 1.0) * 30.0)
        endif
        call SetUnitState(foe, UNIT_STATE_LIFE, 800.0)
    elseif clock < 17.0 then
        call Place(180.0)
        call SetUnitState(foe, UNIT_STATE_LIFE, 800.0)
    elseif foe != null then
        call RemoveUnit(foe)
        set foe = null
    endif
    if clock >= 22.0 then
        call PauseTimer(GetExpiredTimer())
        call PreloadGenEnd("turret-look.txt")
    endif
endfunction

function main takes nothing returns nothing
    call InitBlizzard()
    call PreloadGenClear()
    call PreloadGenStart()
    call FogEnable(false)
    call FogMaskEnable(false)
    call SetSkyModel(null)
    call SuspendTimeOfDay(true)
    call SetFloatGameState(GAME_STATE_TIME_OF_DAY, 12.0)
    call CreateUnit(Player(0), 'hctw', -384.0, 0.0, 270.0)
    call CreateUnit(Player(0), 'hgtw', -128.0, 0.0, 270.0)
    call CreateUnit(Player(0), 'osp2', 96.0, 0.0, 270.0)
    call CreateUnit(Player(0), 'etrp', 320.0, 0.0, 270.0)
    set foe = CreateUnit(Player(PLAYER_NEUTRAL_AGGRESSIVE), 'hkni', ORBIT, 0.0, 180.0)
    call SetUnitPathing(foe, false)
    call PauseUnit(foe, true)
    set tag = CreateTextTag()
    call SetTextTagPos(tag, -700.0, 560.0, 0.0)
    call SetTextTagVisibility(tag, true)
    call ShowInterface(false, 0.0)
    call SetCameraField(CAMERA_FIELD_ANGLE_OF_ATTACK, 290.0, 0.0)
    call SetCameraField(CAMERA_FIELD_TARGET_DISTANCE, 1700.0, 0.0)
    call SetCameraPosition(0.0, 0.0)
    call TimerStart(CreateTimer(), 0.02, true, function Tick)
endfunction

function config takes nothing returns nothing
    call SetPlayers(1)
    call SetTeams(1)
    call SetGamePlacement(MAP_PLACEMENT_TEAMS_TOGETHER)
    call DefineStartLocation(0, 0.0, 0.0)
    call SetPlayerStartLocation(Player(0), 0)
    call SetPlayerColor(Player(0), ConvertPlayerColor(0))
    call SetPlayerRacePreference(Player(0), RACE_PREF_HUMAN)
    call SetPlayerRaceSelectable(Player(0), true)
    call SetPlayerController(Player(0), MAP_CONTROL_USER)
    call SetPlayerTeam(Player(0), 0)
    call SetPlayerSlotAvailable(Player(0), MAP_CONTROL_USER)
    call InitGenericPlayerSlots()
endfunction
