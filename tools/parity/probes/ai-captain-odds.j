// How strong a computer's attack group has to be for its fight (#3390). From the computer's start location its home is
// (-500,250). The group stands 1200 from there with its captain, the enemies, all paused, 300 further. Everybody gets his
// share of life back ten times a second, so that nothing but the scene is weighed. After 2.5 s one of the group is hit, or
// one of the enemies killed, and half a second later the row says what the group does.
//   1 to 4    four Footmen, against 6; 7; 7 of the creeps' player; 4 Grunts
//   5         against 7, with two Footmen of an ally beside the group
//   6         against 6, with two more about 1350 from the captain
//   7, 8      against 3 and a Paladin of level 1; against 2 and one of level 1
//   9         four Footmen and a Paladin of level 1 against 7
//   10, 11    the same with 0.3 and with 0.5 of his life against 3 and a Paladin of level 3
//   12        four and a Paladin of level 2 with 0.35 of his life against 3 and one of level 1
//   13, 14    two Footmen, and three, kill one of 2
//   15, 16    two Footmen and two summoned Water Elementals kill one of 2, in a melee script and in a campaign's
//   17, 18    the same with two Shamans, who have mana, in place of the Elementals
//   19        two Footmen and five Shamans kill one of 2
//   20, 21    one of three Shamans is hit by one of 2, in a melee script and in a campaign's
// Rows: the scene, what the captain does before the hit or the kill and after it, and each member's order then (A AImove,
// a attack, m move, + another, - none).
// Run with: python3 tools/oww.py parity ai-captain-odds --timeout 600 --stock "Maps/(2)PlunderIsle.w3m" --import Scripts/ai-captain-odds.ai=tools/parity/probes/ai-captain-odds.ai
// globals
//     integer ro_scene = 1
//     integer ro_step = 0
//     integer ro_owns = 0
//     integer ro_foes = 0
//     unit array ro_own
//     real array ro_share
//     unit array ro_foe
//     string ro_before = ""
//     real ro_x = 0.0
//     real ro_y = 0.0
// endglobals

function RO_Clear takes player p returns nothing
    local group g = CreateGroup()
    local unit u
    call GroupEnumUnitsOfPlayer(g, p, null)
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

function RO_Own takes integer id, integer level, real share returns nothing
    set ro_owns = ro_owns + 1
    set ro_own[ro_owns] = CreateUnit(Player(1), id, ro_x - 1700.0, ro_y + 90.0 + 64.0 * I2R(ro_owns), 180.0)
    set ro_share[ro_owns] = share
    if level > 1 then
        call SetHeroLevel(ro_own[ro_owns], level, false)
    endif
endfunction

function RO_Owns takes integer count returns nothing
    loop
        exitwhen count == 0
        call RO_Own('hfoo', 1, 1.0)
        set count = count - 1
    endloop
endfunction

function RO_Shamans takes integer count returns nothing
    loop
        exitwhen count == 0
        call RO_Own('oshm', 1, 1.0)
        set count = count - 1
    endloop
endfunction

function RO_Foe takes player p, integer id, integer level, real x, real y returns nothing
    set ro_foes = ro_foes + 1
    set ro_foe[ro_foes] = CreateUnit(p, id, ro_x + x, ro_y + y, 0.0)
    call PauseUnit(ro_foe[ro_foes], true)
    if level > 1 then
        call SetHeroLevel(ro_foe[ro_foes], level, false)
    endif
endfunction

function RO_Foes takes player p, integer id, integer count returns nothing
    local integer i = 0
    loop
        exitwhen i == count
        call RO_Foe(p, id, 1, -2000.0 - 80.0 * I2R(i / 4), 154.0 + 64.0 * I2R(ModuloInteger(i, 4)))
        set i = i + 1
    endloop
endfunction

function RO_Mend takes nothing returns nothing
    local integer i = 1
    loop
        exitwhen i > ro_owns
        call SetUnitState(ro_own[i], UNIT_STATE_LIFE, ro_share[i] * GetUnitState(ro_own[i], UNIT_STATE_MAX_LIFE))
        set i = i + 1
    endloop
    set i = 1
    loop
        exitwhen i > ro_foes
        if GetUnitState(ro_foe[i], UNIT_STATE_LIFE) > 0.0 then
            call SetUnitState(ro_foe[i], UNIT_STATE_LIFE, GetUnitState(ro_foe[i], UNIT_STATE_MAX_LIFE))
        endif
        set i = i + 1
    endloop
endfunction

