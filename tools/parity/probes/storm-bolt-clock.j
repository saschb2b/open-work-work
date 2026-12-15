// Lost Temple #2337. Ten Mountain Kings facing north cast on paused Footmen at 0.5 s.
// Compare the first BPSE sample (20 ms polls) with the distance and time at EFFECT.
// globals
//     unit array bt_h
//     unit array bt_u
//     string array bt_name
//     integer array bt_bpse
//     integer array bt_face
//     integer bt_n = 0
//     integer bt_tick = 0
//     timer bt_clock = null
//     real bt_t0 = 0.0
// endglobals
//===========================================================================
function BT_Now takes nothing returns string
    return R2SW(TimerGetElapsed(bt_clock) - bt_t0, 1, 2)
endfunction

function BT_Add takes string name, real face returns nothing
    local integer i = bt_n
    set bt_h[i] = CreateUnit(Player(0), 'Hmkg', -3000.0 + I2R(i) * 520.0, -3550.0, face)
    set bt_u[i] = CreateUnit(Player(1), 'hfoo', -3000.0 + I2R(i) * 520.0, -3450.0 + I2R(i) * 50.0, 270.0)
    call PauseUnit(bt_u[i], true)
    call SetUnitPathing(bt_h[i], false)
    call SetUnitPathing(bt_u[i], false)
    call SetUnitX(bt_h[i], -3000.0 + I2R(i) * 520.0)
    call SetUnitY(bt_h[i], -3550.0)
    call SetUnitX(bt_u[i], GetUnitX(bt_h[i]))
    call SetUnitY(bt_u[i], -3450.0 + I2R(i) * 50.0)
    call SetUnitAcquireRange(bt_h[i], 0.0)
    call SetUnitAcquireRange(bt_u[i], 0.0)
    call SelectHeroSkill(bt_h[i], 'AHtb')
    call SetUnitState(bt_h[i], UNIT_STATE_MANA, 1000.0)
    set bt_name[i] = name
    set bt_bpse[i] = 0
    set bt_face[i] = 0
    set bt_n = bt_n + 1
endfunction

function BT_Where takes integer i returns string
    local real dx = GetUnitX(bt_u[i]) - GetUnitX(bt_h[i])
    local real dy = GetUnitY(bt_u[i]) - GetUnitY(bt_h[i])
    return " dist=" + I2S(R2I(SquareRoot(dx * dx + dy * dy) + 0.5)) + " facing=" + I2S(R2I(GetUnitFacing(bt_h[i]) + 0.5))
endfunction

function BT_Find takes unit u returns integer
    local integer i = 0
    loop
        exitwhen i >= bt_n
        if bt_h[i] == u then
            return i
        endif
        set i = i + 1
    endloop
    return -1
endfunction

function BT_SpellEvent takes nothing returns nothing
    local integer i = BT_Find(GetTriggerUnit())
    local eventid e = GetTriggerEventId()
    local string k = "endcast"
    if e == EVENT_PLAYER_UNIT_SPELL_CHANNEL then
        set k = "channel"
    elseif e == EVENT_PLAYER_UNIT_SPELL_CAST then
        set k = "cast"
    elseif e == EVENT_PLAYER_UNIT_SPELL_EFFECT then
        set k = "effect"
    elseif e == EVENT_PLAYER_UNIT_SPELL_FINISH then
        set k = "finish"
    endif
    if i >= 0 then
        call Preload("PROBE " + bt_name[i] + " t=" + BT_Now() + " " + k + BT_Where(i))
    endif
    set e = null
endfunction

function BT_Tick takes nothing returns nothing
    local integer i = 0
    local integer f
    set bt_tick = bt_tick + 1
    if bt_tick == 25 then
        set bt_t0 = TimerGetElapsed(bt_clock)
        loop
            exitwhen i >= bt_n
            call Preload("PROBE " + bt_name[i] + " order" + BT_Where(i))
            call IssueTargetOrder(bt_h[i], "thunderbolt", bt_u[i])
            set i = i + 1
        endloop
        set i = 0
    endif
    loop
        exitwhen i >= bt_n
        if GetUnitAbilityLevel(bt_u[i], 'BPSE') != bt_bpse[i] then
            set bt_bpse[i] = GetUnitAbilityLevel(bt_u[i], 'BPSE')
            call Preload("PROBE " + bt_name[i] + " t=" + BT_Now() + " bpse=" + I2S(bt_bpse[i]) + BT_Where(i))
        endif
        set f = R2I(GetUnitFacing(bt_h[i]) + 0.5)
        if f != bt_face[i] then
            set bt_face[i] = f
            if bt_tick >= 25 then
                call Preload("PROBE " + bt_name[i] + " t=" + BT_Now() + " facing=" + I2S(f))
            endif
        endif
        set i = i + 1
    endloop
    if bt_tick == 150 then
        call Preload("PROBE done S end")
        call PreloadGenEnd("storm-bolt-timing.txt")
        call PauseTimer(GetExpiredTimer())
    endif
endfunction

function BT_Remove takes nothing returns nothing
    if GetOwningPlayer(GetEnumUnit()) == Player(PLAYER_NEUTRAL_AGGRESSIVE) then
        call RemoveUnit(GetEnumUnit())
    endif
endfunction

function Probe_Start takes nothing returns nothing
    local trigger e = CreateTrigger()
    local group g = CreateGroup()
    call PreloadGenClear()
    call PreloadGenStart()
    call GroupEnumUnitsInRect(g, GetWorldBounds(), null)
    call ForGroup(g, function BT_Remove)
    call DestroyGroup(g)
    set bt_clock = CreateTimer()
    call TimerStart(bt_clock, 1000.0, false, null)
    loop
        exitwhen bt_n >= 10
        call BT_Add("bolt" + I2S(bt_n), 90.0)
    endloop
    call TriggerRegisterPlayerUnitEvent(e, Player(0), EVENT_PLAYER_UNIT_SPELL_CHANNEL, null)
    call TriggerRegisterPlayerUnitEvent(e, Player(0), EVENT_PLAYER_UNIT_SPELL_CAST, null)
    call TriggerRegisterPlayerUnitEvent(e, Player(0), EVENT_PLAYER_UNIT_SPELL_EFFECT, null)
    call TriggerRegisterPlayerUnitEvent(e, Player(0), EVENT_PLAYER_UNIT_SPELL_FINISH, null)
    call TriggerRegisterPlayerUnitEvent(e, Player(0), EVENT_PLAYER_UNIT_SPELL_ENDCAST, null)
    call TriggerAddAction(e, function BT_SpellEvent)
    call TimerStart(CreateTimer(), 0.02, true, function BT_Tick)
endfunction
