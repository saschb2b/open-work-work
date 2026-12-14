// PROBE (issue #1247): when an idle Priest's Heal autocast first answers a wound. heal-repeat.j's idle Priest healed
// 2.03 s after its Footman was wounded, autocast.md's 0.52 s after healon with the Footman already wounded. Is there
// a scan on a fixed period whose phase decides the delay, and does a new order or the wound's size move it?
// Twelve Priests of player 0 with Heal's autocast on (the default), each 150 west of a paused own Footman, 700 apart.
// The clock starts at 1 s; then, T in hundredths of a second since then:
//   w0 .. w7   the Footman drops to 100/420 at 0, 25, 50, ... 175
//   s0, s50    it drops to 400/420 (20 short, under Heal's 25) at 0 and at 50
//   mv50       at 50 the Priest is ordered to move 20 west, and the Footman drops to 100/420
//   on100      the Priest's autocast is off from the start; the Footman drops to 100/420 at 0, healon at 100
// Logged: "NAME wound T" and "NAME effect T" (each SPELL_EFFECT of the Priest) for 8 s.
// Run: tools/oww.py parity tools/parity/probes/autocast-cadence.j --record
// globals
//     unit array ac_priest
//     unit array ac_foot
//     string array ac_name
//     integer array ac_at
//     real array ac_life
//     integer ac_count = 0
//     timer ac_clock = null
//     integer ac_ticks = 0
// endglobals

function Ac_Now takes nothing returns string
    return I2S(R2I(TimerGetElapsed(ac_clock) * 100.0 + 0.5))
endfunction

function Ac_Effect takes nothing returns nothing
    local integer i = 0
    loop
        exitwhen i >= ac_count
        if ac_priest[i] == GetTriggerUnit() then
            call Preload("PROBE " + ac_name[i] + " effect " + Ac_Now())
        endif
        set i = i + 1
    endloop
endfunction

function Ac_Tick takes nothing returns nothing
    local integer i = 0
    loop
        exitwhen i >= ac_count
        if ac_at[i] == ac_ticks then
            if ac_name[i] == "mv50" then
                call IssuePointOrder(ac_priest[i], "move", GetUnitX(ac_priest[i]) - 20.0, GetUnitY(ac_priest[i]))
            endif
            call SetWidgetLife(ac_foot[i], ac_life[i])
            call Preload("PROBE " + ac_name[i] + " wound " + Ac_Now())
        endif
        if ac_name[i] == "on100" and ac_ticks == 100 then
            call IssueImmediateOrder(ac_priest[i], "healon")
            call Preload("PROBE on100 healon " + Ac_Now())
        endif
        set i = i + 1
    endloop
    set ac_ticks = ac_ticks + 1
    if ac_ticks == 800 then
        call PauseTimer(GetExpiredTimer())
        call Preload("PROBE done S end")
        call PreloadGenEnd("autocast-cadence.txt")
    endif
endfunction

function Ac_Go takes nothing returns nothing
    call TimerStart(ac_clock, 1000.0, false, null)
    call Ac_Tick()
    call TimerStart(CreateTimer(), 0.01, true, function Ac_Tick)
endfunction

function Ac_Case takes string name, integer at, real life returns nothing
    local integer i = ac_count
    local real x = -3700.0 + 700.0 * ModuloInteger(i, 4)
    local real y = -3400.0 + 700.0 * (i / 4)
    set ac_name[i] = name
    set ac_at[i] = at
    set ac_life[i] = life
    set ac_priest[i] = CreateUnit(Player(0), 'hmpr', x, y, 0.0)
    set ac_foot[i] = CreateUnit(Player(0), 'hfoo', x + 150.0, y, 180.0)
    call SetUnitState(ac_priest[i], UNIT_STATE_MANA, GetUnitState(ac_priest[i], UNIT_STATE_MAX_MANA))
    call PauseUnit(ac_foot[i], true)
    set ac_count = ac_count + 1
endfunction

function Probe_Start takes nothing returns nothing
    local trigger effect = CreateTrigger()
    local integer i = 0
    call PreloadGenClear()
    call PreloadGenStart()
    set ac_clock = CreateTimer()
    loop
        exitwhen i > 7
        call Ac_Case("w" + I2S(i), 25 * i, 100.0)
        set i = i + 1
    endloop
    call Ac_Case("s0", 0, 400.0)
    call Ac_Case("s50", 50, 400.0)
    call Ac_Case("mv50", 50, 100.0)
    call Ac_Case("on100", 0, 100.0)
    call IssueImmediateOrder(ac_priest[11], "healoff")
    call TriggerRegisterPlayerUnitEvent(effect, Player(0), EVENT_PLAYER_UNIT_SPELL_EFFECT, null)
    call TriggerAddAction(effect, function Ac_Effect)
    call TimerStart(CreateTimer(), 1.0, false, function Ac_Go)
endfunction
