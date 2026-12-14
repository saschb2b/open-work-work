// PROBE (issue #1247): does a caster made beside an enemy that is already attacking cast on its first autocast scan,
// right after it is made, or only 3 s later? aq2.j's Footmen came 0.3 to 0.5 s after the Sorceresses, past that scan.
// At 0 a paused Peasant of player 0 is made in each scene, with an enemy Footman of player 1 beside it, ordered to
// attack it; the caster is made at T (hundredths of a second since the probe's clock started):
//   sorNNN     a Sorceress (Slow on by default) made at NNN = 100, 150, 200
//   bareNNN    a Sorceress without her attack (UnitRemoveAbility 'Aatk') made at NNN = 100, 150
//   priNNN     a Priest (Heal on by default) made at NNN = 100, 150 beside the Peasant, which is wounded at 0
// Logged: "NAME made T", "NAME order N T" at every change of the caster's GetUnitCurrentOrder (10 ms samples) and
// "NAME effect T" for the caster's first SPELL_EFFECT, for 8 s.
// Run: tools/oww.py parity tools/parity/probes/autocast-birth-foe.j --record
// globals
//     unit array ab_caster
//     unit array ab_peasant
//     string array ab_name
//     string array ab_kind
//     integer array ab_at
//     integer array ab_last
//     boolean array ab_done
//     integer ab_count = 0
//     timer ab_clock = null
//     integer ab_ticks = 0
// endglobals

function Ab_Now takes nothing returns string
    return I2S(R2I(TimerGetElapsed(ab_clock) * 100.0 + 0.5))
endfunction

function Ab_Effect takes nothing returns nothing
    local integer i = 0
    loop
        exitwhen i >= ab_count
        if ab_caster[i] == GetTriggerUnit() and not ab_done[i] then
            set ab_done[i] = true
            call Preload("PROBE " + ab_name[i] + " effect " + Ab_Now())
        endif
        set i = i + 1
    endloop
endfunction

function Ab_Make takes integer i returns nothing
    local real x = GetUnitX(ab_peasant[i]) - 150.0
    local real y = GetUnitY(ab_peasant[i])
    local integer id = 'hsor'
    if ab_kind[i] == "pri" then
        set id = 'hmpr'
    endif
    set ab_caster[i] = CreateUnit(Player(0), id, x, y, 0.0)
    if ab_kind[i] == "bare" then
        call UnitRemoveAbility(ab_caster[i], 'Aatk')
    endif
    call SetUnitState(ab_caster[i], UNIT_STATE_MANA, GetUnitState(ab_caster[i], UNIT_STATE_MAX_MANA))
    set ab_last[i] = GetUnitCurrentOrder(ab_caster[i])
    call Preload("PROBE " + ab_name[i] + " made " + Ab_Now())
endfunction

function Ab_Tick takes nothing returns nothing
    local integer i = 0
    local integer o
    set ab_ticks = ab_ticks + 1
    loop
        exitwhen i >= ab_count
        if ab_at[i] == ab_ticks then
            call Ab_Make(i)
        endif
        if ab_caster[i] != null then
            set o = GetUnitCurrentOrder(ab_caster[i])
            if o != ab_last[i] then
                set ab_last[i] = o
                call Preload("PROBE " + ab_name[i] + " order " + I2S(o) + " " + Ab_Now())
            endif
        endif
        set i = i + 1
    endloop
    if ab_ticks == 800 then
        call PauseTimer(GetExpiredTimer())
        call Preload("PROBE done S end")
        call PreloadGenEnd("autocast-birth-foe.txt")
    endif
endfunction

function Ab_Case takes string kind, integer at returns nothing
    local integer i = ab_count
    local real x = -3500.0 + 700.0 * ModuloInteger(i, 4)
    local real y = -3400.0 + 700.0 * (i / 4)
    local unit foe
    set ab_kind[i] = kind
    set ab_name[i] = kind + I2S(at)
    set ab_at[i] = at
    set ab_done[i] = false
    set ab_caster[i] = null
    set ab_peasant[i] = CreateUnit(Player(0), 'hpea', x, y, 0.0)
    call PauseUnit(ab_peasant[i], true)
    if kind == "pri" then
        call SetWidgetLife(ab_peasant[i], 100.0)
    else
        set foe = CreateUnit(Player(1), 'hfoo', x + 80.0, y, 180.0)
        call IssueTargetOrder(foe, "attack", ab_peasant[i])
    endif
    set ab_count = ab_count + 1
endfunction

function Probe_Start takes nothing returns nothing
    local trigger effect = CreateTrigger()
    call PreloadGenClear()
    call PreloadGenStart()
    call SetPlayerAllianceStateBJ(Player(0), Player(1), bj_ALLIANCE_UNALLIED)
    call SetPlayerAllianceStateBJ(Player(1), Player(0), bj_ALLIANCE_UNALLIED)
    set ab_clock = CreateTimer()
    call TimerStart(ab_clock, 1000.0, false, null)
    call Ab_Case("sor", 100)
    call Ab_Case("sor", 150)
    call Ab_Case("sor", 200)
    call Ab_Case("bare", 100)
    call Ab_Case("bare", 150)
    call Ab_Case("pri", 100)
    call Ab_Case("pri", 150)
    call TriggerRegisterPlayerUnitEvent(effect, Player(0), EVENT_PLAYER_UNIT_SPELL_EFFECT, null)
    call TriggerAddAction(effect, function Ab_Effect)
    call TimerStart(CreateTimer(), 0.01, true, function Ab_Tick)
endfunction
