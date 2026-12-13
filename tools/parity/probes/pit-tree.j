// #1119. Splice into (4)LostTemple. Repeat the s4 pit walk without the three trees at the opening.
// globals
// unit walker = null
// integer scene = 0
// integer tick = 0
// endglobals
function Wipe takes nothing returns nothing
    if not IsUnitType(GetEnumUnit(), UNIT_TYPE_STRUCTURE) then
        call RemoveUnit(GetEnumUnit())
    endif
endfunction
function Tree takes nothing returns nothing
    local destructable tree = GetEnumDestructable()
    if GetDestructableTypeId(tree) == 'LTlt' then
        call Preload("PROBE tree " + R2S(GetDestructableX(tree)) + " " + R2S(GetDestructableY(tree)))
        call RemoveDestructable(tree)
    endif
    set tree = null
endfunction
function Walk takes nothing returns nothing
    if tick == 0 then
        set walker = CreateUnit(Player(0), 'hpea', -1500., 1232., 180.)
    elseif tick == 10 then
        call IssuePointOrder(walker, "move", -2384., 1232.)
    endif
    call Preload("PROBE " + I2S(scene) + " " + I2S(tick) + " " + R2S(GetUnitX(walker)) + " " + R2S(GetUnitY(walker)) + " " + I2S(GetUnitCurrentOrder(walker)) + " " + R2S(GetWidgetLife(walker)))
    set tick = tick + 1
    if tick > 270 then
        call RemoveUnit(walker)
        if scene == 0 then
            call EnumDestructablesInRect(Rect(-2210., 256., -1200., 1664.), null, function Tree)
            set tick = 0
            set scene = 1
        else
            call PauseTimer(GetExpiredTimer())
            call Preload("PROBE done S end")
            call PreloadGenEnd("pit-tree.txt")
        endif
    endif
endfunction
function Probe_Start takes nothing returns nothing
    local group g = CreateGroup()
    local integer p = 0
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
    call TimerStart(CreateTimer(), 0.1, true, function Walk)
endfunction
