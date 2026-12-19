// #3024 on TFT Lost Temple: when a carrier of Disease Cloud infects, and the Plague Ward it leaves when it dies.
//   python3 tools/oww.py parity disease-cloud-carrier --ensure
// Lanes 900 apart, each with one carrier and, beside it, an enemy Footman of Player 1:
//   0 Murloc Plaguebearer   1 paused   2 banished   3 invulnerable   4 permanently invisible   5 hidden   6 hexed
//   7 Aap3 removed   8 Aap3 forbidden to its player   9 Abomination without Rupc   10 Abomination with Rupc
//   11 a Neutral Hostile Plaguebearer   12 Footman + Aap2   13 Footman + Aap4   14 Paladin + Aap3   15 Farm + Aap3
//   16 removed, not killed   17 exploded   18 stunned   19 an illusion of a Plaguebearer
//   20 a Neutral Hostile Abomination   21 Player 2's Plaguebearer   22 Neutral Passive's
//   23 a Neutral Hostile Footman + Aap3   24 a Neutral Hostile Plague Treant
//   25 to 27 a Footman with Devotion Aura (ACav) and a friendly Footman instead: left alone, paused, banished
//   28 put to sleep by a Dreadlord   29 a Tauren Chieftain who reincarnates
//   30 a Plaguebearer; a Footman of Player 1 who may attack then stands beside its ward
//   31 no carrier: where Player 2's Meat Wagon shoots
// "left": the infected Footman of lane 13 (Aap4, no duration) and of lane 0, taken away from the carrier.
// After the deaths it is midnight: "asleep L" for a Neutral Hostile Plaguebearer (0) and Treant (1), and Player 0's (2).
// Rows: "carrier L" whether the Footman beside the live carrier has Bapl, "dead L" the same for a new Footman beside
// the dead one, "aura L" whether the friendly one has Devotion Aura, "ward L" the unit the death made, "gone L" when that died, "summon"/"death" the player unit events.
// globals
//     unit array dc_carrier
//     unit array dc_victim
//     unit array dc_caster
//     real array dc_x
//     real array dc_y
//     string array dc_order
//     integer array dc_target
//     integer dc_casters = 0
//     unit array dc_ward
//     boolean array dc_made
//     integer dc_tick = 0
//     unit dc_left0 = null
//     unit dc_left13 = null
//     unit dc_wagon = null
// endglobals

function DC_Row takes string s returns nothing
    call Preload("PROBE " + s)
endfunction

function DC_Place takes player p, integer id, real x, real y returns unit
    local unit u = CreateUnit(p, id, x, y, 270.0)
    call SetUnitAcquireRange(u, 0.0)
    call UnitRemoveAbility(u, 'Aatk')
    call UnitRemoveAbility(u, 'Amov')
    return u
endfunction

function DC_Carrier takes integer lane, player p, integer id, integer abil returns nothing
    set dc_carrier[lane] = DC_Place(p, id, dc_x[lane], dc_y[lane])
    set dc_x[lane] = GetUnitX(dc_carrier[lane])
    set dc_y[lane] = GetUnitY(dc_carrier[lane])
    if abil != 0 then
        call UnitAddAbility(dc_carrier[lane], abil)
    endif
endfunction

function DC_Cast takes integer lane, integer id, integer skill, string order returns nothing
    local unit u = CreateUnit(Player(1), id, dc_x[lane] + 250.0, dc_y[lane], 180.0)
    call SetUnitX(u, dc_x[lane] + 250.0)
    call SetUnitY(u, dc_y[lane])
    call UnitRemoveAbility(u, 'Aatk')
    if skill != 0 then
        call SelectHeroSkill(u, skill)
    endif
    call SetUnitState(u, UNIT_STATE_MANA, 1000.0)
    set dc_caster[dc_casters] = u
    set dc_order[dc_casters] = order
    set dc_target[dc_casters] = lane
    set dc_casters = dc_casters + 1
endfunction

