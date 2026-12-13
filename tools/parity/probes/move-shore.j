// #685. Splice into (4)LostTemple. A lone Peasant heads for the deep water from routes.j s4.
// Scenes 0..4 bring the goal west in 384-unit steps, 5..8 move the start south in 224-unit steps,
// 9 and 10 start at the earlier retail and native endpoints. Log scene, second, x, y, order and life.
// See docs/games/warcraft-3/move-unreachable-goal.md.
// globals
// unit peon = null
// integer scene = 0
// integer tick = 0
// endglobals
function Wipe takes nothing returns nothing
    if not IsUnitType(GetEnumUnit(), UNIT_TYPE_STRUCTURE) then
        call RemoveUnit(GetEnumUnit())
    endif
endfunction
function CheckShore takes nothing returns nothing
    local real x = 1600.
    local real y = -6400.
    local real goal = 3728.
    if scene >= 11 then
        call PauseTimer(GetExpiredTimer())
        call Preload("PROBE done S end")
        call PreloadGenEnd("water.txt")
    elseif peon == null then
        if scene < 5 then
            set goal = goal - scene*384.
        elseif scene < 9 then
            set y = y - (scene-4)*224.
        elseif scene == 9 then
            set x = 1803.
            set y = -6735.
        else
            set x = 2352.
            set y = -7312.
        endif
        set tick = 0
        set peon = CreateUnit(Player(0),'hpea',x,y,0.)
        call IssuePointOrder(peon,"move",goal,-7024.)
    else
        set tick = tick+1
    endif
    if peon != null then
        call Preload("PROBE " + I2S(scene) + " " + I2S(tick) + " " + I2S(R2I(GetUnitX(peon))) + " " + I2S(R2I(GetUnitY(peon))) + " " + I2S(GetUnitCurrentOrder(peon)) + " " + R2S(GetWidgetLife(peon)))
        if tick == 12 or (tick > 0 and GetUnitCurrentOrder(peon)==0) then
            call RemoveUnit(peon)
            set peon = null
            set scene = scene + 1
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
