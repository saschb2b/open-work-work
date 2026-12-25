// How near a Hero must stand to a shop to be its customer (docs/games/warcraft-3/ai-item-rules.md). Heroes of a computer stand
// from the start at one distance each from the middle of an Arcane Vault (reach 600) that belongs to the computer. Row
// `reach HERO DISTANCE` says what the Hero bought and when, in seconds. The Vault's look comes every two seconds.
// Run: tools/oww.py parity shop-reach --ensure --timeout 400 --stock MAP
// --import Scripts/ai-item-rules.ai=tools/parity/probes/ai-item-rules.ai
// (a flat map of 64 tiles whose Player 1 is a computer)
//
// globals
//     timer sre_clock = null
//     unit array sre_h
//     unit array sre_shop
//     string array sre_name
//     string array sre_what
//     integer sre_n = 0
// endglobals

function SRE_Clear takes nothing returns nothing
    call RemoveUnit(GetEnumUnit())
endfunction

function SRE_B takes boolean b returns string
    if b then
        return "true"
    endif
    return "false"
endfunction

function SRE_End takes nothing returns nothing
    call Preload("PROBE done S end")
    call PreloadGenEnd("shop-reach.txt")
endfunction

function SRE_Sold takes nothing returns nothing
    local integer i = 0
    loop
        exitwhen i >= sre_n
        if GetBuyingUnit() == sre_h[i] then
            set sre_what[i] = sre_what[i] + " " + GetItemName(GetSoldItem()) + " at " + R2S(TimerGetElapsed(sre_clock))
        endif
        set i = i + 1
    endloop
endfunction

function SRE_Far takes integer i returns string
    local real x = GetUnitX(sre_h[i]) - GetUnitX(sre_shop[i])
    local real y = GetUnitY(sre_h[i]) - GetUnitY(sre_shop[i])
    return I2S(R2I(SquareRoot(x * x + y * y) + 0.5))
endfunction

function SRE_Room takes integer id, string hero, integer distance returns nothing
    local real x = -2688.0 + 1536.0 * ModuloInteger(sre_n, 4)
    local real y = -2688.0 + 1536.0 * (sre_n / 4)
    set sre_shop[sre_n] = CreateUnit(Player(1), 'hvlt', x, y, 270.0)
    set sre_h[sre_n] = CreateUnit(Player(1), id, GetUnitX(sre_shop[sre_n]) + I2R(distance), GetUnitY(sre_shop[sre_n]), 180.0)
    set sre_name[sre_n] = hero + " " + I2S(distance) + " is " + SRE_Far(sre_n)
    set sre_what[sre_n] = ""
    set sre_n = sre_n + 1
endfunction

function SRE_Look takes nothing returns nothing
    local integer i = 0
    loop
        exitwhen i >= sre_n
        set sre_what[i] = sre_what[i] + " then " + SRE_Far(i)
        set i = i + 1
    endloop
endfunction

function SRE_Rows takes nothing returns nothing
    local integer i = 0
    loop
        exitwhen i >= sre_n
        set sre_what[i] = sre_what[i] + " end " + SRE_Far(i)
        call Preload("PROBE reach " + sre_name[i] + sre_what[i])
        set i = i + 1
    endloop
    call SRE_End()
endfunction

function SRE_Run takes nothing returns nothing
    local trigger t = CreateTrigger()
    set sre_clock = CreateTimer()
    call TriggerRegisterPlayerUnitEvent(t, Player(1), EVENT_PLAYER_UNIT_SELL_ITEM, null)
    call TriggerAddAction(t, function SRE_Sold)
    call SetPlayerState(Player(1), PLAYER_STATE_RESOURCE_GOLD, 50000)
    call SetPlayerState(Player(1), PLAYER_STATE_RESOURCE_LUMBER, 50000)
    call StartMeleeAI(Player(1), "Scripts\\ai-item-rules.ai")
    call CreateUnit(Player(1), 'hcas', 3000.0, 3300.0, 270.0)
    call TimerStart(sre_clock, 1000.0, false, null)
    call SRE_Room('Hpal', "Paladin", 580)
    call SRE_Room('Hpal', "Paladin", 610)
    call SRE_Room('Hpal', "Paladin", 625)
    call SRE_Room('Hpal', "Paladin", 640)
    call SRE_Room('Hpal', "Paladin", 660)
    call SRE_Room('Hpal', "Paladin", 675)
    call SRE_Room('Hpal', "Paladin", 690)
    call SRE_Room('Hpal', "Paladin", 720)
    call SRE_Room('Hpal', "Paladin", 750)
    call SRE_Room('Hpal', "Paladin", 600)
    call SRE_Room('Hpal', "Paladin", 630)
    call SRE_Room('Hpal', "Paladin", 634)
    call TimerStart(CreateTimer(), 1.9, false, function SRE_Look)
    call TimerStart(CreateTimer(), 5.0, false, function SRE_Rows)
endfunction

function Probe_Start takes nothing returns nothing
    local group g = CreateGroup()
    local trigger t = CreateTrigger()
    call GroupEnumUnitsInRect(g, bj_mapInitialPlayableArea, null)
    call ForGroup(g, function SRE_Clear)
    call DestroyGroup(g)
    call PreloadGenClear()
    call PreloadGenStart()
    call TriggerRegisterTimerEvent(t, 0.5, false)
    call TriggerAddAction(t, function SRE_Run)
endfunction