function DC_Lane takes unit u returns integer
    local integer i = 0
    loop
        exitwhen i == 32
        if RAbsBJ(GetUnitX(u) - dc_x[i]) < 400.0 and RAbsBJ(GetUnitY(u) - dc_y[i]) < 400.0 then
            return i
        endif
        set i = i + 1
    endloop
    return -1
endfunction

function DC_Victims takes nothing returns nothing
    local integer i = 0
    loop
        exitwhen i == 32
        call RemoveUnit(dc_victim[i])
        if i < 25 or i > 27 then
            set dc_victim[i] = DC_Place(Player(1), 'hfoo', dc_x[i] - 100.0, dc_y[i])
        else
            set dc_victim[i] = DC_Place(GetOwningPlayer(dc_carrier[i]), 'hfoo', dc_x[i] - 100.0, dc_y[i])
        endif
        set i = i + 1
    endloop
endfunction

function DC_Infected takes string word returns nothing
    local integer i = 0
    loop
        exitwhen i == 32
        if i < 25 or i > 27 then
            call DC_Row(word + " " + I2S(i) + " infected=" + I2S(GetUnitAbilityLevel(dc_victim[i], 'Bapl')))
        elseif word == "carrier" then
            call DC_Row("aura " + I2S(i) + " BHad=" + I2S(GetUnitAbilityLevel(dc_victim[i], 'BHad')))
        endif
        set i = i + 1
    endloop
endfunction

function DC_Illusion takes nothing returns nothing
    local unit u = GetEnumUnit()
    if IsUnitIllusion(u) then
        set dc_carrier[19] = u
    endif
endfunction

function DC_FindIllusion takes nothing returns nothing
    local group g = CreateGroup()
    local unit original = dc_carrier[19]
    call GroupEnumUnitsInRange(g, dc_x[19], dc_y[19], 400.0, null)
    call ForGroup(g, function DC_Illusion)
    call DestroyGroup(g)
    call DC_Row("illusion " + I2S(GetUnitTypeId(dc_carrier[19])) + " found=" + I2S(IntegerTertiaryOp(original != dc_carrier[19], 1, 0)))
    call RemoveUnit(original)
    call SetUnitX(dc_carrier[19], dc_x[19])
    call SetUnitY(dc_carrier[19], dc_y[19])
endfunction

function DC_Casters takes nothing returns nothing
    call DC_Cast(2, 'Hblm', 'AHbn', "banish")
    call DC_Cast(6, 'Oshd', 'AOhx', "hex")
    call DC_Cast(18, 'Hmkg', 'AHtb', "thunderbolt")
    call DC_Cast(27, 'Hblm', 'AHbn', "banish")
    call DC_Cast(28, 'Udre', 'AUsl', "sleep")
endfunction

function DC_States takes nothing returns nothing
    local unit u
    local integer i = 0
    loop
        exitwhen i == dc_casters
        call IssueTargetOrder(dc_caster[i], dc_order[i], dc_carrier[dc_target[i]])
        set i = i + 1
    endloop
    call IssuePointOrder(dc_wagon, "attackground", dc_x[31], dc_y[31])
    call PauseUnit(dc_carrier[1], true)
    call SetUnitInvulnerable(dc_carrier[3], true)
    call PauseUnit(dc_carrier[26], true)
    call UnitAddAbility(dc_carrier[4], 'Apiv')
    call ShowUnit(dc_carrier[5], false)
    call UnitRemoveAbility(dc_carrier[7], 'Aap3')
    call SetPlayerAbilityAvailable(Player(3), 'Aap3', false)
    set u = CreateUnit(Player(0), 'Hpal', dc_x[19] + 250.0, dc_y[19], 180.0)
    call SetUnitX(u, dc_x[19] + 250.0)
    call SetUnitY(u, dc_y[19])
    call UnitRemoveAbility(u, 'Aatk')
    set dc_caster[dc_casters] = u
    set dc_casters = dc_casters + 1
    call UnitUseItemTarget(u, UnitAddItemById(u, 'will'), dc_carrier[19])
endfunction

