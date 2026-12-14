// PROBE (issue #1247): when an idle caster's foe autocast comes. autocast-cadence-2.j found an idle Priest's Heal on a
// 3.0 s scan from its creation + 0.22 s; this asks whether Slow and Curse follow the same scan. The clock starts with
// the probe, the casters are made at 0 (T in hundredths of a second):
//   sorNNN   a Sorceress (Slow on by default) without her attack; at NNN an enemy Footman of player 1 is made beside her
//            paused Peasant and ordered to attack it
//   banNNN   the same with a Banshee (Curse)
// NNN = 350, 425, ... 725, past the casters' first 3 s, when 1.29.2 casts no Slow or Curse. Twelve scenes 700 apart.
// Logged: "NAME arrive T", "NAME order N T" at every change of the caster's GetUnitCurrentOrder (10 ms samples) and
// "NAME effect T" for the caster's first SPELL_EFFECT, for 15 s.
// Run: tools/oww.py parity tools/parity/probes/autocast-foe-cadence.j --record
// globals
//     unit array af_caster
//     unit array af_peasant
//     string array af_name
//     integer array af_at
//     integer array af_last
//     boolean array af_done
//     integer af_count = 0
//     timer af_clock = null
//     integer af_ticks = 0
// endglobals

function Af_Now takes nothing returns string
    return I2S(R2I(TimerGetElapsed(af_clock) * 100.0 + 0.5))
endfunction

function Af_Effect takes nothing returns nothing
    local integer i = 0
    loop
        exitwhen i >= af_count
        if af_caster[i] == GetTriggerUnit() and not af_done[i] then
            set af_done[i] = true
            call Preload("PROBE " + af_name[i] + " effect " + Af_Now())
        endif
        set i = i + 1
    endloop
endfunction

function Af_Arrive takes integer i returns nothing
    local real x = GetUnitX(af_peasant[i])
    local real y = GetUnitY(af_peasant[i])
    local unit foe = CreateUnit(Player(1), 'hfoo', x + 80.0, y, 180.0)
    call IssueTargetOrder(foe, "attack", af_peasant[i])
    call Preload("PROBE " + af_name[i] + " arrive " + Af_Now())
endfunction

function Af_Tick takes nothing returns nothing
    local integer i = 0
    local integer o
    set af_ticks = af_ticks + 1
    loop
        exitwhen i >= af_count
        if af_at[i] == af_ticks then
            call Af_Arrive(i)
        endif
        set o = GetUnitCurrentOrder(af_caster[i])
        if o != af_last[i] then
            set af_last[i] = o
            call Preload("PROBE " + af_name[i] + " order " + I2S(o) + " " + Af_Now())
        endif
        set i = i + 1
    endloop
    if af_ticks == 1500 then
        call PauseTimer(GetExpiredTimer())
        call Preload("PROBE done S end")
        call PreloadGenEnd("autocast-foe-cadence.txt")
    endif
endfunction

function Af_Case takes string kind, integer id, integer at returns nothing
    local integer i = af_count
    local real x = -3700.0 + 700.0 * ModuloInteger(i, 4)
    local real y = -3400.0 + 700.0 * (i / 4)
    set af_name[i] = kind + I2S(at)
    set af_at[i] = at
    set af_done[i] = false
    set af_caster[i] = CreateUnit(Player(0), id, x, y, 0.0)
    call UnitRemoveAbility(af_caster[i], 'Aatk')
    call SetUnitState(af_caster[i], UNIT_STATE_MANA, GetUnitState(af_caster[i], UNIT_STATE_MAX_MANA))
    set af_peasant[i] = CreateUnit(Player(0), 'hpea', x + 150.0, y, 0.0)
    call PauseUnit(af_peasant[i], true)
    set af_last[i] = GetUnitCurrentOrder(af_caster[i])
    set af_count = af_count + 1
endfunction

function Probe_Start takes nothing returns nothing
    local trigger effect = CreateTrigger()
    local integer i = 0
    call PreloadGenClear()
    call PreloadGenStart()
    call SetPlayerAllianceStateBJ(Player(0), Player(1), bj_ALLIANCE_UNALLIED)
    call SetPlayerAllianceStateBJ(Player(1), Player(0), bj_ALLIANCE_UNALLIED)
    set af_clock = CreateTimer()
    call TimerStart(af_clock, 1000.0, false, null)
    loop
        exitwhen i > 5
        call Af_Case("sor", 'hsor', 350 + 75 * i)
        call Af_Case("ban", 'uban', 350 + 75 * i)
        set i = i + 1
    endloop
    call TriggerRegisterPlayerUnitEvent(effect, Player(0), EVENT_PLAYER_UNIT_SPELL_EFFECT, null)
    call TriggerAddAction(effect, function Af_Effect)
    call TimerStart(CreateTimer(), 0.01, true, function Af_Tick)
endfunction
