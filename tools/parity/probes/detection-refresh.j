// #1725 #2014. Each detector has a fixed Shade and a second one moved across its boundary.
// Remove attacks so that flight cannot move the controls. Both positions use the actual detector origin.
// python3 tools/oww.py parity tools/parity/probes/detection-refresh.j --record
// globals
// unit array dr_d
// unit array dr_s
// integer array dr_last
// integer dr_t = 0
// endglobals
function DR_Place takes integer i, real gap returns nothing
    local unit d = dr_d[i/2]
    call SetUnitX(dr_s[i],GetUnitX(d)+gap)
    call SetUnitY(dr_s[i],GetUnitY(d))
endfunction

function DR_Tick takes nothing returns nothing
    local integer i = 0
    local integer v
    set dr_t = dr_t+1
    loop
        exitwhen i == 6
        if i/2*2 != i then
            if dr_t == 17 or dr_t == 32 then
                call DR_Place(i,1400.)
            elseif dr_t == 23 or dr_t == 38 then
                call DR_Place(i,600.)
            endif
        endif
        set v = 0
        if IsUnitInvisible(dr_s[i],Player(0)) then
            set v = 1
        endif
        if v != dr_last[i] or dr_t == 45 then
            call Preload("PROBE t="+I2S(dr_t)+" i="+I2S(i)+" hidden="+I2S(v)+" dx="+I2S(R2I(GetUnitX(dr_s[i])-GetUnitX(dr_d[i/2]))))
            set dr_last[i] = v
        endif
        set i = i+1
    endloop
    if dr_t == 45 then
        call Preload("PROBE done S end")
        call PreloadGenEnd("detection-refresh.txt")
        call PauseTimer(GetExpiredTimer())
    endif
endfunction

function DR_Remove takes nothing returns nothing
    call RemoveUnit(GetEnumUnit())
endfunction

function Probe_Start takes nothing returns nothing
    local group g = CreateGroup()
    local integer i = 0
    call GroupEnumUnitsInRect(g,GetWorldBounds(),null)
    call ForGroup(g,function DR_Remove)
    call DestroyGroup(g)
    call PreloadGenClear()
    call PreloadGenStart()
    call FogModifierStart(CreateFogModifierRect(Player(0),FOG_OF_WAR_VISIBLE,GetWorldBounds(),true,false))
    call SetPlayerTechResearched(Player(0),'Rhse',1)
    set dr_d[0] = CreateUnit(Player(0),'ushd',-3100.,-2700.,0.)
    set dr_d[1] = CreateUnit(Player(0),'hgtw',-3100.,-300.,0.)
    call UnitRemoveAbility(dr_d[1],'Aatk')
    set dr_d[2] = CreateUnit(Player(0),'oeye',-3100.,2200.,0.)
    loop
        exitwhen i == 6
        set dr_s[i] = CreateUnit(Player(1),'ushd',0.,I2R(i)*100.,0.)
        call DR_Place(i,400.+200.*(i-i/2*2))
        set dr_last[i] = -1
        set i = i+1
    endloop
    call TimerStart(CreateTimer(),0.1,true,function DR_Tick)
endfunction
