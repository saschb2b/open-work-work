// #1834, #2313. First acquisition in five pairs per row. The nearer target is a Siege Engine,
// Farm, Guard Tower, Demolisher or Footman. The farther one is always a Footman.
// Rows remove Attack from both, just the near one, just the far one, neither, then pause
// the armed far Footman. Compare again with udty overrides (see crowd-melee.md).
// globals
//     trigger pk_t = null
//     unit array pk_a
//     unit array pk_b
//     unit array pk_first
//     integer pk_n = 0
// endglobals
function PK_Hit takes nothing returns nothing
    local integer i = GetUnitUserData(GetTriggerUnit())
    if pk_first[i] == null then
        set pk_first[i] = GetEventTargetUnit()
    endif
endfunction
function PK_Put takes integer p, integer id, real x, real y returns unit
    local unit u = CreateUnit(Player(p), id, x, y, 0)
    call SetUnitPathing(u, false)
    call SetUnitX(u,x)
    call SetUnitY(u,y)
    return u
endfunction
function PK_Test takes integer id, integer other, integer row returns nothing
    local integer i = pk_n
    local real x = -3000 + ModuloInteger(i,5)*1400
    local real y = -3000 + (i/5)*1400
    local unit u
    local integer q = PLAYER_NEUTRAL_AGGRESSIVE
    set pk_b[i] = PK_Put(q,'hfoo',x+350,y+70)
    set pk_a[i] = PK_Put(q,other,x+200,y-70)
    if row < 2 then
        call UnitRemoveAbility(pk_a[i],'Aatk')
    endif
    if row == 0 or row == 2 then
        call UnitRemoveAbility(pk_b[i],'Aatk')
    endif
    call IssueImmediateOrder(pk_a[i],"holdposition")
    call IssueImmediateOrder(pk_b[i],"holdposition")
    call PauseUnit(pk_b[i],row == 4)
    set u = PK_Put(0,id,x,y)
    call SetUnitUserData(u,i)
    call TriggerRegisterUnitEvent(pk_t,u,EVENT_UNIT_ACQUIRED_TARGET)
    set pk_n = i+1
endfunction
function PK_Done takes nothing returns nothing
    local integer i = 0
    loop
        exitwhen i >= pk_n
        if pk_first[i] == pk_a[i] then
            call Preload("PROBE "+I2S(i)+" other")
        elseif pk_first[i] == pk_b[i] then
            call Preload("PROBE "+I2S(i)+" foot")
        else
            call Preload("PROBE "+I2S(i)+" unknown")
        endif
        set i = i+1
    endloop
    call Preload("PROBE done S end")
    call PreloadGenEnd("acquire-fortified.txt")
endfunction
function PK_Clear takes nothing returns nothing
    call RemoveUnit(GetEnumUnit())
endfunction
function Probe_Start takes nothing returns nothing
    local group g = CreateGroup()
    local integer i = 0
    call GroupEnumUnitsOfPlayer(g,Player(PLAYER_NEUTRAL_AGGRESSIVE),null)
    call ForGroup(g,function PK_Clear)
    call DestroyGroup(g)
    call FogEnable(false)
    call FogMaskEnable(false)
    call PreloadGenClear()
    call PreloadGenStart()
    set pk_t = CreateTrigger()
    call TriggerAddAction(pk_t,function PK_Hit)
    loop
        exitwhen i >= 5
        call PK_Test('hwat','hmtt',i)
        call PK_Test('hwat','hhou',i)
        call PK_Test('hwat','hgtw',i)
        call PK_Test('hwat','ocat',i)
        call PK_Test('hwat','hfoo',i)
        set i = i+1
    endloop
    call TimerStart(CreateTimer(),2,false,function PK_Done)
endfunction
