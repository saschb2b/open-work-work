//===========================================================================
// PROBE: how 1.29.2 takes Ancestral Spirit orders (#1765). On (4)LostTemple, five player-0 Spirit Walkers (400 mana,
// Spirit Walker Master Training) each beside a player-0 Tauren killed at 0.5 s, 200 east (scenes 0-2, 5) or 700 east
// (scenes 3-4). At 3 s: 0 immediate "ancestralspirit"; 1 target "ancestralspirit"; 2 target "ancestralspirittarget";
// 3 target "ancestralspirittarget" on the far corpse; 5 as 2, where (4)LostTemple pushes the units apart; 4 immediate "ancestralspirit" with only the far corpse. Each
// order's answer and the current order after it, every issued-order event, then each 0.1 s until 9 s the first time
// the Tauren lives (life), the Walker's mana and its distance walked. At 2.9 s each Walker's and Tauren's position and the
// Tauren's ground (IsTerrainPathable: 1 = not walkable / buildable).
// `python3 tools/oww.py parity tools/parity/probes/ancestral-spirit-orders.j --record` splices it into (4)LostTemple.w3m.
//
// globals
//     integer as_tick = 0
//     unit array as_w
//     unit array as_t
//     real array as_x
//     boolean array as_done
//     trigger as_trg = null
// endglobals
//===========================================================================
function AS_P takes string s returns nothing
    call Preload("PROBE " + s + " t=" + I2S(as_tick))
endfunction

function AS_B takes boolean b returns string
    if b then
        return "1"
    endif
    return "0"
endfunction

function AS_Index takes unit u returns integer
    local integer i = 0
    loop
        exitwhen i >= 6 or as_w[i] == u
        set i = i + 1
    endloop
    return i
endfunction

function AS_Ordered takes nothing returns nothing
    local integer i = AS_Index(GetTriggerUnit())
    call AS_P("ev s" + I2S(i) + " id=" + I2S(GetIssuedOrderId()) + " tgt=" + AS_B(GetOrderTargetUnit() == as_t[i]) + " kind=" + I2S(GetHandleId(GetTriggerEventId())))
endfunction

function AS_Tick takes nothing returns nothing
    local integer i = 0
    local boolean ok
    set as_tick = as_tick + 1
    if as_tick == 5 then
        loop
            exitwhen i >= 6
            call KillUnit(as_t[i])
            set i = i + 1
        endloop
    elseif as_tick == 29 then
        loop
            exitwhen i >= 6
            call AS_P("at s" + I2S(i) + " w=" + I2S(R2I(GetUnitX(as_w[i]))) + "," + I2S(R2I(GetUnitY(as_w[i]))) + " t=" + I2S(R2I(GetUnitX(as_t[i]))) + "," + I2S(R2I(GetUnitY(as_t[i]))) + " nowalk=" + AS_B(IsTerrainPathable(GetUnitX(as_t[i]), GetUnitY(as_t[i]), PATHING_TYPE_WALKABILITY)) + " nobuild=" + AS_B(IsTerrainPathable(GetUnitX(as_t[i]), GetUnitY(as_t[i]), PATHING_TYPE_BUILDABILITY)))
            set i = i + 1
        endloop
        set i = 0
        call AS_P("pre aast=" + I2S(GetUnitAbilityLevel(as_w[2], 'Aast')) + " dead=" + AS_B(IsUnitType(as_t[2], UNIT_TYPE_DEAD)) + " rowt=" + I2S(GetPlayerTechCount(Player(0), 'Rowt', true)) + " mana=" + I2S(R2I(GetUnitState(as_w[2], UNIT_STATE_MANA))) + " food=" + I2S(GetPlayerState(Player(0), PLAYER_STATE_RESOURCE_FOOD_USED)) + "/" + I2S(GetPlayerState(Player(0), PLAYER_STATE_RESOURCE_FOOD_CAP)))
    elseif as_tick == 30 or as_tick == 41 then
        set ok = IssueImmediateOrder(as_w[0], "ancestralspirit")
        call AS_P("s0 ok=" + AS_B(ok) + " cur=" + I2S(GetUnitCurrentOrder(as_w[0])))
        set ok = IssueTargetOrder(as_w[1], "ancestralspirit", as_t[1])
        call AS_P("s1 ok=" + AS_B(ok) + " cur=" + I2S(GetUnitCurrentOrder(as_w[1])))
        set ok = IssueTargetOrder(as_w[2], "ancestralspirittarget", as_t[2])
        call AS_P("s2 ok=" + AS_B(ok) + " cur=" + I2S(GetUnitCurrentOrder(as_w[2])))
        set ok = IssueTargetOrder(as_w[3], "ancestralspirittarget", as_t[3])
        call AS_P("s3 ok=" + AS_B(ok) + " cur=" + I2S(GetUnitCurrentOrder(as_w[3])))
        set ok = IssueImmediateOrder(as_w[4], "ancestralspirit")
        call AS_P("s4 ok=" + AS_B(ok) + " cur=" + I2S(GetUnitCurrentOrder(as_w[4])))
        set ok = IssueTargetOrder(as_w[5], "ancestralspirittarget", as_t[5])
        call AS_P("s5 ok=" + AS_B(ok) + " cur=" + I2S(GetUnitCurrentOrder(as_w[5])))
    elseif as_tick == 40 then
        call SetPlayerState(Player(0), PLAYER_STATE_RESOURCE_FOOD_CAP, 100)
        call AS_P("food=" + I2S(GetPlayerState(Player(0), PLAYER_STATE_RESOURCE_FOOD_USED)) + "/" + I2S(GetPlayerState(Player(0), PLAYER_STATE_RESOURCE_FOOD_CAP)))
    endif
    if as_tick > 30 then
        loop
            exitwhen i >= 6
            if not as_done[i] and not IsUnitType(as_t[i], UNIT_TYPE_DEAD) and GetWidgetLife(as_t[i]) > 0.405 then
                set as_done[i] = true
                call AS_P("s" + I2S(i) + " alive life=" + I2S(R2I(GetWidgetLife(as_t[i]))) + " mana=" + I2S(R2I(GetUnitState(as_w[i], UNIT_STATE_MANA))) + " walked=" + I2S(R2I(GetUnitX(as_w[i]) - as_x[i])))
            endif
            set i = i + 1
        endloop
    endif
    if as_tick == 35 or as_tick == 60 or as_tick == 80 then
        set i = 0
        loop
            exitwhen i >= 6
            call AS_P("s" + I2S(i) + " cur=" + I2S(GetUnitCurrentOrder(as_w[i])) + " mana=" + I2S(R2I(GetUnitState(as_w[i], UNIT_STATE_MANA))) + " walked=" + I2S(R2I(GetUnitX(as_w[i]) - as_x[i])))
            set i = i + 1
        endloop
    endif
    if as_tick == 90 then
        call Preload("PROBE done S end")
        call PreloadGenEnd("ancestral-spirit-orders.txt")
        call PauseTimer(GetExpiredTimer())
    endif
