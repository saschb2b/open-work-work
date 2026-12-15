// #1871. Send one Wisp at a time down the same line on Lost Temple.
// Compare Harvest and Move with an empty lane, a 96-unit pair and a 128-unit pair.
// globals
//     integer gap_tick = 0
//     unit gap_w = null
//     unit gap_l = null
//     unit gap_r = null
//     destructable gap_tree = null
// endglobals

function Gap_Find takes nothing returns nothing
    if R2I(GetDestructableX(GetEnumDestructable())) == 7296 and R2I(GetDestructableY(GetEnumDestructable())) == 1344 then
        set gap_tree = GetEnumDestructable()
    endif
endfunction

function Gap_Run takes nothing returns nothing
    local integer scene = gap_tick / 40
    local integer t = ModuloInteger(gap_tick, 40)
    local integer span = 32 + 16*(scene / 2)
    if t == 0 then
        if scene > 0 then
            call RemoveUnit(gap_w)
        endif
        if scene > 2 then
            call RemoveUnit(gap_l)
            call RemoveUnit(gap_r)
        endif
        if scene == 6 then
            call PauseTimer(GetExpiredTimer())
            call Preload("PROBE done S end")
            call PreloadGenEnd("wisp-tree-gap.txt")
            return
        endif
        if scene >= 2 then
            set gap_l = CreateUnit(Player(3), 'ewsp', 7296-span, 1824, 270)
            set gap_r = CreateUnit(Player(3), 'ewsp', 7296+span, 1824, 270)
            call Preload("PROBE row " + I2S(scene) + " " + R2S(GetUnitX(gap_l)) + " " + R2S(GetUnitY(gap_l)) + " " + R2S(GetUnitX(gap_r)) + " " + R2S(GetUnitY(gap_r)))
        endif
        set gap_w = CreateUnit(Player(3), 'ewsp', 7296, 2016, 270)
    endif
    if t == 2 then
        if ModuloInteger(scene, 2) == 0 then
            call Preload("PROBE order " + I2S(IntegerTertiaryOp(IssueTargetOrder(gap_w, "harvest", gap_tree),1,0)))
        else
            call IssuePointOrder(gap_w, "move", 7296, 1344)
        endif
    endif
    call Preload("PROBE p " + I2S(scene) + " " + I2S(t) + " " + I2S(R2I(GetUnitX(gap_w))) + " " + I2S(R2I(GetUnitY(gap_w))) + " " + OrderId2String(GetUnitCurrentOrder(gap_w)))
    set gap_tick = gap_tick + 1
endfunction

function Gap_Begin takes nothing returns nothing
    local rect r = Rect(5696,-256,8896,2944)
    local group g = CreateGroup()
    local unit u
    call GroupEnumUnitsOfPlayer(g, Player(3), null)
    loop
        set u = FirstOfGroup(g)
        exitwhen u == null
        call GroupRemoveUnit(g,u)
        if GetUnitTypeId(u) == 'ewsp' then
            call RemoveUnit(u)
        endif
    endloop
    call DestroyGroup(g)
    call PreloadGenClear()
    call PreloadGenStart()
    call EnumDestructablesInRect(r, null, function Gap_Find)
    call Preload("PROBE tree " + I2S(GetDestructableTypeId(gap_tree)) + " " + R2S(GetDestructableX(gap_tree)) + " " + R2S(GetDestructableY(gap_tree)))
    call RemoveRect(r)
    call TimerStart(CreateTimer(), 0.05, true, function Gap_Run)
endfunction

function Probe_Start takes nothing returns nothing
    local group g = CreateGroup()
    local unit u
    call FogEnable(false)
    call FogMaskEnable(false)
    call GroupEnumUnitsOfPlayer(g, Player(PLAYER_NEUTRAL_AGGRESSIVE), null)
    loop
        set u = FirstOfGroup(g)
        exitwhen u == null
        call GroupRemoveUnit(g,u)
        call RemoveUnit(u)
    endloop
    call DestroyGroup(g)
    call MeleeStartingUnitsNightElf(Player(3), GetStartLocationLoc(3), false, false, false)
    call TimerStart(CreateTimer(), 1, false, function Gap_Begin)
endfunction