function RO_Name takes nothing returns string
    if ro_scene == 1 then
        return "4 against 6"
    elseif ro_scene == 2 then
        return "4 against 7"
    elseif ro_scene == 3 then
        return "4 against 7 of the creeps' player"
    elseif ro_scene == 4 then
        return "4 against 4 Grunts"
    elseif ro_scene == 5 then
        return "4 and 2 of an ally against 7"
    elseif ro_scene == 6 then
        return "4 against 6 and 2 far off"
    elseif ro_scene == 7 then
        return "4 against 3 and a Paladin of level 1"
    elseif ro_scene == 8 then
        return "4 against 2 and a Paladin of level 1"
    elseif ro_scene == 9 then
        return "4 and a Paladin of level 1 against 7"
    elseif ro_scene == 10 then
        return "4 and one of level 1 at 0.3 against 3 and one of level 3"
    elseif ro_scene == 11 then
        return "4 and one of level 1 at 0.5 against 3 and one of level 3"
    elseif ro_scene == 12 then
        return "4 and one of level 2 at 0.35 against 3 and one of level 1"
    elseif ro_scene == 13 then
        return "2 kill one of 2"
    elseif ro_scene == 14 then
        return "3 kill one of 2"
    elseif ro_scene == 15 then
        return "2 and 2 summoned kill one of 2"
    elseif ro_scene == 16 then
        return "2 and 2 summoned of a campaign's script kill one of 2"
    elseif ro_scene == 17 then
        return "2 and 2 Shamans kill one of 2"
    elseif ro_scene == 18 then
        return "2 and 2 Shamans of a campaign's script kill one of 2"
    elseif ro_scene == 19 then
        return "2 and 5 Shamans kill one of 2"
    elseif ro_scene == 20 then
        return "3 Shamans against 2"
    endif
    return "3 Shamans of a campaign's script against 2"
endfunction

function RO_Heroes takes integer own, real share, integer foes, integer foe returns nothing
    if own > 0 then
        call RO_Own('Hpal', own, share)
    endif
    call RO_Owns(4)
    call RO_Foes(Player(0), 'hfoo', foes)
    if foe > 0 then
        call RO_Foe(Player(0), 'Hpal', foe, -2080.0, 250.0)
    endif
endfunction

function RO_Make takes nothing returns nothing
    local integer i = 0
    if ro_scene == 1 or ro_scene == 6 then
        call RO_Heroes(0, 1.0, 6, 0)
    elseif ro_scene == 2 or ro_scene == 5 then
        call RO_Heroes(0, 1.0, 7, 0)
    elseif ro_scene == 3 then
        call RO_Owns(4)
        call RO_Foes(Player(PLAYER_NEUTRAL_AGGRESSIVE), 'hfoo', 7)
    elseif ro_scene == 4 then
        call RO_Owns(4)
        call RO_Foes(Player(0), 'ogru', 4)
    elseif ro_scene == 7 then
        call RO_Heroes(0, 1.0, 3, 1)
    elseif ro_scene == 8 then
        call RO_Heroes(0, 1.0, 2, 1)
    elseif ro_scene == 9 then
        call RO_Heroes(1, 1.0, 7, 0)
    elseif ro_scene == 10 then
        call RO_Heroes(1, 0.3, 3, 3)
    elseif ro_scene == 11 then
        call RO_Heroes(1, 0.5, 3, 3)
    elseif ro_scene == 12 then
        call RO_Heroes(2, 0.35, 3, 1)
    else
        if ro_scene < 20 then
            call RO_Owns(2)
        else
            call RO_Shamans(3)
        endif
        if ro_scene == 14 then
            call RO_Owns(1)
        elseif ro_scene == 15 or ro_scene == 16 then
            call RO_Own('hwat', 1, 1.0)
            call RO_Own('hwat', 1, 1.0)
            call UnitApplyTimedLife(ro_own[3], 'BTLF', 60.0)
            call UnitApplyTimedLife(ro_own[4], 'BTLF', 60.0)
        elseif ro_scene == 17 or ro_scene == 18 then
            call RO_Shamans(2)
        elseif ro_scene == 19 then
            call RO_Shamans(5)
        endif
        call RO_Foe(Player(0), 'hfoo', 1, -2000.0, 250.0)
        call RO_Foe(Player(0), 'hfoo', 1, -2150.0, 250.0)
    endif
    loop
        exitwhen i == 2 or (ro_scene != 5 and ro_scene != 6)
        if ro_scene == 5 then
            call PauseUnit(CreateUnit(Player(2), 'hfoo', ro_x - 1600.0, ro_y + 218.0 + 64.0 * I2R(i), 180.0), true)
        else
            call RO_Foe(Player(0), 'hfoo', 1, -400.0, 218.0 + 64.0 * I2R(i))
        endif
        set i = i + 1
    endloop
endfunction