function DC_State takes integer lane returns nothing
    local unit u = dc_carrier[lane]
    local string s = "state " + I2S(lane) + " paused=" + I2S(IntegerTertiaryOp(IsUnitPaused(u), 1, 0)) + " hidden=" + I2S(IntegerTertiaryOp(IsUnitHidden(u), 1, 0))
    set s = s + " BHbn=" + I2S(GetUnitAbilityLevel(u, 'BHbn')) + " BOhx=" + I2S(GetUnitAbilityLevel(u, 'BOhx')) + " BPSE=" + I2S(GetUnitAbilityLevel(u, 'BPSE')) + " BUsl=" + I2S(GetUnitAbilityLevel(u, 'BUsl') + GetUnitAbilityLevel(u, 'BUsp'))
    call DC_Row(s + " invisible=" + I2S(IntegerTertiaryOp(IsUnitInvisible(u, Player(1)), 1, 0)) + " illusion=" + I2S(IntegerTertiaryOp(IsUnitIllusion(u), 1, 0)))
endfunction

function DC_Kill takes nothing returns nothing
    local integer i = 0
    loop
        exitwhen i == 32
        if i == 16 then
            call RemoveUnit(dc_carrier[i])
        else
            if i == 17 then
                call SetUnitExploded(dc_carrier[i], true)
            endif
            call KillUnit(dc_carrier[i])
        endif
        set i = i + 1
    endloop
endfunction

function DC_Ward takes integer lane returns nothing
    local unit u = dc_ward[lane]
    local string s = "ward " + I2S(lane) + " tick=" + I2S(dc_tick) + " neutral=" + I2S(IntegerTertiaryOp(GetPlayerId(GetOwningPlayer(u)) >= bj_MAX_PLAYERS, 1, 0))
    set s = s + " off=" + I2S(R2I(GetUnitX(u) - dc_x[lane])) + "," + I2S(R2I(GetUnitY(u) - dc_y[lane])) + " Aap2=" + I2S(GetUnitAbilityLevel(u, 'Aap2'))
    set s = s + " life=" + I2S(R2I(GetWidgetLife(u) + 0.5)) + " Aloc=" + I2S(GetUnitAbilityLevel(u, 'Aloc')) + " Avul=" + I2S(GetUnitAbilityLevel(u, 'Avul')) + " BTLF=" + I2S(GetUnitAbilityLevel(u, 'BTLF')) + " Bplg=" + I2S(GetUnitAbilityLevel(u, 'Bplg'))
    call DC_Row(s + " summoned=" + I2S(IntegerTertiaryOp(IsUnitType(u, UNIT_TYPE_SUMMONED), 1, 0)) + " facing=" + I2S(R2I(GetUnitFacing(u))))
endfunction

function DC_SeeWard takes nothing returns nothing
    local integer lane = DC_Lane(GetEnumUnit())
    if GetUnitTypeId(GetEnumUnit()) == 'uplg' and lane >= 0 and not dc_made[lane] then
        set dc_ward[lane] = GetEnumUnit()
    endif
endfunction

function DC_Poll takes nothing returns nothing
    local group g = CreateGroup()
    local integer i = 0
    loop
        exitwhen i == bj_MAX_PLAYER_SLOTS
        call GroupEnumUnitsOfPlayer(g, Player(i), null)
        call ForGroup(g, function DC_SeeWard)
        call GroupClear(g)
        set i = i + 1
    endloop
    call DestroyGroup(g)
    set i = 0
    loop
        exitwhen i == 32
        if dc_ward[i] != null and not dc_made[i] then
            set dc_made[i] = true
            call DC_Ward(i)
        elseif dc_ward[i] != null and GetWidgetLife(dc_ward[i]) < 0.5 then
            call DC_Row("gone " + I2S(i) + " tick=" + I2S(dc_tick))
            set dc_ward[i] = null
        endif
        set i = i + 1
    endloop
endfunction

// Takes a victim out of every cloud and keeps it.
function DC_Leave takes integer lane returns unit
    local unit u = dc_victim[lane]
    set dc_victim[lane] = null
    call SetUnitX(u, dc_x[0] - 900.0 - 100.0 * lane)
    call SetUnitY(u, dc_y[0])
    return u
endfunction

