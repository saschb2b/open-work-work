//===========================================================================
// PROBE (#3114): which area spells pass a paused, a hidden, a stunned and an invulnerable unit by. Needs open flat ground of
// 8000 by 8000 around the middle: run it on an empty map with --stock. One scene each 14 s, all at once 1600 apart: a
// disarmed caster of Player 1 casts at the middle of five disarmed Mountain Giants (life 1600) of Player 0 round it, 90
// from it: one free, one paused, one hidden, one stunned (a Hurl Boulder each 1.5 s does that; its damage is left out), one
// invulnerable. The state begins before the cast and lasts.
// Rows: name, the order's answer | hits of the free one and their sum | paused | hidden | stunned | invulnerable, with b
// where the spell's buff came.
// globals
//     unit array ha_caster
//     unit array ha_unit
//     integer array ha_hits
//     real array ha_sum
//     boolean array ha_mark
//     integer array ha_buff
//     string array ha_row
//     integer ha_used = 0
//     integer ha_wave = 0
//     trigger ha_trigger = null
// endglobals
//===========================================================================
function HA_Hit takes nothing returns nothing
    local integer i = GetUnitUserData(GetTriggerUnit())
    if GetEventDamage() > 0.0 and GetEventDamageSource() != null and GetUnitTypeId(GetEventDamageSource()) != 'ngrk' then
        set ha_hits[i] = ha_hits[i] + 1
        set ha_sum[i] = ha_sum[i] + GetEventDamage()
    endif
endfunction

function HA_Watch takes nothing returns nothing
    local integer i = 0
    loop
        exitwhen i == ha_used * 5
        if ha_buff[i / 5] != 0 and GetUnitAbilityLevel(ha_unit[i], ha_buff[i / 5]) > 0 then
            set ha_mark[i] = true
        endif
        set i = i + 1
    endloop
endfunction

// kind: 1 at the middle, 2 without a target (the caster stands in the middle), 3 at the free unit
function HA_Add takes string name, integer caster, integer skill, integer buff, string order, integer kind returns nothing
    local integer s = ha_used
    local real x = -3200.0 + 1600.0 * I2R(s - s / 5 * 5)
    local real y = -3200.0 + 1600.0 * I2R(s / 5)
    local integer i = 0
    local unit u
    local boolean ok
    set ha_used = s + 1
    loop
        exitwhen i == 5
        set u = CreateUnit(Player(0), 'emtg', x + 90.0 * Cos(1.2566 * I2R(i)), y + 90.0 * Sin(1.2566 * I2R(i)), 0.0)
        call SetUnitPathing(u, false)
        call SetUnitX(u, x + 90.0 * Cos(1.2566 * I2R(i)))
        call SetUnitY(u, y + 90.0 * Sin(1.2566 * I2R(i)))
        call UnitAddAbility(u, 'Abun')
        call UnitRemoveAbility(u, 'Arsk')
        call IssueImmediateOrder(u, "holdposition")
        call SetUnitUserData(u, s * 5 + i)
        call TriggerRegisterUnitEvent(ha_trigger, u, EVENT_UNIT_DAMAGED)
        set ha_unit[s * 5 + i] = u
        set ha_hits[s * 5 + i] = 0
        set ha_sum[s * 5 + i] = 0.0
        set ha_mark[s * 5 + i] = false
        set i = i + 1
    endloop
    call PauseUnit(ha_unit[s * 5 + 1], true)
    call ShowUnit(ha_unit[s * 5 + 2], false)
    call SetUnitInvulnerable(ha_unit[s * 5 + 4], true)
    set ha_buff[s] = buff
    if kind == 2 then
        set ha_caster[s] = CreateUnit(Player(1), caster, x, y, 0.0)
        call SetUnitPathing(ha_caster[s], false)
        call SetUnitX(ha_caster[s], x)
        call SetUnitY(ha_caster[s], y)
    else
        set ha_caster[s] = CreateUnit(Player(1), caster, x - 500.0, y, 0.0)
    endif
    call UnitAddAbility(ha_caster[s], 'Abun')
    call SetUnitInvulnerable(ha_caster[s], true)
    if IsUnitType(ha_caster[s], UNIT_TYPE_HERO) then
        call SetHeroLevel(ha_caster[s], 10, false)
        call SelectHeroSkill(ha_caster[s], skill)
    else
        call UnitAddAbility(ha_caster[s], skill)
    endif
    call SetUnitState(ha_caster[s], UNIT_STATE_MANA, 1000.0)
    if kind == 1 then
        set ok = IssuePointOrder(ha_caster[s], order, x, y)
    elseif kind == 2 then
        set ok = IssueImmediateOrder(ha_caster[s], order)
    else
        set ok = IssueTargetOrder(ha_caster[s], order, ha_unit[s * 5])
    endif
    if ok then
        set ha_row[s] = name + " ok"
    else
        set ha_row[s] = name + " no"
    endif
    set u = null
endfunction

function HA_Stun takes nothing returns nothing
    local integer s = 0
    local unit u
    loop
        exitwhen s == ha_used
        set u = CreateUnit(Player(1), 'ngrk', GetUnitX(ha_unit[s * 5 + 3]) + 60.0, GetUnitY(ha_unit[s * 5 + 3]), 180.0)
        call UnitAddAbility(u, 'ACtb')
        call UnitAddAbility(u, 'Abun')
        call SetUnitInvulnerable(u, true)
        call UnitApplyTimedLife(u, 'BTLF', 2.0)
        call IssueTargetOrder(u, "creepthunderbolt", ha_unit[s * 5 + 3])
        set s = s + 1
    endloop
    set u = null
