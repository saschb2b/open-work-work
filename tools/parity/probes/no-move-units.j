//===========================================================================
// PROBE (issue #2900): which units have no Move ability, whether those turn their body, and when one lets go of a
// target that leaves its range. For each type: the level of its Move ability (Amov), whether it takes a move order, its
// facing 2 s after SetUnitFacing 90, and its facing 2 s after an attack order on an Ogre standing at 0 degrees.
// Then a Serpent Ward and a Guard Tower attack an Ogre that jumps out of range between two shots.
//
// A custom object file changes one value per type, so the stock ones do not decide alone:
//   hfoo.umvs=0 (no speed, turns 0.6), hrif.umvr=0 (speed, no turn rate), hsor.umvt= (speed, no movement type),
//   osp1.umvr=0.5 (a ward with a turn rate), opeo.umvs=0 and opeo.umvr=0 (neither)
// Built and run as docs/games/warcraft-3/turret-heads.md says.
//===========================================================================
// globals
//     unit nm_unit = null
//     unit nm_foe = null
//     integer nm_at = 0
//     integer nm_step = 0
//     integer array nm_type
//     integer array nm_order
//     real nm_clock = 0.0
//     trigger nm_hit = null
// endglobals

function NM_Out takes string s returns nothing
    call Preload("PROBE " + s)
endfunction

function NM_Bool takes boolean b returns string
    if b then
        return "yes"
    endif
    return "no"
endfunction

function NM_Foe takes real x returns nothing
    set nm_foe = CreateUnit(Player(PLAYER_NEUTRAL_AGGRESSIVE), 'ogru', x, -2880.0, 180.0)
    call SetUnitPathing(nm_foe, false)
    call SetUnitX(nm_foe, x)
    call SetUnitY(nm_foe, -2880.0)
    call PauseUnit(nm_foe, true)
endfunction

function NM_Clear takes nothing returns nothing
    call RemoveUnit(nm_unit)
    if nm_foe != null then
        call RemoveUnit(nm_foe)
    endif
    set nm_unit = null
    set nm_foe = null
endfunction

function NM_Finish takes nothing returns nothing
    call NM_Out("done S end")
    call PreloadGenEnd("no-move-units.txt")
endfunction

// Every 0.1 s the order of the attacker: the first moment it is no longer the attack.
function NM_Sample takes nothing returns nothing
    local integer order = GetUnitCurrentOrder(nm_unit)
    set nm_clock = nm_clock + 0.1
    if order != nm_order[0] then
        call NM_Out("range " + I2S(nm_at) + " order " + I2S(order) + " after " + R2SW(nm_clock, 1, 1))
        set nm_order[0] = order
    endif
    if nm_clock > 4.0 then
        call PauseTimer(GetExpiredTimer())
        call DestroyTimer(GetExpiredTimer())
        call NM_Clear()
        set nm_at = nm_at + 1
        if nm_at > 1 then
            call NM_Finish()
        else
            call ExecuteFunc("NM_Range")
        endif
    endif
endfunction

// The clock starts at the attack: 0.6 s later, after the shot, the target stands far outside the range.
function NM_Attacked takes nothing returns nothing
    if GetTriggerUnit() == nm_foe and nm_clock < 0.0 then
        set nm_clock = 0.0
        set nm_order[0] = GetUnitCurrentOrder(nm_unit)
        call NM_Out("range " + I2S(nm_at) + " order " + I2S(nm_order[0]))
        call TimerStart(CreateTimer(), 0.1, true, function NM_Sample)
        call TriggerSleepAction(0.0)
    endif
endfunction

function NM_Leave takes nothing returns nothing
    call DestroyTimer(GetExpiredTimer())
    call SetUnitX(nm_foe, -2200.0)
endfunction

function NM_Range takes nothing returns nothing
    if nm_at == 0 then
        set nm_unit = CreateUnit(Player(0), 'osp2', -3700.0, -2880.0, 270.0)
    else
        set nm_unit = CreateUnit(Player(0), 'hgtw', -3700.0, -2880.0, 270.0)
    endif
    call NM_Foe(-3300.0)
    set nm_clock = -1.0
    call TriggerRegisterUnitEvent(nm_hit, nm_foe, EVENT_UNIT_ATTACKED)
    call IssueTargetOrder(nm_unit, "attack", nm_foe)
    call TimerStart(CreateTimer(), 0.6, false, function NM_Leave)
endfunction

function NM_Next takes nothing returns nothing
    local string name = "type " + I2S(nm_at)
    if nm_step == 0 then
        set nm_unit = CreateUnit(Player(0), nm_type[nm_at], -3700.0, -2880.0, 270.0)
        call NM_Out(name + " amov " + I2S(GetUnitAbilityLevel(nm_unit, 'Amov')))
        call NM_Out(name + " move " + NM_Bool(IssuePointOrder(nm_unit, "move", -3700.0, -2700.0)))
        call IssueImmediateOrder(nm_unit, "stop")
        call SetUnitFacing(nm_unit, 90.0)
        set nm_step = 1
        call TimerStart(GetExpiredTimer(), 2.0, false, function NM_Next)
    elseif nm_step == 1 then
        call NM_Out(name + " turned " + I2S(R2I(GetUnitFacing(nm_unit) + 0.5)))
        call NM_Foe(GetUnitX(nm_unit) + 110.0)
        call SetUnitY(nm_foe, GetUnitY(nm_unit))
        call NM_Out(name + " attack " + NM_Bool(IssueTargetOrder(nm_unit, "attack", nm_foe)))
        set nm_step = 2
        call TimerStart(GetExpiredTimer(), 2.0, false, function NM_Next)
    else
        call NM_Out(name + " aimed " + I2S(R2I(GetUnitFacing(nm_unit) + 0.5)))
        call NM_Out(name + " hurt " + NM_Bool(GetUnitState(nm_foe, UNIT_STATE_LIFE) < GetUnitState(nm_foe, UNIT_STATE_MAX_LIFE)))
        call NM_Clear()
        set nm_step = 0
        set nm_at = nm_at + 1
        if nm_type[nm_at] != 0 then
            call TimerStart(GetExpiredTimer(), 0.1, false, function NM_Next)
        else
            call DestroyTimer(GetExpiredTimer())
            set nm_at = 0
            call NM_Range()
        endif
    endif
endfunction

function Probe_Start takes nothing returns nothing
    call PreloadGenClear()
    call PreloadGenStart()
    call FogEnable(false)
    call FogMaskEnable(false)
    set nm_type[0] = 'osp2' // stock ward: spd 0, no turn rate
    set nm_type[1] = 'osp1' // a ward with a turn rate
    set nm_type[2] = 'hfoo' // no speed, turns
    set nm_type[3] = 'hrif' // speed, no turn rate
    set nm_type[4] = 'hsor' // speed and turn rate, no movement type
    set nm_type[5] = 'opeo' // no speed, no turn rate
    set nm_type[6] = 'hmtm' // stock control: speed and turn rate
    set nm_type[7] = 'nfgt' // stock tentacle: spd 0, no turn rate
    set nm_type[8] = 'hgtw' // stock tower
    set nm_type[9] = 'oeye' // stock Sentry Ward: empty speed
    set nm_type[10] = 'nbnb' // stock burrowed Crypt Fiend type: empty speed, turns 0.5
    set nm_type[11] = 'ucrm' // stock burrowed Crypt Fiend: empty speed, turns 0.5
    set nm_hit = CreateTrigger()
    call TriggerAddAction(nm_hit, function NM_Attacked)
    call TimerStart(CreateTimer(), 1.0, false, function NM_Next)
endfunction