function DC_Night takes nothing returns nothing
    call SetTimeOfDay(0.0)
    call DC_Carrier(0, Player(PLAYER_NEUTRAL_AGGRESSIVE), 'nmpg', 0)
    call DC_Carrier(1, Player(PLAYER_NEUTRAL_AGGRESSIVE), 'nepl', 0)
    call DC_Carrier(2, Player(0), 'nmpg', 0)
endfunction

function DC_Asleep takes nothing returns nothing
    local integer i = 0
    loop
        exitwhen i == 3
        call DC_Row("asleep " + I2S(i) + " sleeping=" + I2S(IntegerTertiaryOp(UnitIsSleeping(dc_carrier[i]), 1, 0)) + " infected=" + I2S(GetUnitAbilityLevel(dc_victim[i], 'Bapl')))
        set i = i + 1
    endloop
endfunction

// One tick is a quarter of a second.
function DC_Tick takes nothing returns nothing
    local integer i = 0
    set dc_tick = dc_tick + 1
    if dc_tick == 1 then
        call DC_Casters()
    elseif dc_tick == 6 then
        call DC_States()
    elseif dc_tick == 10 then
        call DC_FindIllusion()
    elseif dc_tick == 16 then
        loop
            exitwhen i == dc_casters
            call RemoveUnit(dc_caster[i])
            set i = i + 1
        endloop
        call DC_Victims()
    elseif dc_tick == 22 then
        loop
            exitwhen i == 32
            call DC_State(i)
            set i = i + 1
        endloop
        call RemoveUnit(dc_wagon)
        call DC_Infected("carrier")
        set dc_left0 = DC_Leave(0)
        set dc_left13 = DC_Leave(13)
        call DC_Kill()
    elseif dc_tick == 24 then
        set dc_caster[0] = CreateUnit(Player(1), 'hfoo', dc_x[30] - 130.0, dc_y[30], 0.0)
    elseif dc_tick == 30 then
        call DC_Victims()
    elseif dc_tick == 36 then
        call DC_Infected("dead")
        call DC_Row("left 0=" + I2S(GetUnitAbilityLevel(dc_left0, 'Bapl')) + " 13=" + I2S(GetUnitAbilityLevel(dc_left13, 'Bapl')))
        call DC_Row("attacker " + OrderId2String(GetUnitCurrentOrder(dc_caster[0])) + " ward=" + I2S(IntegerTertiaryOp(GetWidgetLife(dc_ward[30]) < 100.0, 1, 0)))
        call DC_Row("reborn " + I2S(IntegerTertiaryOp(GetWidgetLife(dc_carrier[29]) > 0.5, 1, 0)))
    elseif dc_tick == 80 then
        call DC_Night()
    elseif dc_tick == 96 then
        call DC_Victims()
    elseif dc_tick == 102 then
        call DC_Asleep()
        call DC_Row("left 0=" + I2S(GetUnitAbilityLevel(dc_left0, 'Bapl')) + " 13=" + I2S(GetUnitAbilityLevel(dc_left13, 'Bapl')))
        call DC_Row("done S end")
        call PreloadGenEnd("disease-cloud-carrier.txt")
        call PauseTimer(GetExpiredTimer())
        return
    endif
    if dc_tick >= 22 and dc_tick < 80 then
        call DC_Poll()
    endif
endfunction

function DC_Summoned takes nothing returns nothing
    call DC_Row("summon lane=" + I2S(DC_Lane(GetSummonedUnit())) + " type=" + UnitId2String(GetUnitTypeId(GetSummonedUnit())) + " by=" + UnitId2String(GetUnitTypeId(GetSummoningUnit())))
endfunction

function DC_WardDied takes nothing returns nothing
    if GetUnitTypeId(GetDyingUnit()) == 'uplg' then
        call DC_Row("death lane=" + I2S(DC_Lane(GetDyingUnit())) + " tick=" + I2S(dc_tick))
    endif
endfunction

function DC_Remove takes nothing returns nothing
    call RemoveUnit(GetEnumUnit())
endfunction

