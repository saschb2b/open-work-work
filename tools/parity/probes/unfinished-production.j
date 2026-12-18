// globals
//     unit probe_site = null
// endglobals
function Probe_Site takes nothing returns nothing
    set probe_site = GetConstructingStructure()
endfunction

function Probe_Test takes nothing returns nothing
    local unit ready = CreateUnit(Player(0), 'hbar', -640., -1664., 270.)
    if probe_site != null then
        call Preload("PROBE site found")
        if IssueImmediateOrderById(probe_site, 'hfoo') then
            call Preload("PROBE site accepted")
        else
            call Preload("PROBE site rejected")
        endif
    endif
    if IssueImmediateOrderById(ready, 'hfoo') then
        call Preload("PROBE ready accepted")
    endif
    call Preload("PROBE done S end")
    call PreloadGenEnd("unfinished-production.txt")
endfunction

function Probe_Build takes nothing returns nothing
    local real x = GetStartLocationX(0)
    local real y = GetStartLocationY(0)
    local unit worker = CreateUnit(Player(0), 'hpea', x, y-350., 270.)
    local integer k = 0
    loop
        exitwhen k >= 100
        if IssueBuildOrderById(worker, 'hbar', x-960.+192.*ModuloInteger(k,10), y-960.+192.*(k/10)) then
            call Preload("PROBE build accepted")
            exitwhen true
        endif
        set k = k + 1
    endloop
    call TimerStart(CreateTimer(), 12., false, function Probe_Test)
endfunction

function Probe_Start takes nothing returns nothing
    local trigger t = CreateTrigger()
    local player p = Player(0)
    local real x = GetStartLocationX(0)
    local real y = GetStartLocationY(0)
    local group g = CreateGroup()
    local unit u
    call GroupEnumUnitsOfPlayer(g, Player(PLAYER_NEUTRAL_AGGRESSIVE), null)
    loop
        set u = FirstOfGroup(g)
        exitwhen u == null
        call GroupRemoveUnit(g,u)
        call RemoveUnit(u)
    endloop
    call FogEnable(false)
    call FogMaskEnable(false)
    call FogModifierStart(CreateFogModifierRect(p, FOG_OF_WAR_VISIBLE, GetWorldBounds(), true, false))
    call PreloadGenClear()
    call PreloadGenStart()
    call SetPlayerState(p, PLAYER_STATE_RESOURCE_GOLD, 20000)
    call SetPlayerState(p, PLAYER_STATE_RESOURCE_LUMBER, 20000)
    call CreateUnit(p, 'htow', x, y, 270.)
    call CreateUnit(p, 'hhou', x, y+900., 270.)
    call TriggerRegisterPlayerUnitEvent(t, p, EVENT_PLAYER_UNIT_CONSTRUCT_START, null)
    call TriggerAddAction(t, function Probe_Site)
    call TimerStart(CreateTimer(), 2., false, function Probe_Build)
endfunction
