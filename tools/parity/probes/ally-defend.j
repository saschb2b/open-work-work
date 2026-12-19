//===========================================================================
// PROBE (issue #1627): when a computer ally sends its idle army to an attacked ally. Lost Temple; Player 2 is the
// computer the game puts in the unused slot, given the melee start (Town Hall, Peasants) and human.ai as
// MeleeStartingAI does (SetDefendPlayer), allied with Player 1 both ways (vision shared). One scene per game,
// picked by ad_pick, 2 s in: four Player 2 Footmen are made either 1400 from S toward the map's middle ("walk": they
// walk home) or 350 from S ("home": settled by the attack), a Player 1 Farm stands D from S on the same line (300 to
// its side) with a paused Player 1 Footman beside it, and three Neutral Hostile Footmen 700 beyond it are ordered to
// attack the Farm, 1 s into a walk scene and 10 s into a home scene. Rows (t in ms from the scene's start, points
// along/across the line from S): "s<n> <walk|home> <D> <tag> ord=<id> at=<along>,<across> t=" for every order of a
// Player 2 Footman, "hit <victim> by <tag>" for the first hit on the Farm, the guard and each Footman and each
// Footman's first hit on an attacker, "die <tag>".
// Run one scene: set ad_pick, then tools/oww.py parity tools/parity/probes/ally-defend.j --record
// With ad_ignore the Farm ignores the alarm (#2868, UnitIgnoreAlarm). ad_owner 1 gives the Farm to the computer.
//
// globals
//         timer ad_clock = null
//         integer ad_pick = 0
//         boolean ad_ignore = false
//         integer ad_owner = 0
//         integer ad_scene = 0
//         real ad_t0 = 0.0
//         real ad_dx = 0.0
//         real ad_dy = 0.0
//         unit array ad_u
//         string array ad_tag
//         boolean array ad_hit
//         boolean array ad_hurt
//         integer ad_n = 0
//         trigger ad_dmg = null
//         integer array ad_dist
//         boolean array ad_walk
//         integer ad_count = 0
// endglobals
//===========================================================================
function Ad_Now takes nothing returns integer
    return R2I((TimerGetElapsed(ad_clock) - ad_t0) * 1000.0)
endfunction

function Ad_Log takes string s returns nothing
    local string kind = "home"
    if ad_walk[ad_scene] then
        set kind = "walk"
    endif
    call Preload("PROBE s" + I2S(ad_scene) + " " + kind + " " + I2S(ad_dist[ad_scene]) + " " + s + " t=" + I2S(Ad_Now()))
endfunction

function Ad_Tag takes unit u returns integer
    local integer i = 0
    loop
        exitwhen i >= ad_n
        if ad_u[i] == u then
            return i
        endif
        set i = i + 1
    endloop
    return -1
endfunction

function Ad_Name takes unit u returns string
    local integer i = Ad_Tag(u)
    if i < 0 then
        return "?"
    endif
    return ad_tag[i]
endfunction

// A point as its distance along the line from S to the map's middle and across it.
function Ad_Point takes real x, real y returns string
    local real rx = x - GetStartLocationX(1)
    local real ry = y - GetStartLocationY(1)
    return I2S(R2I(rx * ad_dx + ry * ad_dy)) + "," + I2S(R2I(ry * ad_dx - rx * ad_dy))
endfunction

function Ad_Order takes nothing returns nothing
    local integer i = Ad_Tag(GetTriggerUnit())
    local string at = ""
    if i < 0 then
        return
    endif
    if GetOrderTargetUnit() != null then
        set at = " on=" + Ad_Name(GetOrderTargetUnit())
    elseif GetOrderPointX() != 0.0 or GetOrderPointY() != 0.0 then
        set at = " at=" + Ad_Point(GetOrderPointX(), GetOrderPointY())
    endif
    call Ad_Log(ad_tag[i] + " ord=" + I2S(GetIssuedOrderId()) + at)
endfunction

function Ad_Damage takes nothing returns nothing
    local integer v = Ad_Tag(GetTriggerUnit())
    local integer s = Ad_Tag(GetEventDamageSource())
    if v < 0 or s < 0 then
        return
    endif
    if SubString(ad_tag[v], 0, 1) == "N" and SubString(ad_tag[s], 0, 1) == "U" and not ad_hit[s] then
        set ad_hit[s] = true
        call Ad_Log("hit " + ad_tag[v] + " by " + ad_tag[s])
    elseif SubString(ad_tag[v], 0, 1) != "N" and not ad_hurt[v] then
        set ad_hurt[v] = true
        call Ad_Log("hit " + ad_tag[v] + " by " + ad_tag[s])
    endif
endfunction

function Ad_Death takes nothing returns nothing
    local integer i = Ad_Tag(GetTriggerUnit())
    if i >= 0 then
        call Ad_Log("die " + ad_tag[i])
    endif
endfunction

