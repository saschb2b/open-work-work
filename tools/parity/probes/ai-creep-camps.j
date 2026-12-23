// Which creep camp GetCreepCamp gives a computer's script (#2139). The computer is Player(1) with a Town Hall at (3776,4928)
// and nobody else. The creeps of a scene are numbered in the order they are made. The places: A (3344,1552) is the nearest,
// B (3344,-496) 5200 on foot, C (1808,2576) nearer than B as the crow flies and 6600 on foot, D (5136,3600) behind trees
// where nobody can walk to, E (-3520,-5632) across the map. A row names the scene, the question as "smallest to largest
// level", with "flyers" when those will do, and the creep that came back.
//   1         a Gnoll (level 1) at A, asked before CreateCaptains; the captains are there from scene 2 on
//   2         the same: inside the bounds, and weaker than the smallest level
//   3, 4      a Gnoll at A and a Gnoll Brute (level 3) at B; the Brute made first
//   5, 6      a Gnoll at C and one at B; the one at B made first
//   7 to 9    a Gnoll at D alone; before one at B; after it
//   10, 11    a Gnoll at B, then an Ogre Lord (level 7) at A; a Gnoll at E, then the Ogre Lord
//   12        a Gnoll at E alone
//   13, 14    a Gnoll at B, then a Harpy Scout (level 1, flies) at A; a Gnoll at E, then the Harpy
//   15        a Harpy Windwitch (level 3, flies) at A, with flyers up to 5, up to 6 and from 6
//   16        two Gnolls of one camp, the first the farther one; the first dead; a third made where the first stood
//   17        two of one camp, the first dead, and a third 700 from the second and 1400 from where the first stood
//   18        a Gnoll at A and one at E, with the attack captain's home by the one at E
//   19 to 21  a Gnoll at B, then at A one with Permanent Invisibility, a hidden one, an invulnerable one
//   22        a Gnoll at B, then a Gnoll Hut of the creeps at A
//   23        12 Gnolls at A, in two rows
//   24, 25    a Gnoll at B, then at A a Footman given to the creeps; a Gnoll given to a player
//   26, 27    13 Gnolls at A; 14
//   28, 29    a Gnoll at B, then at A a Healing Ward of the creeps; a Gnoll given to them as a summoned unit
//   30        a Gnoll Hut 700 from A, then a Gnoll at A and one 1400 from A, on the hut's other side; the hut destroyed
//   31        a Dark Troll High Priest (level 4) at A who summons a Water Elemental (level 4)
// Run with: python3 tools/oww.py parity ai-creep-camps --timeout 400 --stock "Maps/(2)PlunderIsle.w3m" --import Scripts/ai-creep-camps.ai=tools/parity/probes/ai-creep-camps.ai
// globals
//     integer cc_scene = 0
//     integer cc_step = 0
//     integer cc_made = 0
//     integer cc_asked = 0
//     boolean cc_ask = false
//     unit array cc_unit
// endglobals

// The group passes hidden units by.
function CC_Clear takes nothing returns nothing
    local group g = CreateGroup()
    local unit u
    if cc_scene == 20 then
        call ShowUnit(cc_unit[2], true)
    endif
    call GroupEnumUnitsInRect(g, GetWorldBounds(), null)
    loop
        set u = FirstOfGroup(g)
        exitwhen u == null
        call GroupRemoveUnit(g, u)
        if GetUnitTypeId(u) != 'htow' then
            call RemoveUnit(u)
        endif
    endloop
    call DestroyGroup(g)
endfunction

function CC_Make takes integer id, real x, real y returns unit
    set cc_made = cc_made + 1
    set cc_unit[cc_made] = CreateUnit(Player(PLAYER_NEUTRAL_AGGRESSIVE), id, x, y, 270.0)
    call SetUnitUserData(cc_unit[cc_made], cc_made)
    return cc_unit[cc_made]
endfunction

function CC_AtA takes integer id returns unit
    return CC_Make(id, 3344.0, 1552.0)
endfunction

function CC_AtB takes integer id returns unit
    return CC_Make(id, 3344.0, -496.0)
endfunction

function CC_AtE takes integer id returns unit
    return CC_Make(id, -3520.0, -5632.0)
endfunction

function CC_Crowd takes integer n returns nothing
    loop
        exitwhen cc_made == n
        call CC_Make('ngno', 3044.0 + 100.0 * I2R(cc_made / 2), 1552.0 + 100.0 * I2R(cc_made - cc_made / 2 * 2))
    endloop
endfunction

