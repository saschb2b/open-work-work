//===========================================================================
// PROBE: what each unit dispel removes. In every scene a target Footman collects eight buffs from casters around it
// at 1 s: Inner Fire, Bloodlust, Unholy Frenzy and Rejuvenation (positive, from the target's own side) and Slow,
// Curse, Cripple and Faerie Fire (negative, from the other side). The target is player 1's, an enemy of the dispeller,
// except in the "-friend" scenes, where it is player 0's. Every unit has acquisition range 0. At 6 s a dispeller of player 0 casts on it: Dispel Magic, Purge,
// Abolish Magic, Devour Magic, Disenchant or Spell Steal (a Footman of the stealing side's stands 250 beside to take
// the stolen buff). A summoned Water Elemental of player 1 beside each target shows what the area dispels do to
// summons. Every autocast is switched off at 0.2 s. Logged at 5.5, 8 and 12 s: each buff's level on the target, on the taker and the summon's life.
// `python3 tools/oww.py parity tools/parity/probes/unit-dispel.j --record` splices it into (4)LostTemple.w3m.
//
// globals
//     unit array ud_t
//     unit array ud_s
//     unit array ud_k
//     unit array ud_d
//     string array ud_name
//     string array ud_ord
//     integer array ud_kind
//     unit array ud_cast
//     string array ud_cord
//     integer ud_nc = 0
//     integer ud_n = 0
//     integer ud_tick = 0
//     integer array ud_bid
// endglobals
//===========================================================================
function UD_Caster takes player p, integer ut, string ord, unit t, real a returns nothing
    local unit c = CreateUnit(p, ut, GetUnitX(t) + 320.0 * Cos(a), GetUnitY(t) + 320.0 * Sin(a), 0.0)
    call SetUnitAcquireRange(c, 0.0)
    call BlzSetUnitMaxMana(c, 1000)
    call SetUnitState(c, UNIT_STATE_MANA, 1000.0)
    set ud_cast[ud_nc] = c
    set ud_cord[ud_nc] = ord
    set ud_kind[ud_nc] = ud_n - 1
    set ud_nc = ud_nc + 1
    set c = null
endfunction

function UD_Add takes string name, integer dt, string ord, boolean friend returns nothing
    local integer i = ud_n
    local real x = -2750.0 + I2R(ModuloInteger(i, 5)) * 1350.0
    local real y = -1800.0 + I2R(i / 5) * 1500.0
    local player good = Player(1)
    local player bad = Player(0)
    if friend then
        set good = Player(0)
        set bad = Player(1)
    endif
    set ud_t[i] = CreateUnit(good, 'hfoo', x, y, 0.0)
    set ud_k[i] = CreateUnit(bad, 'hfoo', x, y + 250.0, 0.0)
    call SetUnitAcquireRange(ud_t[i], 0.0)
    call SetUnitAcquireRange(ud_k[i], 0.0)
    set ud_s[i] = CreateUnit(Player(1), 'hwat', x + 120.0, y, 0.0)
    call UnitAddType(ud_s[i], UNIT_TYPE_SUMMONED)
    call SetUnitAcquireRange(ud_s[i], 0.0)
    set ud_name[i] = name
    set ud_ord[i] = ord
    set ud_n = ud_n + 1
    call UD_Caster(good, 'hmpr', "innerfire", ud_t[i], 0.0)
    call UD_Caster(good, 'oshm', "bloodlust", ud_t[i], 0.785)
    call UD_Caster(good, 'unec', "unholyfrenzy", ud_t[i], 1.571)
    call UD_Caster(good, 'edoc', "rejuvination", ud_t[i], 2.356)
    call UD_Caster(bad, 'hsor', "slow", ud_t[i], 3.142)
    call UD_Caster(bad, 'uban', "curse", ud_t[i], 3.927)
    call UD_Caster(bad, 'unec', "cripple", ud_t[i], 4.712)
    call UD_Caster(bad, 'edot', "faeriefire", ud_t[i], 5.498)
    if dt != 0 then
        set ud_d[i] = CreateUnit(Player(0), dt, x - 250.0, y - 200.0, 0.0)
        call SetUnitAcquireRange(ud_d[i], 0.0)
        call BlzSetUnitMaxMana(ud_d[i], 1000)
        call SetUnitState(ud_d[i], UNIT_STATE_MANA, 1000.0)
    endif