// The group: command 1 takes the Footmen alone, 2 a Paladin as well, 3 the Water Elementals, 5 so many tens of Footmen and
// the ones as Shamans.
function RO_Form takes nothing returns nothing
    if ro_scene >= 9 and ro_scene <= 12 then
        call CommandAI(Player(1), 2, 4)
    elseif ro_scene >= 20 then
        call CommandAI(Player(1), 5, 3)
    elseif ro_scene == 19 then
        call CommandAI(Player(1), 5, 25)
    elseif ro_scene >= 17 then
        call CommandAI(Player(1), 5, 22)
    elseif ro_scene >= 15 then
        call CommandAI(Player(1), 3, 2)
    elseif ro_scene == 14 then
        call CommandAI(Player(1), 1, 3)
    elseif ro_scene == 13 then
        call CommandAI(Player(1), 1, 2)
    else
        call CommandAI(Player(1), 1, 4)
    endif
endfunction

function RO_Does takes nothing returns string
    local integer bits = ModuloInteger(GetPlayerState(Player(1), PLAYER_STATE_RESOURCE_LUMBER), 100)
    if bits >= 8 then
        return "fights"
    elseif bits >= 4 then
        return "runs home"
    endif
    return "walks"
endfunction

function RO_Orders takes nothing returns string
    local integer i = 1
    local integer id
    local string s = ""
    loop
        exitwhen i > ro_owns
        set id = GetUnitCurrentOrder(ro_own[i])
        if id == 0 then
            set s = s + "-"
        elseif id == 851988 then
            set s = s + "A"
        elseif id == 851983 then
            set s = s + "a"
        elseif id == 851986 then
            set s = s + "m"
        else
            set s = s + "+"
        endif
        set i = i + 1
    endloop
    return s
endfunction

function RO_Strike takes nothing returns nothing
    set ro_before = RO_Does()
    call RO_Mend()
    if ro_scene < 13 or ro_scene > 19 then
        call UnitDamageTarget(ro_foe[1], ro_own[ro_owns], 20.0, true, false, ATTACK_TYPE_NORMAL, DAMAGE_TYPE_NORMAL, WEAPON_TYPE_WHOKNOWS)
    else
        call UnitDamageTarget(ro_own[1], ro_foe[1], 10000.0, true, false, ATTACK_TYPE_CHAOS, DAMAGE_TYPE_NORMAL, WEAPON_TYPE_WHOKNOWS)
    endif
endfunction

// Half seconds since the scene began.
function RO_Step takes nothing returns nothing
    local integer t = ro_step
    set ro_step = ro_step + 1
    if t == 0 then
        call RO_Make()
        call RO_Form()
    elseif t == 5 then
        call RO_Strike()
    elseif t == 6 then
        call Preload("PROBE scene " + I2S(ro_scene) + " " + RO_Name() + ": " + ro_before + ", then " + RO_Does() + " " + RO_Orders())
    elseif t == 7 then
        set ro_owns = 0
        set ro_foes = 0
        call RO_Clear(Player(0))
        call RO_Clear(Player(1))
        call RO_Clear(Player(2))
        call RO_Clear(Player(PLAYER_NEUTRAL_AGGRESSIVE))
        call CommandAI(Player(1), 4, 0)
    elseif t == 10 then
        set ro_scene = ro_scene + 1
        set ro_step = 0
        // Command 6 makes it a campaign's script. It is a step ahead, as a unit counts by what the script is when it joins,
        // and the script gets the newest command first.
        if ro_scene == 16 or ro_scene == 18 or ro_scene == 21 then
            call CommandAI(Player(1), 6, 0)
        endif
        if ro_scene > 21 then
            call PauseTimer(GetExpiredTimer())
            call Preload("PROBE done S end")
            call PreloadGenEnd("ai-captain-odds.txt")
        endif
    endif
endfunction

function RO_First takes nothing returns nothing
    call TimerStart(CreateTimer(), 0.1, true, function RO_Mend)
    call TimerStart(CreateTimer(), 0.5, true, function RO_Step)
endfunction

function Probe_Start takes nothing returns nothing
    set ro_x = GetStartLocationX(GetPlayerStartLocation(Player(1)))
    set ro_y = GetStartLocationY(GetPlayerStartLocation(Player(1)))
    call PreloadGenClear()
    call PreloadGenStart()
    call RO_Clear(Player(0))
    call RO_Clear(Player(1))
    call RO_Clear(Player(PLAYER_NEUTRAL_AGGRESSIVE))
    call SetPlayerAlliance(Player(1), Player(2), ALLIANCE_PASSIVE, true)
    call SetPlayerAlliance(Player(2), Player(1), ALLIANCE_PASSIVE, true)
    call CreateUnit(Player(1), 'htow', ro_x, ro_y, 270.0)
    call StartMeleeAI(Player(1), "Scripts\\ai-captain-odds.ai")
    call TimerStart(CreateTimer(), 3.0, false, function RO_First)
endfunction
