// PROBE (#3155): what Spawn Spiderling, Spider, Hydra, Hydra Hatchling and Skeleton make, when and where.
// Each carrier stands alone, facing 45 or 200. At 1 s it is killed: by KillUnit, by an enemy's damage, or removed, or it is
// an order. Rows: the case, then every unit that entered the map's region later than the carrier, near it: the seconds since
// the kill, the type (n1 spiderling nspd, n2 spider nspr, h1 hydra nhyd, h2 hatchling nhyh, s skeleton nsce), the owner, its
// place from the carrier's, its facing; S if a summon event named it; then what 3 s later is left of them, with life and
// the orders they have.
// Run: tools/oww.py parity death-spawns --ensure --timeout 200
//
// globals
//     timer dsp_clock = null
//     unit array dsp_u
//     unit array dsp_new
//     integer array dsp_of
//     string array dsp_name
//     string array dsp_how
//     string array dsp_log
//     real array dsp_x
//     real array dsp_y
//     boolean dsp_killed = false
//     integer dsp_n = 0
//     integer dsp_news = 0
//     unit dsp_foe = null
// endglobals

function DSP_Clear takes nothing returns nothing
    call RemoveUnit(GetEnumUnit())
endfunction

function DSP_B takes boolean b returns string
    if b then
        return "true"
    endif
    return "false"
endfunction

function DSP_End takes nothing returns nothing
    call Preload("PROBE done S end")
    call PreloadGenEnd("death-spawns.txt")
endfunction

function DSP_Kind takes unit u returns string
    local integer id = GetUnitTypeId(u)
    if id == 'nspd' then
        return "n1"
    elseif id == 'nspr' then
        return "n2"
    elseif id == 'nhyd' then
        return "h1"
    elseif id == 'nhyh' then
        return "h2"
    elseif id == 'nsce' then
        return "s"
    elseif id == 0 then
        return "gone"
    endif
    return UnitId2String(id)
endfunction

function DSP_Near takes unit u returns integer
    local integer i = 1
    loop
        exitwhen i > dsp_n
        if RAbsBJ(GetUnitX(u) - dsp_x[i]) < 350.0 and RAbsBJ(GetUnitY(u) - dsp_y[i]) < 300.0 then
            return i
        endif
        set i = i + 1
    endloop
    return 0
endfunction

function DSP_Enter takes nothing returns nothing
    local unit u = GetTriggerUnit()
    local integer i
    if not dsp_killed then
        return
    endif
    set i = DSP_Near(u)
    set dsp_news = dsp_news + 1
    set dsp_new[dsp_news] = u
    set dsp_of[dsp_news] = i
    set dsp_log[i] = dsp_log[i] + " " + R2SW(TimerGetElapsed(dsp_clock), 1, 2) + "=" + DSP_Kind(u) + " p" + I2S(GetPlayerId(GetOwningPlayer(u))) + " (" + R2SW(GetUnitX(u) - dsp_x[i], 1, 0) + "," + R2SW(GetUnitY(u) - dsp_y[i], 1, 0) + ") f" + R2SW(GetUnitFacing(u), 1, 0)
endfunction

function DSP_Summon takes nothing returns nothing
    local integer i = DSP_Near(GetSummonedUnit())
    set dsp_log[i] = dsp_log[i] + " S" + DSP_Kind(GetSummoningUnit())
endfunction

function DSP_Put takes string name, integer id, integer abil, string how, real facing, integer owner returns nothing
    set dsp_n = dsp_n + 1
    set dsp_x[dsp_n] = 64.0 * R2I(GetStartLocationX(0) / 64.0) - 1600.0 + 768.0 * ModuloInteger(dsp_n, 5)
    set dsp_y[dsp_n] = 64.0 * R2I(GetStartLocationY(0) / 64.0) - 128.0 - 640.0 * (dsp_n / 5)
    set dsp_u[dsp_n] = CreateUnit(Player(owner), id, dsp_x[dsp_n], dsp_y[dsp_n], facing)
    if abil != 0 then
        call UnitAddAbility(dsp_u[dsp_n], abil)
    endif
    call SetUnitAcquireRange(dsp_u[dsp_n], 50.0)
    set dsp_name[dsp_n] = name
    set dsp_how[dsp_n] = how
    set dsp_log[dsp_n] = ""
endfunction

