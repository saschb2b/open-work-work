// PROBE (#3185): how far from its caster Chain Lightning jumps, and whom Healing Wave heals next by life.
// Chain Lightning of rank 1 (range 700, area 500) at a Knight 600 away, the next unit on the same line at the given
// distance from the caster: Knights, then a Peasant and a Mountain Giant, whose collision sizes are 16 and 48.
// Healing Wave at a Knight 350 away, the next two or three units of unlike type and life around it, each 200 away.
// Rows: the case, then each hit in its order: the unit by its number of creation, the seconds after the EFFECT, the
// life it lost or won.
// Run: tools/oww.py parity chain-reach --ensure --timeout 200 --stock MAP (flat ground at start 0)
//
// globals
//     timer chr_clock = null
//     timer chr_once = null
//     unit chr_caster = null
//     unit array chr_t
//     real array chr_life
//     string chr_row = ""
//     integer chr_kind = 3
//     integer chr_at = 0
//     integer chr_units = 0
//     real chr_effect = 0.0
// endglobals

function CHR_Clear takes nothing returns nothing
    call RemoveUnit(GetEnumUnit())
endfunction

function CHR_B takes boolean b returns string
    if b then
        return "true"
    endif
    return "false"
endfunction

function CHR_End takes nothing returns nothing
    call Preload("PROBE done S end")
    call PreloadGenEnd("chain-reach.txt")
endfunction

function CHR_Effect takes nothing returns nothing
    set chr_effect = TimerGetElapsed(chr_clock)
endfunction

function CHR_Put takes integer id, real dx, real dy, real life returns nothing
    set chr_units = chr_units + 1
    if chr_kind == 1 then
        set chr_t[chr_units] = CreateUnit(Player(0), id, GetStartLocationX(0) - 600.0 + dx, GetStartLocationY(0) - 700.0 + dy, 180.0)
        if life > 0.0 then
            call SetWidgetLife(chr_t[chr_units], life)
        endif
    else
        set chr_t[chr_units] = CreateUnit(Player(1), id, GetStartLocationX(0) - 600.0 + dx, GetStartLocationY(0) - 700.0 + dy, 180.0)
    endif
    call UnitRemoveAbility(chr_t[chr_units], 'Aatk')
    call SetUnitAcquireRange(chr_t[chr_units], 50.0)
    set chr_life[chr_units] = GetWidgetLife(chr_t[chr_units])
endfunction

function CHR_Look takes nothing returns nothing
    local integer k = 1
    local real v
    loop
        exitwhen k > chr_units
        set v = GetWidgetLife(chr_t[k])
        if RAbsBJ(v - chr_life[k]) > 5.0 then
            set chr_row = chr_row + " | " + I2S(k) + " " + R2SW(TimerGetElapsed(chr_clock) - chr_effect, 1, 1) + "=" + I2S(R2I(v - chr_life[k] + 0.5))
        endif
        set chr_life[k] = v
        set k = k + 1
    endloop
endfunction

function CHR_Order takes nothing returns nothing
    if chr_kind == 1 then
        call IssueTargetOrder(chr_caster, "healingwave", chr_t[1])
    else
        call IssueTargetOrder(chr_caster, "chainlightning", chr_t[1])
    endif
endfunction

