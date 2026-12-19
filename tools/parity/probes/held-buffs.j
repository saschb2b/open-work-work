//===========================================================================
// PROBE (#3114): does a buff's time stand still while its unit is paused. Needs open flat ground of 8000 by 8000 around
// the middle: run it on an empty map with --stock. Two cells per buff, both cast at 0.5 s; the second cell's unit is paused
// for 6 s, from half a second after the buff came. Casters and targets are disarmed ('Abun').
// Rows: name, the order's answer | the buff's length on the free unit, on the paused one ("-" = it never came, ">" = it was
// still there after 100 s). held-ticks.j has the buffs that hurt or heal.
// globals
//     unit array hb_unit
//     unit array hb_caster
//     integer array hb_buff
//     integer array hb_state
//     real array hb_from
//     real array hb_till
//     string array hb_row
//     integer hb_used = 0
//     real hb_now = 0.0
// endglobals
//===========================================================================
function HB_Cell takes integer side, integer target, integer caster, integer skill, integer buff, string order, integer kind returns boolean
    local integer i = hb_used
    local real x = -3700.0 + 1000.0 * I2R(i - i / 8 * 8)
    local real y = -3300.0 + 1300.0 * I2R(i / 8)
    set hb_used = i + 1
    set hb_unit[i] = CreateUnit(Player(0), target, x, y, 0.0)
    set hb_buff[i] = buff
    set hb_state[i] = 0
    call UnitAddAbility(hb_unit[i], 'Abun')
    if kind == 4 then // the unit itself
        set hb_caster[i] = hb_unit[i]
    else
        set hb_caster[i] = CreateUnit(Player(side), caster, x + 300.0, y, 180.0)
        call UnitAddAbility(hb_caster[i], 'Abun')
    endif
    if skill == 0 then
        call UnitApplyTimedLife(hb_unit[i], buff, 12.0)
        return true
    endif
    if IsUnitType(hb_caster[i], UNIT_TYPE_HERO) then
        call SetHeroLevel(hb_caster[i], 6, false)
        call SelectHeroSkill(hb_caster[i], skill)
    else
        call UnitAddAbility(hb_caster[i], skill)
    endif
    call SetUnitState(hb_caster[i], UNIT_STATE_MANA, 1000.0)
    if kind == 1 then
        return IssueTargetOrder(hb_caster[i], order, hb_unit[i])
    elseif kind == 2 then
        return IssuePointOrder(hb_caster[i], order, x, y)
    endif
    return IssueImmediateOrder(hb_caster[i], order)
endfunction

// kind: 1 at the unit, 2 at its place, 3 without a target, 4 by the unit itself
function HB_Add takes string name, integer side, integer target, integer caster, integer skill, integer buff, string order, integer kind returns nothing
    local boolean free = HB_Cell(side, target, caster, skill, buff, order, kind)
    local boolean held = HB_Cell(side, target, caster, skill, buff, order, kind)
    if free and held then
        set hb_row[hb_used - 2] = name + " ok"
    else
        set hb_row[hb_used - 2] = name + " no"
    endif
endfunction

function HB_Poll takes nothing returns nothing
    local integer i = 0
    local boolean there
    set hb_now = hb_now + 0.05
    loop
        exitwhen i == hb_used
        set there = GetUnitAbilityLevel(hb_unit[i], hb_buff[i]) > 0
        if there and hb_state[i] == 0 then
            set hb_from[i] = hb_now
            set hb_state[i] = 1
        elseif hb_state[i] > 0 and hb_state[i] < 4 and not there then
            set hb_till[i] = hb_now
            set hb_state[i] = 4
        endif
        if i - i / 2 * 2 == 1 and hb_state[i] == 1 and hb_now >= hb_from[i] + 0.5 then
            call PauseUnit(hb_unit[i], true)
            set hb_state[i] = 2
        elseif hb_state[i] == 2 and hb_now >= hb_from[i] + 6.5 then
            call PauseUnit(hb_unit[i], false)
            set hb_state[i] = 3
        endif
        // a caster casts once
        if hb_state[i] == 1 and hb_caster[i] != hb_unit[i] then
            call SetUnitState(hb_caster[i], UNIT_STATE_MANA, 0.0)
        endif
        set i = i + 1
    endloop
endfunction

function HB_Long takes integer i returns string
    if hb_state[i] == 0 then
        return " -"
    elseif hb_state[i] < 4 then
        return " >"
    endif
    return " " + R2SW(hb_till[i] - hb_from[i], 1, 1)
endfunction