function DSP_Rows takes nothing returns nothing
    local integer i = 1
    local integer k
    loop
        exitwhen i > dsp_n
        set k = 1
        set dsp_log[i] = dsp_log[i] + " | after"
        loop
            exitwhen k > dsp_news
            if dsp_of[k] == i then
                set dsp_log[i] = dsp_log[i] + " " + DSP_Kind(dsp_new[k]) + " " + R2SW(GetWidgetLife(dsp_new[k]), 1, 0) + "/" + R2SW(GetUnitState(dsp_new[k], UNIT_STATE_MAX_LIFE), 1, 0) + " o" + I2S(GetUnitCurrentOrder(dsp_new[k])) + " s" + DSP_B(IsUnitType(dsp_new[k], UNIT_TYPE_SUMMONED))
            endif
            set k = k + 1
        endloop
        call Preload("PROBE " + dsp_name[i] + " " + dsp_how[i] + " |" + dsp_log[i])
        set i = i + 1
    endloop
    call DSP_End()
endfunction

function DSP_Go takes nothing returns nothing
    local integer i = 1
    set dsp_killed = true
    call TimerStart(dsp_clock, 100.0, false, null)
    loop
        exitwhen i > dsp_n
        if dsp_how[i] == "killed" then
            call KillUnit(dsp_u[i])
        elseif dsp_how[i] == "hit" then
            call UnitDamageTarget(dsp_foe, dsp_u[i], 5000.0, true, false, ATTACK_TYPE_CHAOS, DAMAGE_TYPE_UNIVERSAL, WEAPON_TYPE_WHOKNOWS)
        elseif dsp_how[i] == "removed" then
            call RemoveUnit(dsp_u[i])
        elseif dsp_how[i] == "exploded" then
            call SetUnitExploded(dsp_u[i], true)
            call KillUnit(dsp_u[i])
        endif
        set i = i + 1
    endloop
    call TimerStart(CreateTimer(), 3.0, false, function DSP_Rows)
endfunction

function DSP_Run takes nothing returns nothing
    local trigger t = CreateTrigger()
    local region r = CreateRegion()
    set dsp_clock = CreateTimer()
    call RegionAddRect(r, bj_mapInitialPlayableArea)
    call TriggerRegisterEnterRegion(t, r, null)
    call TriggerAddAction(t, function DSP_Enter)
    set t = CreateTrigger()
    call TriggerRegisterPlayerUnitEvent(t, Player(0), EVENT_PLAYER_UNIT_SUMMON, null)
    call TriggerRegisterPlayerUnitEvent(t, Player(PLAYER_NEUTRAL_AGGRESSIVE), EVENT_PLAYER_UNIT_SUMMON, null)
    call TriggerAddAction(t, function DSP_Summon)
    set dsp_foe = CreateUnit(Player(1), 'hfoo', GetStartLocationX(1), GetStartLocationY(1), 0.0)
    call DSP_Put("spiderlings", 'nnwa', 0, "killed", 45.0, 0)
    call DSP_Put("spiderlings", 'nnwa', 0, "hit", 200.0, 0)
    call DSP_Put("spiderlings", 'nnws', 0, "killed", 0.0, PLAYER_NEUTRAL_AGGRESSIVE)
    call DSP_Put("spiderlings", 'nnwa', 0, "removed", 45.0, 0)
    call DSP_Put("spiders", 'nsbm', 0, "killed", 45.0, 0)
    call DSP_Put("spiders", 'nsbm', 0, "hit", 200.0, 0)
    call DSP_Put("hydras", 'nahy', 0, "killed", 45.0, 0)
    call DSP_Put("hydras", 'nahy', 0, "hit", 200.0, 0)
    call DSP_Put("hatchlings", 'hfoo', 'Aspt', "killed", 45.0, 0)
    call DSP_Put("skeleton", 'hfoo', 'Asod', "killed", 45.0, 0)
    call DSP_Put("skeleton", 'hfoo', 'Asod', "hit", 200.0, 0)
    call DSP_Put("spiderlings", 'nnwa', 0, "exploded", 45.0, 0)
    call DSP_Put("a footman with spiderlings", 'hfoo', 'Assp', "killed", 270.0, 0)
    call DSP_Put("a second spider ability", 'nnwa', 'Aspd', "killed", 270.0, 0)
    call TimerStart(CreateTimer(), 1.0, false, function DSP_Go)
endfunction

function Probe_Start takes nothing returns nothing
    local group g = CreateGroup()
    local trigger t = CreateTrigger()
    call GroupEnumUnitsInRect(g, bj_mapInitialPlayableArea, null)
    call ForGroup(g, function DSP_Clear)
    call DestroyGroup(g)
    call PreloadGenClear()
    call PreloadGenStart()
    call TriggerRegisterTimerEvent(t, 0.5, false)
    call TriggerAddAction(t, function DSP_Run)
endfunction