function CHR_Next takes nothing returns nothing
    local integer k = 1
    local real far
    if chr_at > 0 then
        call Preload(chr_row)
        call RemoveUnit(chr_caster)
    endif
    loop
        exitwhen k > chr_units
        call RemoveUnit(chr_t[k])
        set k = k + 1
    endloop
    set chr_units = 0
    set chr_at = chr_at + 1
    if chr_at > 20 then
        call PauseTimer(GetExpiredTimer())
        call CHR_End()
        return
    endif
    if chr_at <= 13 then
        set chr_kind = 3
        set chr_caster = CreateUnit(Player(0), 'Ofar', GetStartLocationX(0) - 600.0, GetStartLocationY(0) - 700.0, 0.0)
        call SelectHeroSkill(chr_caster, 'AOcl')
        call CHR_Put('hkni', 600.0, 0.0, 0.0)
        if chr_at <= 7 then
            set far = 830.0 + 10.0 * chr_at
            call CHR_Put('hkni', far, 0.0, 0.0)
            set chr_row = "PROBE chain Knight at " + I2S(R2I(far))
        elseif chr_at <= 10 then
            set far = 820.0 + 16.0 * (chr_at - 7)
            call CHR_Put('hpea', far, 0.0, 0.0)
            set chr_row = "PROBE chain Peasant at " + I2S(R2I(far))
        else
            set far = 852.0 + 16.0 * (chr_at - 10)
            call CHR_Put('emtg', far, 0.0, 0.0)
            set chr_row = "PROBE chain Mountain Giant at " + I2S(R2I(far))
        endif
    else
        set chr_kind = 1
        set chr_caster = CreateUnit(Player(0), 'Oshd', GetStartLocationX(0) - 600.0, GetStartLocationY(0) - 700.0, 0.0)
        call SelectHeroSkill(chr_caster, 'AOhw')
        call CHR_Put('hkni', 350.0, 0.0, 100.0)
        if chr_at == 14 then
            call CHR_Put('hkni', 350.0, 200.0, 500.0)
            call CHR_Put('hfoo', 350.0, -200.0, 320.0)
            call CHR_Put('hpea', 550.0, 0.0, 150.0)
            set chr_row = "PROBE wave Knight 500, Footman 320, Peasant 150"
        elseif chr_at == 15 then
            call CHR_Put('hkni', 350.0, 200.0, 400.0)
            call CHR_Put('hfoo', 350.0, -200.0, 100.0)
            set chr_row = "PROBE wave Knight 400, Footman 100"
        elseif chr_at == 16 then
            call CHR_Put('hpea', 350.0, 200.0, 0.0)
            call CHR_Put('hkni', 350.0, -200.0, 500.0)
            call CHR_Put('hfoo', 550.0, 0.0, 400.0)
            set chr_row = "PROBE wave full Peasant, Knight 500, Footman 400"
        elseif chr_at == 17 then
            call CHR_Put('hkni', 350.0, 200.0, 0.0)
            call CHR_Put('hkni', 350.0, -200.0, 0.0)
            call CHR_Put('hfoo', 850.0, 0.0, 100.0)
            set chr_row = "PROBE wave two full Knights near, Footman 100 behind"
        elseif chr_at == 18 then
            call CHR_Put('hkni', 350.0, 100.0, 700.0)
            call CHR_Put('hkni', 350.0, -450.0, 650.0)
            set chr_row = "PROBE wave Knight 700 near, Knight 650 far"
        elseif chr_at == 19 then
            call CHR_Put('hmpr', 350.0, 200.0, 200.0)
            call CHR_Put('hkni', 350.0, -200.0, 300.0)
            set chr_row = "PROBE wave Priest 200, Knight 300"
        else
            call CHR_Put('hfoo', 350.0, 200.0, 300.0)
            call CHR_Put('hkni', 350.0, -200.0, 500.0)
            set chr_row = "PROBE wave Footman 300, Knight 500"
        endif
    endif
    call UnitRemoveAbility(chr_caster, 'Aatk')
    call SetUnitState(chr_caster, UNIT_STATE_MANA, 1000.0)
    call TimerStart(chr_once, 0.3, false, function CHR_Order)
endfunction

function CHR_Run takes nothing returns nothing
    local trigger t = CreateTrigger()
    set chr_clock = CreateTimer()
    set chr_once = CreateTimer()
    call TriggerRegisterPlayerUnitEvent(t, Player(0), EVENT_PLAYER_UNIT_SPELL_EFFECT, null)
    call TriggerAddAction(t, function CHR_Effect)
    call TimerStart(chr_clock, 1000.0, false, null)
    call TimerStart(CreateTimer(), 0.02, true, function CHR_Look)
    call TimerStart(CreateTimer(), 3.0, true, function CHR_Next)
endfunction

function Probe_Start takes nothing returns nothing
    local group g = CreateGroup()
    local trigger t = CreateTrigger()
    call GroupEnumUnitsInRect(g, bj_mapInitialPlayableArea, null)
    call ForGroup(g, function CHR_Clear)
    call DestroyGroup(g)
    call PreloadGenClear()
    call PreloadGenStart()
    call TriggerRegisterTimerEvent(t, 0.5, false)
    call TriggerAddAction(t, function CHR_Run)
endfunction
