// #1680. Stagger one in-range Harvest at each melee start to separate the first
// payment from the mine's creation time. Sample entry and two payments at 50 ms.
// globals
//     integer wf_tick = 20
//     unit array wf_mine
//     unit array wf_worker
//     boolean array wf_in
//     integer array wf_gold
// endglobals

function Wf_Tick takes nothing returns nothing
    local integer p = 0
    local integer gold
    local unit m
    set wf_tick = wf_tick + 1
    loop
        exitwhen p == 4
        set m = wf_mine[p]
        if wf_tick == 22 + 7*p then
            set wf_worker[p] = CreateUnit(Player(p), 'ewsp', GetUnitX(m)+160, GetUnitY(m), 180)
            call Preload("PROBE order " + I2S(p) + " " + I2S(wf_tick) + " " + I2S(IntegerTertiaryOp(IssueTargetOrder(wf_worker[p], "harvest", m), 1, 0)))
        endif
        if wf_worker[p] != null and not wf_in[p] and IsUnitHidden(wf_worker[p]) then
            set wf_in[p] = true
            call Preload("PROBE entry " + I2S(p) + " " + I2S(wf_tick))
        endif
        set gold = GetPlayerState(Player(p), PLAYER_STATE_RESOURCE_GOLD)
        if gold != wf_gold[p] then
            call Preload("PROBE gold " + I2S(p) + " " + I2S(wf_tick) + " " + I2S(gold))
            set wf_gold[p] = gold
        endif
        set p = p + 1
    endloop
    if wf_tick == 260 then
        call PauseTimer(GetExpiredTimer())
        call Preload("PROBE done S end")
        call PreloadGenEnd("wisp-first-gold.txt")
    endif
endfunction

function Wf_Find takes nothing returns nothing
    local integer p = 0
    local group g = CreateGroup()
    local unit u
    call PreloadGenClear()
    call PreloadGenStart()
    loop
        exitwhen p == 4
        call GroupEnumUnitsOfPlayer(g, Player(p), null)
        loop
            set u = FirstOfGroup(g)
            exitwhen u == null
            call GroupRemoveUnit(g, u)
            if GetUnitTypeId(u) == 'egol' then
                set wf_mine[p] = u
            elseif GetUnitTypeId(u) == 'ewsp' then
                call RemoveUnit(u)
            endif
        endloop
        call SetPlayerState(Player(p), PLAYER_STATE_RESOURCE_GOLD, 0)
        set p = p + 1
    endloop
    call DestroyGroup(g)
    call TimerStart(CreateTimer(), 0.05, true, function Wf_Tick)
endfunction

function Probe_Start takes nothing returns nothing
    local integer p = 0
    local group g = CreateGroup()
    local unit u
    call GroupEnumUnitsOfPlayer(g, Player(PLAYER_NEUTRAL_AGGRESSIVE), null)
    loop
        set u = FirstOfGroup(g)
        exitwhen u == null
        call GroupRemoveUnit(g, u)
        call RemoveUnit(u)
    endloop
    call DestroyGroup(g)
    loop
        exitwhen p == 4
        call MeleeStartingUnitsNightElf(Player(p), GetStartLocationLoc(p), false, false, false)
        set p = p + 1
    endloop
    call TimerStart(CreateTimer(), 1, false, function Wf_Find)
endfunction
