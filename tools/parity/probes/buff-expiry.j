//===========================================================================
// PROBE (#3103): which buffs raise a zero-damage event on their unit as they run out by themselves. Needs open flat ground
// of 8000 by 8000 around the middle: run it on an empty map with --stock. Twenty-five cells at once, each a disarmed caster of
// Player 1 ('Abun') 300 east of a disarmed Footman of Player 0, casting once. The buffs may last up to 130 s.
// Rows: name, the order's answer | every zero from 1.5 s on: its time, b = the buff is still there, ! = not by the caster.
// globals
//     unit array bx_target
//     unit array bx_caster
//     integer array bx_buff
//     string array bx_row
//     string array bx_log
//     integer bx_used = 0
//     timer bx_clock = null
//     trigger bx_hits = null
// endglobals
//===========================================================================
function BX_Hit takes nothing returns nothing
    local unit u = GetTriggerUnit()
    local integer i = GetUnitUserData(u)
    local real t = TimerGetElapsed(bx_clock)
    if t > 1.5 and GetEventDamage() == 0.0 and StringLength(bx_log[i]) < 150 then
        set bx_log[i] = bx_log[i] + " " + R2SW(t, 1, 1)
        if GetUnitAbilityLevel(u, bx_buff[i]) > 0 then
            set bx_log[i] = bx_log[i] + "b"
        endif
        if GetEventDamageSource() != bx_caster[i] then
            set bx_log[i] = bx_log[i] + "!"
        endif
    endif
    set u = null
endfunction

function BX_Spent takes nothing returns nothing
    if GetOwningPlayer(GetTriggerUnit()) == Player(1) then
        call SetUnitState(GetTriggerUnit(), UNIT_STATE_MANA, 0.0)
    endif
endfunction

// kind: 1 at the unit, 2 at its place, 3 without a target
function BX_Add takes string name, integer caster, integer skill, integer buff, string order, integer kind returns nothing
    local integer i = bx_used
    local real x = -3400.0 + 1600.0 * I2R(i - i / 5 * 5)
    local real y = -3200.0 + 1600.0 * I2R(i / 5)
    local boolean ok
    set bx_used = i + 1
    set bx_target[i] = CreateUnit(Player(0), 'hfoo', x, y, 0.0)
    set bx_caster[i] = CreateUnit(Player(1), caster, x + 300.0, y, 180.0)
    set bx_buff[i] = buff
    set bx_log[i] = ""
    call SetUnitUserData(bx_target[i], i)
    call UnitAddAbility(bx_target[i], 'Abun')
    call UnitAddAbility(bx_caster[i], 'Abun')
    call TriggerRegisterUnitEvent(bx_hits, bx_target[i], EVENT_UNIT_DAMAGED)
    if IsUnitType(bx_caster[i], UNIT_TYPE_HERO) then
        call SetHeroLevel(bx_caster[i], 6, false)
        call SelectHeroSkill(bx_caster[i], skill)
    else
        call UnitAddAbility(bx_caster[i], skill)
    endif
    call SetUnitState(bx_caster[i], UNIT_STATE_MANA, 1000.0)
    if kind == 1 then
        set ok = IssueTargetOrder(bx_caster[i], order, bx_target[i])
    elseif kind == 2 then
        set ok = IssuePointOrder(bx_caster[i], order, x, y)
    else
        set ok = IssueImmediateOrder(bx_caster[i], order)
    endif
    if ok then
        set bx_row[i] = name + " ok"
    else
        set bx_row[i] = name + " no"
    endif
endfunction

function BX_End takes nothing returns nothing
    local integer i = 0
    loop
        exitwhen i == bx_used
        call Preload("PROBE " + bx_row[i] + " |" + bx_log[i] + " | " + I2S(GetUnitAbilityLevel(bx_target[i], bx_buff[i])))
        set i = i + 1
    endloop
    call Preload("PROBE done S end")
    call PreloadGenEnd("buff-expiry.txt")
endfunction