function CC_Late takes nothing returns nothing
    local unit u
    if cc_scene == 18 then
        call CC_AtA('ngno')
        call CC_AtE('ngno')
        call CommandAI(Player(1), 3, 1)
    elseif cc_scene == 19 then
        call CC_AtB('ngno')
        call UnitAddAbility(CC_AtA('ngno'), 'Apiv')
    elseif cc_scene == 20 then
        call CC_AtB('ngno')
        call ShowUnit(CC_AtA('ngno'), false)
    elseif cc_scene == 21 then
        call CC_AtB('ngno')
        call SetUnitInvulnerable(CC_AtA('ngno'), true)
    elseif cc_scene == 22 then
        call CC_AtB('ngno')
        call CC_AtA('ngnh')
    elseif cc_scene == 23 then
        call CC_Crowd(12)
    elseif cc_scene == 26 then
        call CC_Crowd(13)
    elseif cc_scene == 27 then
        call CC_Crowd(14)
    elseif cc_scene == 24 then
        call CC_AtB('ngno')
        set cc_made = 2
        set cc_unit[2] = CreateUnit(Player(0), 'hfoo', 3344.0, 1552.0, 270.0)
        call SetUnitUserData(cc_unit[2], 2)
        call SetUnitOwner(cc_unit[2], Player(PLAYER_NEUTRAL_AGGRESSIVE), true)
    elseif cc_scene == 25 then
        call CC_AtB('ngno')
        set u = CC_AtA('ngno')
        call SetUnitOwner(u, Player(0), true)
    elseif cc_scene == 28 then
        call CC_AtB('ngno')
        call CC_AtA('ohwd')
    elseif cc_scene == 29 then
        call CC_AtB('ngno')
        set cc_made = 2
        set cc_unit[2] = CreateUnit(Player(0), 'ngno', 3344.0, 1552.0, 270.0)
        call SetUnitUserData(cc_unit[2], 2)
        call UnitAddType(cc_unit[2], UNIT_TYPE_SUMMONED)
        call SetUnitOwner(cc_unit[2], Player(PLAYER_NEUTRAL_AGGRESSIVE), true)
    elseif cc_scene == 30 then
        call CC_Make('ngnh', 3344.0, 852.0)
        call CC_AtA('ngno')
        call CC_Make('ngno', 3344.0, 152.0)
    elseif cc_scene == 31 then
        set u = CC_AtA('ndth')
        call UnitAddAbility(u, 'AHwe')
        call IssueImmediateOrder(u, "waterelemental")
    endif
    set u = null
endfunction

function CC_Scene takes nothing returns nothing
    set cc_made = 0
    if cc_scene <= 2 then
        call CC_AtA('ngno')
    elseif cc_scene == 3 then
        call CC_AtA('ngno')
        call CC_AtB('ngnb')
    elseif cc_scene == 4 then
        call CC_AtB('ngnb')
        call CC_AtA('ngno')
    elseif cc_scene == 5 then
        call CC_Make('ngno', 1808.0, 2576.0)
        call CC_AtB('ngno')
    elseif cc_scene == 6 then
        call CC_AtB('ngno')
        call CC_Make('ngno', 1808.0, 2576.0)
    elseif cc_scene == 7 then
        call CC_Make('ngno', 5136.0, 3600.0)
    elseif cc_scene == 8 then
        call CC_Make('ngno', 5136.0, 3600.0)
        call CC_AtB('ngno')
    elseif cc_scene == 9 then
        call CC_AtB('ngno')
        call CC_Make('ngno', 5136.0, 3600.0)
    elseif cc_scene == 10 then
        call CC_AtB('ngno')
        call CC_AtA('nogl')
    elseif cc_scene == 11 then
        call CC_AtE('ngno')
        call CC_AtA('nogl')
    elseif cc_scene == 12 then
        call CC_AtE('ngno')
    elseif cc_scene == 13 then
        call CC_AtB('ngno')
        call CC_AtA('nhar')
    elseif cc_scene == 14 then
        call CC_AtE('ngno')
        call CC_AtA('nhar')
    elseif cc_scene == 15 then
        call CC_AtA('nhrw')
    elseif cc_scene == 16 then
        call CC_AtA('ngno')
        call CC_Make('ngno', 3344.0, 1852.0)
    elseif cc_scene == 17 then
        call CC_AtA('ngno')
        call CC_Make('ngno', 3344.0, 852.0)
    else
        call CC_Late()
    endif
endfunction

function CC_Crowded takes nothing returns boolean
    return cc_scene == 23 or cc_scene == 26 or cc_scene == 27
endfunction

