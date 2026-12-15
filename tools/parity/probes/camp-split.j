// #1916. Lost Temple, full camp, three Footmen. Log the shared alert and every later switch.
// globals
//     trigger sp_t = null
//     unit sp_b = null
//     unit sp_h = null
//     timer sp_clock = CreateTimer()
// endglobals
function SP_Log takes nothing returns nothing
    local unit u = GetTriggerUnit()
    local unit v = GetEventTargetUnit()
    call Preload("PROBE "+R2S(TimerGetElapsed(sp_clock))+" "+I2S(R2I(GetUnitX(u)))+" "+I2S(R2I(GetUnitY(u)))+" to "+I2S(R2I(GetUnitX(v))))
endfunction
function SP_Add takes nothing returns nothing
    local unit u = GetEnumUnit()
    if GetOwningPlayer(u) == Player(PLAYER_NEUTRAL_AGGRESSIVE) then
        call TriggerRegisterUnitEvent(sp_t,u,EVENT_UNIT_ACQUIRED_TARGET)
        call Preload("PROBE start "+I2S(GetUnitTypeId(u))+" "+I2S(R2I(GetUnitX(u)))+" "+I2S(R2I(GetUnitY(u))))
    endif
endfunction
function SP_Done takes nothing returns nothing
    call Preload("PROBE life "+I2S(R2I(GetWidgetLife(sp_b)))+" "+I2S(R2I(GetWidgetLife(sp_h)))+" food "+I2S(GetPlayerState(Player(0),PLAYER_STATE_RESOURCE_FOOD_USED)))
    call Preload("PROBE done S end")
    call PreloadGenEnd("split.txt")
endfunction
function Probe_Start takes nothing returns nothing
    local group g = CreateGroup()
    call PreloadGenClear()
    call PreloadGenStart()
    call SetFloatGameState(GAME_STATE_TIME_OF_DAY,12)
    set sp_t = CreateTrigger()
    call TriggerAddAction(sp_t,function SP_Log)
    call GroupEnumUnitsInRange(g,-6600,-2800,800,null)
    call ForGroup(g,function SP_Add)
    call SetPlayerState(Player(0),PLAYER_STATE_RESOURCE_GOLD,5000)
    set sp_h = CreateUnit(Player(0),'htow',-6848,-2432,0)
    set sp_b = CreateUnit(Player(0),'hbar',-6272,-3072,0)
    call IssueImmediateOrderById(sp_b,'hfoo')
    call IssueImmediateOrderById(sp_b,'hfoo')
    call IssueImmediateOrderById(sp_b,'hfoo')
    call TimerStart(sp_clock,22,false,function SP_Done)
endfunction