endfunction

function AS_Remove takes nothing returns nothing
    call RemoveUnit(GetEnumUnit())
endfunction

function AS_Scene takes integer i, real x, real y, real gap returns nothing
    set as_w[i] = CreateUnit(Player(0), 'ospw', x, y, 90.0)
    call SetUnitAcquireRange(as_w[i], 0.0)
    call SetUnitState(as_w[i], UNIT_STATE_MANA, 400.0)
    set as_x[i] = GetUnitX(as_w[i])
    set as_t[i] = CreateUnit(Player(0), 'otau', x + gap, y, 90.0)
    call SetUnitAcquireRange(as_t[i], 0.0)
    set as_done[i] = false
    call TriggerRegisterUnitEvent(as_trg, as_w[i], EVENT_UNIT_ISSUED_ORDER)
    call TriggerRegisterUnitEvent(as_trg, as_w[i], EVENT_UNIT_ISSUED_TARGET_ORDER)
    call TriggerRegisterUnitEvent(as_trg, as_w[i], EVENT_UNIT_ISSUED_POINT_ORDER)
endfunction

function Probe_Start takes nothing returns nothing
    local group g = CreateGroup()
    call GroupEnumUnitsOfPlayer(g, Player(PLAYER_NEUTRAL_AGGRESSIVE), null)
    call ForGroup(g, function AS_Remove)
    call DestroyGroup(g)
    call PreloadGenClear()
    call PreloadGenStart()
    call SetFloatGameState(GAME_STATE_TIME_OF_DAY, 12.0)
    call SetTimeOfDayScale(0.0)
    call SetPlayerTechResearched(Player(0), 'Rowt', 2)
    set as_trg = CreateTrigger()
    call TriggerAddAction(as_trg, function AS_Ordered)
    call AS_Scene(0, 1400.0, -2400.0, 200.0)
    call AS_Scene(1, -2800.0, -800.0, 200.0)
    call AS_Scene(2, 400.0, -2400.0, 200.0)
    call AS_Scene(3, 2300.0, -2400.0, 700.0)
    call AS_Scene(4, -900.0, -2400.0, 700.0)
    call AS_Scene(5, 400.0, -800.0, 200.0)
    call TimerStart(CreateTimer(), 0.1, true, function AS_Tick)
endfunction