// The question of the scene, as the AI script reads it, or 0 for none: 1000 times the smallest level, 10 times the largest
// and 1 for flyers.
function CC_Question takes integer n returns integer
    if n == 1 then
        if cc_scene == 3 or cc_scene == 4 then
            return 3090
        elseif cc_scene == 10 or cc_scene == 11 or cc_scene == 12 then
            return 50
        elseif cc_scene == 15 then
            return 51
        elseif cc_scene == 16 or cc_scene == 30 then
            return 2020
        elseif cc_scene == 31 then
            return 40
        elseif CC_Crowded() then
            return 10
        endif
        return 90
    elseif n == 2 then
        if cc_scene == 2 then
            return 2090
        elseif cc_scene == 3 or cc_scene == 4 or cc_scene == 10 or cc_scene == 11 or cc_scene == 16 or cc_scene == 31 then
            return 90
        elseif cc_scene == 13 or cc_scene == 14 then
            return 91
        elseif cc_scene == 15 then
            return 61
        elseif cc_scene == 17 or cc_scene == 30 then
            return 10
        elseif CC_Crowded() then
            return 110
        endif
    elseif n == 3 then
        if cc_scene == 15 then
            return 6061
        elseif cc_scene == 16 or cc_scene == 4 then
            return 4090
        elseif cc_scene == 30 then
            return 2020
        elseif CC_Crowded() then
            return 12120
        endif
    endif
    return 0
endfunction

function CC_Ask takes integer n returns nothing
    set cc_asked = CC_Question(n)
    if cc_asked == 0 then
        return
    endif
    call SetPlayerState(Player(1), PLAYER_STATE_RESOURCE_GOLD, 0)
    set cc_ask = true
    call CommandAI(Player(1), 1, cc_asked)
endfunction

function CC_Answer takes nothing returns nothing
    local integer n
    local string s
    if GetPlayerState(Player(1), PLAYER_STATE_RESOURCE_GOLD) == 0 or not cc_ask then
        return
    endif
    set cc_ask = false
    set n = GetPlayerState(Player(1), PLAYER_STATE_RESOURCE_LUMBER)
    set s = "PROBE scene " + I2S(cc_scene) + " " + I2S(cc_asked / 1000) + " to " + I2S((cc_asked - cc_asked / 1000 * 1000) / 10)
    if cc_asked - cc_asked / 10 * 10 == 1 then
        set s = s + " flyers"
    endif
    if n == 0 then
        set s = s + ": none"
    elseif n == 99 then
        set s = s + ": a unit without a number"
    else
        set s = s + ": " + I2S(n) + " " + GetUnitName(cc_unit[n])
    endif
    call Preload(s)
endfunction

// Between the questions of a scene, half a second after the last one.
function CC_Between takes integer n returns nothing
    if cc_scene == 1 and n == 1 then
        call CommandAI(Player(1), 2, 0)
    elseif cc_scene == 16 and n == 1 then
        call KillUnit(cc_unit[1])
    elseif cc_scene == 16 then
        call CC_AtA('ngno')
    elseif cc_scene == 17 and n == 1 then
        call KillUnit(cc_unit[1])
        call CC_Make('ngno', 3344.0, 152.0)
    elseif cc_scene == 18 and n == 2 then
        call CommandAI(Player(1), 3, 0)
    elseif cc_scene == 30 and n == 2 then
        call KillUnit(cc_unit[1])
    endif
endfunction

// Half seconds since the scene began. Creeps of one scene do not meet those of the next, whose camp they would join.
function CC_Step takes nothing returns nothing
    local integer t = cc_step
    set cc_step = cc_step + 1
    if t == 0 then
        set cc_scene = cc_scene + 1
        if cc_scene > 31 then
            call PauseTimer(GetExpiredTimer())
            call Preload("PROBE done S end")
            call PreloadGenEnd("ai-creep-camps.txt")
            return
        endif
        call CC_Scene()
    elseif t == 6 or t == 8 or t == 10 then
        call CC_Ask(t / 2 - 2)
    elseif t == 7 or t == 9 then
        call CC_Between(t / 2 - 2)
    elseif t == 12 then
        call CC_Clear()
    elseif t == 13 then
        set cc_step = 0
    endif
endfunction

function CC_First takes nothing returns nothing
    call TimerStart(CreateTimer(), 0.5, true, function CC_Step)
    call TimerStart(CreateTimer(), 0.05, true, function CC_Answer)
endfunction

function Probe_Start takes nothing returns nothing
    call PreloadGenClear()
    call PreloadGenStart()
    call SetFloatGameState(GAME_STATE_TIME_OF_DAY, 12.0)
    call SuspendTimeOfDay(true)
    call CC_Clear()
    call SetPlayerState(Player(1), PLAYER_STATE_RESOURCE_GOLD, 0)
    call CreateUnit(Player(1), 'htow', 3776.0, 4928.0, 270.0)
    call StartMeleeAI(Player(1), "Scripts\\ai-creep-camps.ai")
    call TimerStart(CreateTimer(), 3.0, false, function CC_First)
endfunction
