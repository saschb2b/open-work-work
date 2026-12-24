// Which trees a computer's Wisps are sent to at the top start of Lost Temple, and what they do at one they cannot reach
// (#3431). Player(1) plays elf.ai from a melee start there. A row names each order of a Wisp at a tree, with the places
// of both; every 20 s one row gives the lumber and the place and order of every Wisp.
// Run with: python3 tools/oww.py parity ai-wisp-trees
// globals
//     integer wt_age = 0
//     unit array wt_wisp
//     integer wt_n = 0
//     timer wt_clock = null
// endglobals

function WT_Number takes unit u returns integer
    local integer i = 1
    loop
        exitwhen i > wt_n or wt_wisp[i] == u
        set i = i + 1
    endloop
    if i > wt_n then
        set wt_n = i
        set wt_wisp[i] = u
    endif
    return i
endfunction

function WT_At takes real x, real y returns string
    return "(" + I2S(R2I(x)) + ", " + I2S(R2I(y)) + ")"
endfunction

function WT_Order takes nothing returns nothing
    local unit u = GetTriggerUnit()
    local destructable d = GetOrderTargetDestructable()
    if GetUnitTypeId(u) == 'ewsp' and d != null then
        call Preload("PROBE " + R2SW(TimerGetElapsed(wt_clock), 1, 1) + " wisp " + I2S(WT_Number(u)) + " " + OrderId2String(GetIssuedOrderId()) + " from " + WT_At(GetUnitX(u), GetUnitY(u)) + " at the tree " + WT_At(GetDestructableX(d), GetDestructableY(d)))
    endif
endfunction

function WT_Step takes nothing returns nothing
    local integer i = 1
    local string s = ""
    set wt_age = wt_age + 20
    loop
        exitwhen i > wt_n
        if i == 12 then
            call Preload("PROBE at " + I2S(wt_age) + s)
            set s = " more"
        endif
        set s = s + " " + I2S(i) + ":" + WT_At(GetUnitX(wt_wisp[i]), GetUnitY(wt_wisp[i])) + I2S(GetUnitCurrentOrder(wt_wisp[i]) - 851900)
        set i = i + 1
    endloop
    call Preload("PROBE at " + I2S(wt_age) + s)
    call Preload("PROBE at " + I2S(wt_age) + " lumber " + I2S(GetPlayerState(Player(1), PLAYER_STATE_LUMBER_GATHERED)))
    if wt_age >= 200 then
        call PauseTimer(GetExpiredTimer())
        call Preload("PROBE done S end")
        call PreloadGenEnd("ai-wisp-trees.txt")
    endif
endfunction

function Probe_Start takes nothing returns nothing
    local trigger t = CreateTrigger()
    local integer i = 0
    local integer best = 0
    local real far = 99999999.0
    local real dx
    local real dy
    call PreloadGenClear()
    call PreloadGenStart()
    loop
        exitwhen i >= 4
        set dx = GetStartLocationX(i) + 640.0
        set dy = GetStartLocationY(i) - 6464.0
        if dx * dx + dy * dy < far then
            set far = dx * dx + dy * dy
            set best = i
        endif
        set i = i + 1
    endloop
    set wt_clock = CreateTimer()
    call TimerStart(wt_clock, 100000.0, false, null)
    call TriggerRegisterPlayerUnitEvent(t, Player(1), EVENT_PLAYER_UNIT_ISSUED_TARGET_ORDER, null)
    call TriggerAddAction(t, function WT_Order)
    call Preload("PROBE start " + WT_At(GetStartLocationX(best), GetStartLocationY(best)))
    call MeleeStartingUnitsNightElf(Player(1), GetStartLocationLoc(best), true, true, false)
    call SetPlayerState(Player(1), PLAYER_STATE_RESOURCE_GOLD, 500)
    call SetPlayerState(Player(1), PLAYER_STATE_RESOURCE_LUMBER, 150)
    call StartMeleeAI(Player(1), "elf.ai")
    call TimerStart(CreateTimer(), 20.0, true, function WT_Step)
endfunction
