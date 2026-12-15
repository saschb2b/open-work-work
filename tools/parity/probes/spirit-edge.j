// Lost Temple (#2251, #2249). Retry the same corpse after revealing the map.
// The other Walkers face east to isolate the movement step from their initial turn.
// globals
//     unit array se_w
//     unit array se_t
//     integer se_tick = 0
//     real array se_x
//     fogmodifier se_fog
// endglobals
function SE_Scene takes integer i, real x, real y, real gap returns nothing
    set se_w[i] = CreateUnit(Player(0), 'ospw', x, y, 0)
    call SetUnitAcquireRange(se_w[i], 0)
    call SetUnitState(se_w[i], UNIT_STATE_MANA, 400)
    set se_t[i] = CreateUnit(Player(0), 'otau', x + gap, y, 0)
    set se_x[i] = GetUnitX(se_w[i])
    call SetUnitAcquireRange(se_t[i], 0)
endfunction
function SE_B takes boolean b returns string
    if b then
        return "1"
    endif
    return "0"
endfunction
function SE_Tick takes nothing returns nothing
    local integer i = 0
    local unit w
    local unit t
    set se_tick = se_tick + 1
    if se_tick == 40 then
        call SetPlayerState(Player(0), PLAYER_STATE_RESOURCE_FOOD_CAP, 100)
    elseif se_tick == 45 then
        call FogModifierStart(se_fog)
    endif
    loop
        exitwhen i > 5
        set w = se_w[i]
        set t = se_t[i]
        if se_tick == 5 then
            call KillUnit(t)
        elseif se_tick == 41 or (se_tick == 55 and i == 0) then
            call Preload("PROBE s=" + I2S(i) + " dx=" + R2S(GetUnitX(t)-GetUnitX(w)) + " dy=" + R2S(GetUnitY(t)-GetUnitY(w)) + " visible=" + SE_B(IsVisibleToPlayer(GetUnitX(t),GetUnitY(t),Player(0))) + " dead=" + SE_B(IsUnitType(t, UNIT_TYPE_DEAD)) + " ok=" + SE_B(IssueTargetOrder(w,"ancestralspirittarget",t)))
        elseif se_tick == 80 then
            call Preload("PROBE s=" + I2S(i) + " walk=" + R2S(GetUnitX(w)-se_x[i]) + " hp=" + I2S(R2I(GetWidgetLife(t))))
        endif
        set i = i+1
    endloop
    if se_tick == 80 then
        call Preload("PROBE done S end")
        call PreloadGenEnd("spirit-edge.txt")
        call PauseTimer(GetExpiredTimer())
    endif
endfunction
function Probe_Start takes nothing returns nothing
    call PreloadGenClear()
    call PreloadGenStart()
    call SetPlayerTechResearched(Player(0), 'Rowt', 2)
    set se_fog = CreateFogModifierRect(Player(0),FOG_OF_WAR_VISIBLE,GetWorldBounds(),true,false)
    call SE_Scene(0,400,-800,200)
    call SE_Scene(1,2300,-2400,700)
    call SE_Scene(2,1400,-2400,430)
    call SE_Scene(3,-900,-2400,431)
    call SE_Scene(4,-2800,-800,425)
    call SE_Scene(5,-2500,-2400,450)
    call TimerStart(CreateTimer(),0.1,true,function SE_Tick)
endfunction
