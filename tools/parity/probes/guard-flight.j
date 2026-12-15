// #2014. At 1 s hit each unit once. Log point orders at 0.1 s resolution, including the walk back.
// 0-2 vary the Footman's distance, 3 reverses owners, 4-5 change defender, 6 removes Ghost,
// 7 removes the guard, 8-9 change the attacker's weapon. Pausing the sources prevents extra hits.
// python3 tools/oww.py parity tools/parity/probes/guard-flight.j --record
// globals
// unit array fl_s
// unit array fl_a
// integer fl_n = 0
// integer fl_t = 0
// endglobals
function Fl_Order takes nothing returns nothing
    local integer i = 0
    loop
        exitwhen i == fl_n
        if GetTriggerUnit() == fl_s[i] then
            call Preload("PROBE " + I2S(fl_t) + " i=" + I2S(i) + " order=" + I2S(GetIssuedOrderId()) + " from=" + I2S(R2I(GetUnitX(fl_s[i]))) + " target=" + I2S(R2I(GetOrderPointX())) + " y=" + I2S(R2I(GetOrderPointY())))
        endif
        set i = i+1
    endloop
endfunction
function Fl_Add takes integer id, integer p, real gap returns nothing
    local real y = -600. + 160.*fl_n
    set fl_s[fl_n] = CreateUnit(Player(p),id,0.,y,0.)
    set fl_a[fl_n] = CreateUnit(Player(1-p),'hfoo',-gap,y,0.)
    call PauseUnit(fl_a[fl_n],true)
    call UnitRemoveAbility(fl_s[fl_n],'Aatk')
    call SetUnitAcquireRange(fl_s[fl_n],0.)
    set fl_n = fl_n + 1
endfunction
function Fl_Tick takes nothing returns nothing
    local integer i = 0
    set fl_t = fl_t + 1
    if fl_t == 10 then
        loop
            exitwhen i == fl_n
            call Preload("PROBE " + I2S(i) + " x=" + I2S(R2I(GetUnitX(fl_s[i]))) + " source=" + I2S(R2I(GetUnitX(fl_a[i]))))
            call UnitDamageTarget(fl_a[i],fl_s[i],10.,true,false,ConvertAttackType(1),ConvertDamageType(4),null)
            set i=i+1
        endloop
    endif
    if fl_t == 75 then
        call Preload("PROBE done S end")
        call PreloadGenEnd("guard-flight.txt")
        call PauseTimer(GetExpiredTimer())
    endif
endfunction
function Fl_Remove takes nothing returns nothing
    call RemoveUnit(GetEnumUnit())
endfunction
function Probe_Start takes nothing returns nothing
    local trigger t = CreateTrigger()
    local group g = CreateGroup()
    call GroupEnumUnitsInRect(g,GetWorldBounds(),null)
    call ForGroup(g,function Fl_Remove)
    call PreloadGenClear()
    call PreloadGenStart()
    call FogEnable(false)
    call FogMaskEnable(false)
    call Fl_Add('ushd',1,100.)
    call Fl_Add('ushd',1,400.)
    call Fl_Add('ushd',1,700.)
    call Fl_Add('ushd',0,700.)
    call Fl_Add('hfoo',1,700.)
    call Fl_Add('ewsp',1,700.)
    call Fl_Add('ushd',1,700.)
    call UnitRemoveAbility(fl_s[6],'Agho')
    call Fl_Add('ushd',1,700.)
    call RemoveGuardPosition(fl_s[7])
    call Fl_Add('ushd',1,400.)
    call RemoveUnit(fl_a[8])
    set fl_a[8]=CreateUnit(Player(0),'hrif',-400.,680.,0.)
    call PauseUnit(fl_a[8],true)
    call Fl_Add('ushd',1,400.)
    call RemoveUnit(fl_a[9])
    set fl_a[9]=CreateUnit(Player(0),'odoc',-400.,840.,0.)
    call PauseUnit(fl_a[9],true)
    call TriggerRegisterPlayerUnitEvent(t,Player(1),EVENT_PLAYER_UNIT_ISSUED_POINT_ORDER,null)
    call TriggerRegisterPlayerUnitEvent(t,Player(0),EVENT_PLAYER_UNIT_ISSUED_POINT_ORDER,null)
    call TriggerAddAction(t,function Fl_Order)
    call TimerStart(CreateTimer(),0.1,true,function Fl_Tick)
endfunction