function BX_Start takes nothing returns nothing
    call TimerStart(bx_clock, 1000.0, false, null)
    call BX_Add("Slow", 'hmpr', 'ACsw', 'Bslo', "slow", 1)
    call BX_Add("Sleep", 'hmpr', 'ACsl', 'BUsl', "sleep", 1)
    call BX_Add("Hex", 'hmpr', 'AChx', 'BOhx', "hex", 1)
    call BX_Add("Curse", 'hmpr', 'ACcs', 'Bcrs', "curse", 1)
    call BX_Add("Cripple", 'hmpr', 'ACcr', 'Bcri', "cripple", 1)
    call BX_Add("Faerie Fire", 'hmpr', 'ACff', 'Bfae', "faeriefire", 1)
    call BX_Add("Ensnare", 'hmpr', 'ACen', 'Beng', "ensnare", 1)
    call BX_Add("Entangling Roots", 'hmpr', 'Aenr', 'BEer', "entanglingroots", 1)
    call BX_Add("Cyclone", 'hmpr', 'ACcy', 'Bcy2', "cyclone", 1)
    call BX_Add("Purge", 'hmpr', 'ACpu', 'Bprg', "purge", 1)
    call BX_Add("Banish", 'hmpr', 'ACbn', 'BHbn', "banish", 1)
    call BX_Add("Unholy Frenzy", 'hmpr', 'ACuf', 'BUhf', "unholyfrenzy", 1)
    call BX_Add("Lightning Shield", 'hmpr', 'ACls', 'Blsh', "lightningshield", 1)
    call BX_Add("Anti-magic Shell", 'hmpr', 'ACam', 'Bams', "antimagicshell", 1)
    call BX_Add("Parasite", 'hmpr', 'ACpa', 'BNpa', "parasite", 1)
    call BX_Add("Hurl Boulder", 'hmpr', 'ACtb', 'BPSE', "creepthunderbolt", 1)
    call BX_Add("Fire Bolt", 'hmpr', 'Awfb', 'BPSE', "firebolt", 1)
    call BX_Add("War Stomp", 'hmpr', 'Awrs', 'BPSE', "stomp", 3)
    call BX_Add("Frost Nova", 'hmpr', 'ACfn', 'Bfro', "frostnova", 1)
    call BX_Add("Howl of Terror", 'hmpr', 'Acht', 'BNht', "howlofterror", 3)
    call BX_Add("Silence", 'hmpr', 'ACsi', 'BNsi', "silence", 2)
    call BX_Add("Soul Burn", 'Nfir', 'ANso', 'BNso', "soulburn", 1)
    call BX_Add("Shadow Strike", 'Ewar', 'AEsh', 'BEsh', "shadowstrike", 1)
    call BX_Add("Acid Bomb", 'Nalc', 'ANab', 'BNab', "acidbomb", 1)
    call BX_Add("Drunken Haze", 'Npbm', 'ANdh', 'BNdh', "drunkenhaze", 1)
    call TimerStart(CreateTimer(), 130.0, false, function BX_End)
endfunction

function Probe_Start takes nothing returns nothing
    local trigger t = CreateTrigger()
    call PreloadGenClear()
    call PreloadGenStart()
    call FogEnable(false)
    call FogMaskEnable(false)
    call SetFloatGameState(GAME_STATE_TIME_OF_DAY, 12.0)
    call SuspendTimeOfDay(true)
    call SetPlayerAllianceStateBJ(Player(0), Player(1), bj_ALLIANCE_UNALLIED)
    call SetPlayerAllianceStateBJ(Player(1), Player(0), bj_ALLIANCE_UNALLIED)
    set bx_hits = CreateTrigger()
    call TriggerAddAction(bx_hits, function BX_Hit)
    set bx_clock = CreateTimer()
    call TriggerRegisterPlayerUnitEvent(t, Player(1), EVENT_PLAYER_UNIT_SPELL_EFFECT, null)
    call TriggerAddAction(t, function BX_Spent)
    call TimerStart(CreateTimer(), 1.0, false, function BX_Start)
    set t = null
endfunction