endfunction

function HA_Cell takes integer i returns string
    local string s = " | " + I2S(ha_hits[i]) + " " + R2SW(ha_sum[i], 1, 0)
    if ha_mark[i] then
        return s + "b"
    endif
    return s
endfunction

function HA_Next takes nothing returns nothing
    local integer s = 0
    loop
        exitwhen s == ha_used
        call Preload("PROBE " + ha_row[s] + HA_Cell(s * 5) + HA_Cell(s * 5 + 1) + HA_Cell(s * 5 + 2) + HA_Cell(s * 5 + 3) + HA_Cell(s * 5 + 4))
        call RemoveUnit(ha_caster[s])
        call RemoveUnit(ha_unit[s * 5])
        call RemoveUnit(ha_unit[s * 5 + 1])
        call RemoveUnit(ha_unit[s * 5 + 2])
        call RemoveUnit(ha_unit[s * 5 + 3])
        call RemoveUnit(ha_unit[s * 5 + 4])
        set s = s + 1
    endloop
    set ha_used = 0
    set ha_wave = ha_wave + 1
    if ha_wave == 1 then
        call HA_Add("Immolation", 'Edem', 'AEim', 0, "immolation", 2)
        call HA_Add("Thunder Clap", 'Hmkg', 'AHtc', 'BHtc', "thunderclap", 2)
        call HA_Add("War Stomp", 'Otch', 'AOws', 'BPSE', "stomp", 2)
        call HA_Add("Fan of Knives", 'Ewar', 'AEfk', 0, "fanofknives", 2)
        call HA_Add("Howl of Terror", 'Nplh', 'ANht', 'BNht', "howlofterror", 2)
        call HA_Add("Starfall", 'Emoo', 'AEsf', 0, "starfall", 2)
        call HA_Add("Earthquake", 'Ofar', 'AOeq', 'BOeq', "earthquake", 1)
        call HA_Add("Shockwave", 'Otch', 'AOsh', 0, "shockwave", 1)
        call HA_Add("Carrion Swarm", 'Udre', 'AUcs', 0, "carrionswarm", 1)
        call HA_Add("Impale", 'Ucrl', 'AUim', 'BUim', "impale", 1)
        call HA_Add("Breath of Fire", 'Npbm', 'ANbf', 0, "breathoffire", 1)
        call HA_Add("Silence", 'Nbrn', 'ANsi', 'BNsi', "silence", 1)
        call HA_Add("Rain of Fire", 'Nplh', 'ANrf', 'BNrd', "rainoffire", 1)
        call HA_Add("Blizzard", 'Hamg', 'AHbz', 0, "blizzard", 1)
        call HA_Add("Flame Strike", 'Hblm', 'AHfs', 'BHfs', "flamestrike", 1)
        call HA_Add("Death and Decay", 'Udea', 'AUdd', 'BUdd', "deathanddecay", 1)
        call HA_Add("Cluster Rockets", 'Ntin', 'ANcs', 'BPSE', "clusterrockets", 1)
        call HA_Add("Volcano", 'Nfir', 'ANvc', 'BPSE', "volcano", 1)
        call HA_Add("Frost Nova", 'Ulic', 'AUfn', 'Bfro', "frostnova", 3)
        call HA_Add("Chain Lightning", 'Ofar', 'AOcl', 0, "chainlightning", 3)
        call HA_Add("Acid Bomb", 'Nalc', 'ANab', 'BNab', "acidbomb", 3)
        call HA_Add("Drunken Haze", 'Npbm', 'ANdh', 'BNdh', "drunkenhaze", 3)
        call HA_Add("Forked Lightning", 'Hvsh', 'ANfl', 0, "forkedlightning", 3)
        call HA_Add("Inferno", 'Udre', 'AUin', 'BPSE', "inferno", 1)
        call HA_Add("Monsoon", 'hmpr', 'ANmo', 0, "monsoon", 1)
    else
        call PauseTimer(GetExpiredTimer())
        call Preload("PROBE done S end")
        call PreloadGenEnd("held-area.txt")
    endif
endfunction

function Probe_Start takes nothing returns nothing
    call PreloadGenClear()
    call PreloadGenStart()
    call FogEnable(false)
    call FogMaskEnable(false)
    call SetFloatGameState(GAME_STATE_TIME_OF_DAY, 12.0)
    call SuspendTimeOfDay(true)
    call SetPlayerAllianceStateBJ(Player(0), Player(1), bj_ALLIANCE_UNALLIED)
    call SetPlayerAllianceStateBJ(Player(1), Player(0), bj_ALLIANCE_UNALLIED)
    set ha_trigger = CreateTrigger()
    call TriggerAddAction(ha_trigger, function HA_Hit)
    call TimerStart(CreateTimer(), 0.1, true, function HA_Watch)
    call TimerStart(CreateTimer(), 14.0, true, function HA_Next)
    call TimerStart(CreateTimer(), 1.5, true, function HA_Stun)
endfunction
