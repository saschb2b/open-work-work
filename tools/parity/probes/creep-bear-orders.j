// #2325: compare creation orders and a successful Bear Form against a refused Stone Form.
// globals
//     unit array mt_u
// endglobals
function MT_Event takes nothing returns nothing
    call Preload("PROBE order " + I2S(GetPlayerId(GetOwningPlayer(GetTriggerUnit()))) + " " + GetUnitName(GetTriggerUnit()) + " " + I2S(GetIssuedOrderId()))
endfunction
function MT_End takes nothing returns nothing
    local integer i = 0
    loop
        exitwhen i == 4
        call Preload("PROBE type " + I2S(i) + " " + I2S(GetUnitTypeId(mt_u[i])))
        set i = i+1
    endloop
    call Preload("PROBE done S end")
    call PreloadGenEnd("morph-test.txt")
endfunction
function MT_Make takes player p, integer i returns nothing
    local trigger t = CreateTrigger()
    call TriggerRegisterPlayerUnitEvent(t, p, EVENT_PLAYER_UNIT_ISSUED_ORDER, null)
    call TriggerAddAction(t, function MT_Event)
    call SetPlayerTechResearched(p, 'Redc', 2)
    call SetPlayerTechResearched(p, 'Rusg', 1)
    set mt_u[i] = CreateUnit(p,'edoc',i*1500.,0.,270.)
    set mt_u[i+1] = CreateUnit(p,'ugar',i*1500.,500.,270.)
    call Preload("PROBE bear " + I2S(IntegerTertiaryOp(IssueImmediateOrder(mt_u[i],"bearform"),1,0)))
    call Preload("PROBE stone " + I2S(IntegerTertiaryOp(IssueImmediateOrder(mt_u[i+1],"stoneform"),1,0)))
endfunction
function MT_Start takes nothing returns nothing
    call PreloadGenClear()
    call PreloadGenStart()
    call MT_Make(Player(PLAYER_NEUTRAL_AGGRESSIVE),0)
    call MT_Make(Player(1),2)
    call TimerStart(CreateTimer(), 5, false, function MT_End)
endfunction
function Probe_Start takes nothing returns nothing
    call TimerStart(CreateTimer(), 1, false, function MT_Start)
endfunction