function Probe_Start takes nothing returns nothing
    local group g = CreateGroup()
    local trigger t = CreateTrigger()
    local trigger d = CreateTrigger()
    local integer i = 0
    local integer j
    call SetTimeOfDay(12.0)
    call FogModifierStart(CreateFogModifierRect(Player(1), FOG_OF_WAR_VISIBLE, bj_mapInitialPlayableArea, true, false))
    call GroupEnumUnitsInRect(g, bj_mapInitialPlayableArea, null)
    call ForGroup(g, function DC_Remove)
    call DestroyGroup(g)
    call PreloadGenClear()
    call PreloadGenStart()
    loop
        exitwhen i == 4
        set j = 0
        loop
            exitwhen j == 4
            if i != j then
                call SetPlayerAllianceStateBJ(Player(i), Player(j), bj_ALLIANCE_UNALLIED)
            endif
            set j = j + 1
        endloop
        set i = i + 1
    endloop
    set i = 0
    loop
        exitwhen i == bj_MAX_PLAYER_SLOTS
        call TriggerRegisterPlayerUnitEvent(t, Player(i), EVENT_PLAYER_UNIT_SUMMON, null)
        call TriggerRegisterPlayerUnitEvent(d, Player(i), EVENT_PLAYER_UNIT_DEATH, null)
        set i = i + 1
    endloop
    call TriggerAddAction(t, function DC_Summoned)
    call TriggerAddAction(d, function DC_WardDied)
    set i = 0
    loop
        exitwhen i == 32
        set dc_x[i] = -2250.0 + 900.0 * ModuloInteger(i, 6)
        set dc_y[i] = 1800.0 - 900.0 * (i / 6)
        set i = i + 1
    endloop
    call SetPlayerTechResearched(Player(2), 'Rupc', 1)
    set i = 0
    loop
        exitwhen i == 32
        call DC_Carrier(i, Player(0), 'nmpg', 0)
        set i = i + 1
        if i == 8 then
            call DC_Carrier(8, Player(3), 'nmpg', 0)
            call DC_Carrier(9, Player(0), 'uabo', 0)
            call DC_Carrier(10, Player(2), 'uabo', 0)
            call DC_Carrier(11, Player(PLAYER_NEUTRAL_AGGRESSIVE), 'nmpg', 0)
            call DC_Carrier(12, Player(0), 'hfoo', 'Aap2')
            call DC_Carrier(13, Player(0), 'hfoo', 'Aap4')
            call DC_Carrier(14, Player(0), 'Hpal', 'Aap3')
            call DC_Carrier(15, Player(0), 'hhou', 'Aap3')
            set i = 16
        elseif i == 20 then
            call DC_Carrier(20, Player(PLAYER_NEUTRAL_AGGRESSIVE), 'uabo', 0)
            call DC_Carrier(21, Player(2), 'nmpg', 0)
            call DC_Carrier(22, Player(PLAYER_NEUTRAL_PASSIVE), 'nmpg', 0)
            call DC_Carrier(23, Player(PLAYER_NEUTRAL_AGGRESSIVE), 'hfoo', 'Aap3')
            call DC_Carrier(24, Player(PLAYER_NEUTRAL_AGGRESSIVE), 'nepl', 0)
            call DC_Carrier(25, Player(3), 'hfoo', 'ACav')
            call DC_Carrier(26, Player(0), 'hfoo', 'ACav')
            call DC_Carrier(27, Player(2), 'hfoo', 'ACav')
            call DC_Carrier(28, Player(0), 'nmpg', 0)
            call DC_Carrier(29, Player(0), 'Otch', 'Aap3')
            call SetHeroLevel(dc_carrier[29], 6, false)
            call SelectHeroSkill(dc_carrier[29], 'AOre')
            call DC_Carrier(30, Player(0), 'nmpg', 0)
            set dc_wagon = CreateUnit(Player(2), 'umtw', dc_x[31] + 700.0, dc_y[31], 180.0)
            call SetUnitAcquireRange(dc_wagon, 0.0)
            set i = 32
        endif
    endloop
    call TimerStart(CreateTimer(), 0.25, true, function DC_Tick)
endfunction
