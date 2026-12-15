// #2535. Run one Clarity order per timer tick so queued callbacks finish before the next case.
// ch=-1 means the original item is absent from slot zero. Mana is truncated to whole points.
// python3 tools/oww.py parity tools/parity/probes/potion-callback.j --record --timeout 40
// globals
//     unit pc_u
//     item pc_i
//     integer pc_n = -1
// endglobals

function PC_Read takes string phase returns nothing
    local integer ch = -1
    local string row = "PROBE c" + I2S(pc_n) + " " + phase + " " + I2S(GetUnitCurrentOrder(pc_u))
    if UnitItemInSlot(pc_u, 0) == pc_i then
        set ch = GetItemCharges(pc_i)
    endif
    call Preload(row + " ch=" + I2S(ch) + " mana=" + I2S(R2I(GetUnitState(pc_u, UNIT_STATE_MANA))))
endfunction

function PC_Unit takes nothing returns nothing
    if GetIssuedOrderId() == 852008 then
        call PC_Read("unit")
    endif
endfunction

function PC_Player takes nothing returns nothing
    if GetIssuedOrderId() == 852008 then
        call PC_Read("player")
        if pc_n == 1 then
            call IssuePointOrder(pc_u, "move", 800, 800)
        elseif pc_n == 2 then
            call RemoveItem(pc_i)
        elseif pc_n == 3 then
            call RemoveUnit(pc_u)
        endif
    endif
endfunction

function PC_Run takes nothing returns nothing
    local trigger t
    set pc_n = pc_n + 1
    if pc_n == 4 then
        call PauseTimer(GetExpiredTimer())
        call Preload("PROBE done S end")
        call PreloadGenEnd("potion-callback.txt")
        return
    endif
    set pc_u = CreateUnit(Player(0), 'Hamg', pc_n * 180., 0., 0.)
    set pc_i = UnitAddItemById(pc_u, 'pclr')
    call SetUnitState(pc_u, UNIT_STATE_MANA, 0.)
    set t = CreateTrigger()
    call TriggerRegisterUnitEvent(t, pc_u, EVENT_UNIT_ISSUED_ORDER)
    call TriggerAddAction(t, function PC_Unit)
    if UnitUseItem(pc_u, pc_i) then
        call PC_Read("yes")
    else
        call PC_Read("no")
    endif
endfunction

function Probe_Start takes nothing returns nothing
    local trigger t = CreateTrigger()
    call PreloadGenClear()
    call PreloadGenStart()
    call TriggerRegisterPlayerUnitEvent(t, Player(0), EVENT_PLAYER_UNIT_ISSUED_ORDER, null)
    call TriggerAddAction(t, function PC_Player)
    call TimerStart(CreateTimer(), 0.3, true, function PC_Run)
endfunction
