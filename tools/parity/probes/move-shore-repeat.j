// #685. Repeat the same shore order on (4)LostTemple. Scenes 0, 1 and 4 are solo, 2 and 3 include
// the other s4 orders. Scenes 1 and 3 wait one second before ordering. Rows as in move-shore.j.
// globals
// integer scene = 0
// integer tick = 0
// unit array people
// endglobals
function Wipe takes nothing returns nothing
    if not IsUnitType(GetEnumUnit(), UNIT_TYPE_STRUCTURE) then
        call RemoveUnit(GetEnumUnit())
    endif
endfunction
function CheckShore takes nothing returns nothing
    local integer i = 0
    local boolean others = scene == 2 or scene == 3
    if tick == 0 then
        if others then
            set people[0] = CreateUnit(Player(0),'hpea',-2624.,-326.,270.)
            set people[1] = CreateUnit(Player(0),'hpea',-1500.,1232.,180.)
        endif
        set people[2] = CreateUnit(Player(0),'hpea',1600.,-6400.,0.)
        if others then
            set people[3] = CreateUnit(Player(0),'hpea',-3900.,-1040.,180.)
        endif
    endif
    if tick == ModuloInteger(scene,2) then
        if others then
            call IssuePointOrder(people[0],"move",-2624.,-826.)
            call IssuePointOrder(people[1],"move",-2384.,1232.)
        endif
        call IssuePointOrder(people[2],"move",3728.,-7024.)
        if others then
            call IssuePointOrder(people[3],"move",-4912.,-1040.)
        endif
    endif
    call Preload("PROBE " + I2S(scene) + " " + I2S(tick) + " " + I2S(R2I(GetUnitX(people[2]))) + " " + I2S(R2I(GetUnitY(people[2]))) + " " + I2S(GetUnitCurrentOrder(people[2])) + " " + R2S(GetWidgetLife(people[2])))
    set tick = tick+1
    if tick >= 11 then
        loop
            exitwhen i > 3
            if people[i] != null then
                call RemoveUnit(people[i])
                set people[i] = null
            endif
            set i = i+1
        endloop
        set tick = 0
        set scene = scene+1
        if scene >= 5 then
            call PauseTimer(GetExpiredTimer())
            call Preload("PROBE done S end")
            call PreloadGenEnd("delay.txt")
        endif
    endif
endfunction
function Probe_Start takes nothing returns nothing
    local integer p = 0
    local group g = CreateGroup()
    loop
        exitwhen p >= bj_MAX_PLAYER_SLOTS
        call GroupEnumUnitsOfPlayer(g, Player(p), null)
        call ForGroup(g, function Wipe)
        call GroupClear(g)
        set p = p + 1
    endloop
    call DestroyGroup(g)
    call PreloadGenClear()
    call PreloadGenStart()
    call TimerStart(CreateTimer(),1.,true,function CheckShore)
endfunction
