// PROBE (#3338): what happens to a Haunted Gold Mine between its last gold and its death. Five Acolytes work, the gold is set
// to 15. Rows: every 0.5 s a word when it changed: time, gold, life, the first Acolyte's order, whether it is at the mine's
// middle; the death event's time.
// Run: tools/oww.py parity mine-last-life --stock "$PWD/build/flat.w3x" --ensure --timeout 200
//
// globals
//     unit array mll_own
//     unit array mll_hand
//     string array mll_log
//     string array mll_old
//     integer mll_n = 0
//     integer mll_tick = 0
// endglobals

function MLL_Clear takes nothing returns nothing
    call RemoveUnit(GetEnumUnit())
endfunction

function MLL_B takes boolean b returns string
    if b then
        return "true"
    endif
    return "false"
endfunction

function MLL_End takes nothing returns nothing
    call Preload("PROBE done S end")
    call PreloadGenEnd("mine-last-life.txt")
endfunction

function MLL_Case takes real x, real y, integer crew, integer gold returns nothing
    local integer k = 0
    local unit u
    set mll_n = mll_n + 1
    set mll_log[mll_n] = ""
    set mll_old[mll_n] = ""
    set mll_own[mll_n] = CreateBlightedGoldmine(Player(1), x, y, 270.0)
    call SetResourceAmount(mll_own[mll_n], gold)
    loop
        exitwhen k == crew
        set u = CreateUnit(Player(1), 'uaco', GetUnitX(mll_own[mll_n]) - 300.0, GetUnitY(mll_own[mll_n]) - 200.0 + 100.0 * k, 0.0)
        call IssueTargetOrderById(u, 852018, mll_own[mll_n])
        set mll_hand[mll_n] = u
        set k = k + 1
    endloop
    set u = null
endfunction

function MLL_Died takes nothing returns nothing
    local integer k = 1
    loop
        exitwhen k > mll_n
        if mll_own[k] == GetTriggerUnit() then
            set mll_log[k] = mll_log[k] + " died at " + R2S(mll_tick * 0.5)
        endif
        set k = k + 1
    endloop
endfunction

function MLL_Look takes nothing returns nothing
    local integer k = 1
    local string now
    set mll_tick = mll_tick + 1
    loop
        exitwhen k > mll_n
        set now = " g" + I2S(GetResourceAmount(mll_own[k])) + " l" + I2S(R2I(GetWidgetLife(mll_own[k]))) + " o" + I2S(GetUnitCurrentOrder(mll_hand[k]))
        if now != mll_old[k] then
            set mll_old[k] = now
            set mll_log[k] = mll_log[k] + " " + R2SW(mll_tick * 0.5, 1, 1) + now + ";"
        endif
        set k = k + 1
    endloop
    if mll_tick == 120 then
        set k = 1
        loop
            exitwhen k > mll_n
            call Preload("PROBE mine " + I2S(k) + SubString(mll_log[k], 0, 220))
            call Preload("PROBE more " + I2S(k) + SubString(mll_log[k], 220, 440))
            set k = k + 1
        endloop
        call MLL_End()
    endif
endfunction

function MLL_Run takes nothing returns nothing
    local trigger t = CreateTrigger()
    call TriggerRegisterPlayerUnitEvent(t, Player(1), EVENT_PLAYER_UNIT_DEATH, null)
    call TriggerAddAction(t, function MLL_Died)
    call MLL_Case(-2200.0, 1500.0, 5, 15)
    call MLL_Case(0.0, 1500.0, 1, 15)
    call MLL_Case(2200.0, 1500.0, 0, 0)
    call TimerStart(CreateTimer(), 0.5, true, function MLL_Look)
endfunction

function Probe_Start takes nothing returns nothing
    local group g = CreateGroup()
    local trigger t = CreateTrigger()
    call GroupEnumUnitsInRect(g, bj_mapInitialPlayableArea, null)
    call ForGroup(g, function MLL_Clear)
    call DestroyGroup(g)
    call PreloadGenClear()
    call PreloadGenStart()
    call TriggerRegisterTimerEvent(t, 0.5, false)
    call TriggerAddAction(t, function MLL_Run)
endfunction
