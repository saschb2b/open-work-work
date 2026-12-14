//===========================================================================
// PROBE: how much of its attack sequence an attacker plays after the hit or the shot. One attacker at a time stands
// at the camera's centre and is ordered onto a paused enemy Footman (kept at full life) 300 away, or 90 for melee,
// for 5 s:
//   0 Forest Troll (nftr: missile, Attack - 1 1.5 s, dmgpt1 0.3, backSw1 0.3, cool1 1.6)
//   1 Firelord (Nfir: missile, Attack 1.167 s, dmgpt1 0.5, backSw1 0.54, cool1 1.8)
//   2 Goblin Alchemist (Nalc: normal, attack one 1.333 s, dmgpt1 0.35, backSw1 0.65, cool1 2.5)
//   3 Forest Troll told "stop" 0.15 s after its first shot (0.45 s after the swing)
//   4 Forest Troll told to move 200 west 0.15 s after its first shot
// Logged: each swing (EVENT_PLAYER_UNIT_ATTACKED) and each order, seconds since the round began. Watched on a
// recording (tools/oww.py retail MAP --video F.mkv --video-fps 60): whether the attack sequence plays to its end, to
// dmgpt + backsw, or is cut at the shot, and what a stop or a move does to it.
// Build the map with tools/oww_parity.py's prepare (the probe spliced into Lost Temple), run it with --video.
//
// globals
//         unit aat_unit = null
//         unit aat_foe = null
//         integer aat_round = 0
//         integer aat_cur = -1
//         integer aat_swings = 0
//         timer aat_clock = null
// endglobals
//===========================================================================
function Aat_Now takes nothing returns string
    return R2SW(TimerGetElapsed(aat_clock), 1, 3)
endfunction

function Aat_Interrupt takes nothing returns nothing
    if aat_cur == 4 then
        call IssuePointOrder(aat_unit, "move", GetUnitX(aat_unit) - 200.0, GetUnitY(aat_unit))
    else
        call IssueImmediateOrder(aat_unit, "stop")
    endif
    call Preload("PROBE interrupt t=" + Aat_Now() + " order=" + I2S(GetUnitCurrentOrder(aat_unit)))
endfunction

function Aat_Swing takes nothing returns nothing
    if GetAttacker() != aat_unit then
        return
    endif
    set aat_swings = aat_swings + 1
    call Preload("PROBE swing t=" + Aat_Now() + " n=" + I2S(aat_swings))
    if aat_swings == 1 and aat_cur >= 3 then
        call TimerStart(CreateTimer(), 0.45, false, function Aat_Interrupt)
    endif
endfunction

function Aat_Heal takes nothing returns nothing
    if aat_foe != null then
        call SetUnitState(aat_foe, UNIT_STATE_LIFE, GetUnitState(aat_foe, UNIT_STATE_MAX_LIFE))
    endif
endfunction

function Aat_Round takes nothing returns nothing
    local integer id = 'nftr'
    local real gap = 300.0
    if aat_unit != null then
        call RemoveUnit(aat_unit)
        call RemoveUnit(aat_foe)
    endif
    if aat_round == 5 then
        call PauseTimer(GetExpiredTimer())
        call Preload("PROBE done")
        call PreloadGenEnd("attackanimtail.txt")
        return
    endif
    if aat_round == 1 then
        set id = 'Nfir'
    elseif aat_round == 2 then
        set id = 'Nalc'
        set gap = 90.0
    endif
    set aat_swings = 0
    set aat_cur = aat_round
    set aat_unit = CreateUnit(Player(0), id, -800.0, -200.0, 0.0)
    set aat_foe = CreateUnit(Player(PLAYER_NEUTRAL_AGGRESSIVE), 'hfoo', -800.0 + gap, -200.0, 180.0)
    call SetUnitInvulnerable(aat_unit, true)
    call PauseUnit(aat_foe, true)
    call TimerStart(aat_clock, 1000.0, false, null)
    call Preload("PROBE round " + I2S(aat_round) + " unit=" + UnitId2String(id) + " ok=" + I2S(IntegerTertiaryOp(IssueTargetOrder(aat_unit, "attack", aat_foe), 1, 0)))
    set aat_round = aat_round + 1
endfunction

function Probe_Start takes nothing returns nothing
    local trigger t = CreateTrigger()
    call PreloadGenClear()
    call PreloadGenStart()
    set aat_clock = CreateTimer()
    call FogEnable(false)
    call FogMaskEnable(false)
    call SetFloatGameState(GAME_STATE_TIME_OF_DAY, 12.0)
    call SuspendTimeOfDay(true)
    call SetCameraPosition(-700.0, -200.0)
    call SetCameraField(CAMERA_FIELD_TARGET_DISTANCE, 900.0, 0.0)
    call TriggerRegisterPlayerUnitEvent(t, Player(PLAYER_NEUTRAL_AGGRESSIVE), EVENT_PLAYER_UNIT_ATTACKED, null)
    call TriggerAddAction(t, function Aat_Swing)
    call TimerStart(CreateTimer(), 0.1, true, function Aat_Heal)
    call TimerStart(CreateTimer(), 5.0, true, function Aat_Round)
endfunction