function Ad_Make takes player p, integer id, string tag, real along, real across returns unit
    local real x = GetStartLocationX(1) + along * ad_dx - across * ad_dy
    local real y = GetStartLocationY(1) + along * ad_dy + across * ad_dx
    local unit u = CreateUnit(p, id, x, y, 0.0)
    set ad_u[ad_n] = u
    set ad_tag[ad_n] = tag
    set ad_hit[ad_n] = false
    set ad_hurt[ad_n] = false
    set ad_n = ad_n + 1
    call TriggerRegisterUnitEvent(ad_dmg, u, EVENT_UNIT_DAMAGED)
    return u
endfunction

function Ad_Attack takes nothing returns nothing
    local integer i = 0
    loop
        exitwhen i >= ad_n
        if SubString(ad_tag[i], 0, 1) == "N" then
            call IssueTargetOrder(ad_u[i], "attack", ad_u[0])
        endif
        set i = i + 1
    endloop
endfunction

function Ad_End takes nothing returns nothing
    call Preload("PROBE done S end")
    call PreloadGenEnd("allydefend1627.txt")
endfunction

function Ad_Scene takes nothing returns nothing
    local integer i = 0
    local real d = I2R(ad_dist[ad_scene])
    set ad_t0 = TimerGetElapsed(ad_clock)
    call UnitIgnoreAlarm(Ad_Make(Player(ad_owner), 'hhou', "F", d, 300.0), ad_ignore)
    call PauseUnit(Ad_Make(Player(0), 'hfoo', "G", d - 60.0, 130.0), true)
    loop
        exitwhen i >= 4
        if ad_walk[ad_scene] then
            call Ad_Make(Player(1), 'hfoo', "U" + I2S(i), 1400.0 + 80.0 * (i / 2), 80.0 * ModuloInteger(i, 2))
        else
            call Ad_Make(Player(1), 'hfoo', "U" + I2S(i), 350.0 + 80.0 * (i / 2), 80.0 * ModuloInteger(i, 2))
        endif
        set i = i + 1
    endloop
    set i = 0
    loop
        exitwhen i >= 3
        call Ad_Make(Player(PLAYER_NEUTRAL_AGGRESSIVE), 'hfoo', "N" + I2S(i), d + 700.0, 210.0 + 90.0 * i)
        set i = i + 1
    endloop
    if ad_walk[ad_scene] then
        call TimerStart(CreateTimer(), 1.0, false, function Ad_Attack)
    else
        call TimerStart(CreateTimer(), 10.0, false, function Ad_Attack)
    endif
    call TimerStart(CreateTimer(), 35.0, false, function Ad_End)
endfunction

function Ad_Add takes boolean walk, integer d returns nothing
    set ad_walk[ad_count] = walk
    set ad_dist[ad_count] = d
    set ad_count = ad_count + 1
endfunction

function Probe_Start takes nothing returns nothing
    local trigger t = CreateTrigger()
    local group g = CreateGroup()
    local unit u
    local real x = GetStartLocationX(1)
    local real y = GetStartLocationY(1)
    local real len = SquareRoot(x * x + y * y)
    call PreloadGenClear()
    call PreloadGenStart()
    call GroupEnumUnitsOfPlayer(g, Player(PLAYER_NEUTRAL_AGGRESSIVE), null)
    loop
        set u = FirstOfGroup(g)
        exitwhen u == null
        call GroupRemoveUnit(g, u)
        call RemoveUnit(u)
    endloop
    call DestroyGroup(g)
    set ad_dx = -x / len
    set ad_dy = -y / len
    set ad_clock = CreateTimer()
    call TimerStart(ad_clock, 100000.0, false, null)
    set ad_dmg = CreateTrigger()
    call TriggerAddAction(ad_dmg, function Ad_Damage)
    call TriggerRegisterPlayerUnitEvent(t, Player(1), EVENT_PLAYER_UNIT_ISSUED_ORDER, null)
    call TriggerRegisterPlayerUnitEvent(t, Player(1), EVENT_PLAYER_UNIT_ISSUED_POINT_ORDER, null)
    call TriggerRegisterPlayerUnitEvent(t, Player(1), EVENT_PLAYER_UNIT_ISSUED_TARGET_ORDER, null)
    call TriggerAddAction(t, function Ad_Order)
    set t = CreateTrigger()
    call TriggerRegisterAnyUnitEventBJ(t, EVENT_PLAYER_UNIT_DEATH)
    call TriggerAddAction(t, function Ad_Death)
    call SetPlayerAllianceStateBJ(Player(0), Player(1), bj_ALLIANCE_ALLIED_VISION)
    call SetPlayerAllianceStateBJ(Player(1), Player(0), bj_ALLIANCE_ALLIED_VISION)
    call MeleeStartingUnitsHuman(Player(1), GetStartLocationLoc(1), false, false, false)
    call StartMeleeAI(Player(1), "human.ai")
    call Ad_Add(true, 1500)
    call Ad_Add(true, 2000)
    call Ad_Add(true, 2500)
    call Ad_Add(true, 3000)
    call Ad_Add(false, 1500)
    call Ad_Add(false, 2000)
    call Ad_Add(false, 2500)
    call Ad_Add(false, 3000)
    set ad_scene = ad_pick
    call TimerStart(CreateTimer(), 2.0, false, function Ad_Scene)
endfunction