function HB_End takes nothing returns nothing
    local integer i = 0
    loop
        exitwhen i == hb_used
        call Preload("PROBE " + hb_row[i] + " |" + HB_Long(i) + HB_Long(i + 1))
        set i = i + 2
    endloop
    call Preload("PROBE done S end")
    call PreloadGenEnd("held-buffs.txt")
endfunction

function HB_Start takes nothing returns nothing
    call TimerStart(CreateTimer(), 0.05, true, function HB_Poll)
    call HB_Add("Slow", 1, 'hfoo', 'hmpr', 'ACsw', 'Bslo', "slow", 1)
    call HB_Add("Curse", 1, 'hfoo', 'hmpr', 'ACcs', 'Bcrs', "curse", 1)
    call HB_Add("Faerie Fire", 1, 'hfoo', 'hmpr', 'ACff', 'Bfae', "faeriefire", 1)
    call HB_Add("Cripple", 1, 'hfoo', 'hmpr', 'ACcr', 'Bcri', "cripple", 1)
    call HB_Add("Sleep", 1, 'hfoo', 'hmpr', 'ACsl', 'BUsl', "sleep", 1)
    call HB_Add("Hurl Boulder's stun", 1, 'hfoo', 'hmpr', 'ACtb', 'BPSE', "creepthunderbolt", 1)
    call HB_Add("Cyclone", 1, 'hfoo', 'hmpr', 'ACcy', 'Bcy2', "cyclone", 1)
    call HB_Add("Ensnare", 1, 'hfoo', 'hmpr', 'ACen', 'Beng', "ensnare", 1)
    call HB_Add("Banish", 1, 'hfoo', 'hmpr', 'ACbn', 'BHbn', "banish", 1)
    call HB_Add("Purge", 1, 'hfoo', 'hmpr', 'ACpu', 'Bprg', "purge", 1)
    call HB_Add("Frost Nova's slow", 1, 'hfoo', 'hmpr', 'ACfn', 'Bfro', "frostnova", 1)
    call HB_Add("Howl of Terror", 1, 'hfoo', 'hmpr', 'Acht', 'BNht', "howlofterror", 3)
    call HB_Add("Silence", 1, 'hmpr', 'hmpr', 'ACsi', 'BNsi', "silence", 2)
    call HB_Add("Hex", 1, 'hfoo', 'hmpr', 'AChx', 'BOhx', "hex", 1)
    call HB_Add("Drunken Haze", 1, 'hfoo', 'Npbm', 'ANdh', 'BNdh', "drunkenhaze", 1)
    call HB_Add("Bloodlust", 0, 'hfoo', 'hmpr', 'ACbl', 'Bblo', "bloodlust", 1)
    call HB_Add("Inner Fire", 0, 'hfoo', 'hmpr', 'ACif', 'Binf', "innerfire", 1)
    call HB_Add("Lightning Shield", 0, 'hfoo', 'hmpr', 'ACls', 'Blsh', "lightningshield", 1)
    call HB_Add("Anti-magic Shell", 0, 'hfoo', 'hmpr', 'ACam', 'Bams', "antimagicshell", 1)
    call HB_Add("Divine Shield", 0, 'Hpal', 'Hpal', 'AHds', 'BHds', "divineshield", 4)
    call HB_Add("Wind Walk", 0, 'Obla', 'Obla', 'AOwk', 'BOwk', "windwalk", 4)
    call HB_Add("Soul Burn", 1, 'hfoo', 'Nfir', 'ANso', 'BNso', "soulburn", 1)
    call HB_Add("Rejuvenation", 0, 'hfoo', 'hmpr', 'ACrj', 'Brej', "rejuvination", 1)
    call HB_Add("Timed life", 0, 'hfoo', 'hfoo', 0, 'BTLF', "", 4)
    call TimerStart(CreateTimer(), 100.0, false, function HB_End)
endfunction

function Probe_Start takes nothing returns nothing
    call PreloadGenClear()
    call PreloadGenStart()
    call FogEnable(false)
    call FogMaskEnable(false)
    call SetFloatGameState(GAME_STATE_TIME_OF_DAY, 12.0)
    call SuspendTimeOfDay(true)
    call SetPlayerTechResearched(Player(0), 'Rhpt', 2)
    call SetPlayerAllianceStateBJ(Player(0), Player(1), bj_ALLIANCE_UNALLIED)
    call SetPlayerAllianceStateBJ(Player(1), Player(0), bj_ALLIANCE_UNALLIED)
    call TimerStart(CreateTimer(), 1.0, false, function HB_Start)
endfunction