endfunction

function UD_Buffs takes unit u returns string
    local string s = ""
    local integer b = 0
    loop
        exitwhen b >= 8
        set s = s + I2S(GetUnitAbilityLevel(u, ud_bid[b]))
        set b = b + 1
    endloop
    return s
endfunction

function UD_Report takes string when returns nothing
    local integer i = 0
    loop
        exitwhen i >= ud_n
        call Preload("PROBE " + ud_name[i] + " " + when + " target=" + UD_Buffs(ud_t[i]) + " taker=" + UD_Buffs(ud_k[i]) + " summon=" + I2S(R2I(GetWidgetLife(ud_s[i]) + 0.5)))
        set i = i + 1
    endloop
endfunction

function UD_Dispel takes nothing returns nothing
    local integer i = 0
    local boolean ok
    loop
        exitwhen i >= ud_n
        if ud_d[i] != null then
            if ud_ord[i] == "dispel" or ud_ord[i] == "devourmagic" or ud_ord[i] == "disenchant" then
                set ok = IssuePointOrder(ud_d[i], ud_ord[i], GetUnitX(ud_t[i]), GetUnitY(ud_t[i]))
            else
                set ok = IssueTargetOrder(ud_d[i], ud_ord[i], ud_t[i])
            endif
            if ok then
                call Preload("PROBE " + ud_name[i] + " order ok")
            else
                call Preload("PROBE " + ud_name[i] + " order refused")
            endif
        endif
        set i = i + 1
    endloop
endfunction

function UD_Quiet takes unit u returns nothing
    call IssueImmediateOrder(u, "healoff")
    call IssueImmediateOrder(u, "innerfireoff")
    call IssueImmediateOrder(u, "slowoff")
    call IssueImmediateOrder(u, "curseoff")
    call IssueImmediateOrder(u, "autodispeloff")
    call IssueImmediateOrder(u, "spellstealoff")
    call IssueImmediateOrder(u, "bloodlustoff")
endfunction

function UD_Attacked takes nothing returns nothing
    if GetTriggerUnit() == ud_s[4] or GetAttacker() == ud_cast[38] then
        call Preload("PROBE devour swing " + GetUnitName(GetAttacker()) + " -> " + GetUnitName(GetTriggerUnit()) + " t=" + I2S(ud_tick))
    endif
endfunction

function UD_Tick takes nothing returns nothing
    local integer i = 0
    set ud_tick = ud_tick + 1
    if ud_tick <= 55 and ModuloInteger(ud_tick, 5) == 0 then
        call Preload("PROBE devour t=" + I2S(ud_tick) + " summon=" + I2S(R2I(GetWidgetLife(ud_s[4])+0.5)) + " order=" + I2S(GetUnitCurrentOrder(ud_s[4])) + " priest=" + I2S(GetUnitCurrentOrder(ud_cast[32])) + " necro=" + I2S(GetUnitCurrentOrder(ud_cast[38])))
    endif
    if ud_tick == 2 then
        loop
            exitwhen i >= ud_nc
            call UD_Quiet(ud_cast[i])
            set i = i + 1
        endloop
        set i = 0
        loop
            exitwhen i >= ud_n
            if ud_d[i] != null then
                call UD_Quiet(ud_d[i])
            endif
            set i = i + 1
        endloop
    elseif ud_tick == 10 then
        loop
            exitwhen i >= ud_nc
            if not IssueTargetOrder(ud_cast[i], ud_cord[i], ud_t[ud_kind[i]]) then
                call Preload("PROBE " + ud_name[ud_kind[i]] + " buff order refused " + ud_cord[i])
            endif
            set i = i + 1
        endloop
    elseif ud_tick == 55 then
        call UD_Report("t5.5")
    elseif ud_tick == 60 then
        call UD_Dispel()
    elseif ud_tick == 80 then
        call UD_Report("t8")
    elseif ud_tick == 120 then
        call UD_Report("t12")
        call Preload("PROBE done S end")
        call PreloadGenEnd("unit-dispel.txt")
        call PauseTimer(GetExpiredTimer())
    endif
endfunction

function UD_Effect takes nothing returns nothing
    local integer i = 0
    loop
        exitwhen i >= ud_n
        if GetTriggerUnit() == ud_d[i] then
            call Preload("PROBE " + ud_name[i] + " effect " + GetObjectName(GetSpellAbilityId()) + " t=" + I2S(ud_tick))
        endif
        set i = i + 1
    endloop
endfunction

function UD_Remove takes nothing returns nothing
    call RemoveUnit(GetEnumUnit())
endfunction

function Probe_Start takes nothing returns nothing
    local trigger t = CreateTrigger()
    local integer p = 0
    local group g = CreateGroup()
    call GroupEnumUnitsOfPlayer(g, Player(PLAYER_NEUTRAL_AGGRESSIVE), null)
    call ForGroup(g, function UD_Remove)
    call DestroyGroup(g)
    set g = null
    call PreloadGenClear()
    call PreloadGenStart()
    call SetFloatGameState(GAME_STATE_TIME_OF_DAY, 12.0)
    call SetTimeOfDayScale(0.0)
    loop
        exitwhen p > 1
        call SetPlayerTechResearched(Player(p), 'Rhpt', 2)
        call SetPlayerTechResearched(Player(p), 'Rhst', 2)
        call SetPlayerTechResearched(Player(p), 'Rost', 2)
        call SetPlayerTechResearched(Player(p), 'Rowt', 2)
        call SetPlayerTechResearched(Player(p), 'Rune', 2)
        call SetPlayerTechResearched(Player(p), 'Ruba', 2)
        call SetPlayerTechResearched(Player(p), 'Redt', 2)
        call SetPlayerTechResearched(Player(p), 'Resi', 1)
        call SetPlayerTechResearched(Player(p), 'Redc', 2)
        set p = p + 1
    endloop
    set ud_bid[0] = 'Binf'
    set ud_bid[1] = 'Bblo'
    set ud_bid[2] = 'BUhf'
    set ud_bid[3] = 'Brej'
    set ud_bid[4] = 'Bslo'
    set ud_bid[5] = 'Bcrs'
    set ud_bid[6] = 'Bcri'
    set ud_bid[7] = 'Bfae'
    call UD_Add("control", 0, "", false)
    call UD_Add("dispel", 'hmpr', "dispel", false)
    call UD_Add("purge", 'oshm', "purge", false)
    call UD_Add("abolish", 'edry', "autodispel", false)
    call UD_Add("devour", 'ubsp', "devourmagic", false)
    call UD_Add("disenchant", 'ospw', "disenchant", false)
    call UD_Add("spellsteal", 'hspt', "spellsteal", false)
    call UD_Add("purge-friend", 'oshm', "purge", true)
    call UD_Add("abolish-friend", 'edry', "autodispel", true)
    call UD_Add("spellsteal-friend", 'hspt', "spellsteal", true)
    call TriggerRegisterPlayerUnitEvent(t, Player(0), EVENT_PLAYER_UNIT_SPELL_EFFECT, null)
    call TriggerAddAction(t, function UD_Effect)
    set t = CreateTrigger()
    call TriggerRegisterPlayerUnitEvent(t, Player(1), EVENT_PLAYER_UNIT_ATTACKED, null)
    call TriggerAddAction(t, function UD_Attacked)
    call TimerStart(CreateTimer(), 0.1, true, function UD_Tick)
endfunction
