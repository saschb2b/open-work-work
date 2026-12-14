//===========================================================================
// PROBE: mana regeneration of the caster units, with and without their training upgrades, and in their other forms.
// Player 0 has every caster upgrade at its top level, player 2 none. Every unit starts with 0 mana at 0.5 s (morphs
// are ordered at 0.2 s and done by then); its mana and max mana are logged at 0.5 s and at 20.5 s. Also logged: what
// BlzGetUnitAttackCooldown and BlzGetUnitBaseDamage answer for weapon index 0 and 1 of a Footman, and the Bloodlust
// level a Footman reports right after it is killed under Bloodlust. The map's creeps are removed.
// `python3 tools/oww.py parity tools/parity/probes/unit-mana-regen.j --record` splices it into (4)LostTemple.w3m.
//
// globals
//     unit array ur_u
//     string array ur_name
//     string array ur_ord
//     integer ur_n = 0
//     integer ur_tick = 0
//     unit ur_foot = null
//     unit ur_shaman = null
// endglobals
//===========================================================================
function UR_Add takes string name, integer p, integer ut, string ord returns nothing
    local integer i = ur_n
    set ur_u[i] = CreateUnit(Player(p), ut, -3000.0 + I2R(ModuloInteger(i, 8)) * 700.0, -2000.0 + I2R(i / 8) * 700.0, 0.0)
    call SetUnitAcquireRange(ur_u[i], 0.0)
    set ur_name[i] = name
    set ur_ord[i] = ord
    set ur_n = ur_n + 1
endfunction

function UR_Log takes string when returns nothing
    local integer i = 0
    loop
        exitwhen i >= ur_n
        call Preload("PROBE " + ur_name[i] + " " + when + " " + GetObjectName(GetUnitTypeId(ur_u[i])) + " mana=" + R2SW(GetUnitState(ur_u[i], UNIT_STATE_MANA), 1, 1) + "/" + I2S(BlzGetUnitMaxMana(ur_u[i])))
        set i = i + 1
    endloop
endfunction

function UR_Tick takes nothing returns nothing
    local integer i = 0
    set ur_tick = ur_tick + 1
    if ur_tick == 2 then
        loop
            exitwhen i >= ur_n
            if ur_ord[i] != "" then
                call IssueImmediateOrder(ur_u[i], ur_ord[i])
            endif
            set i = i + 1
        endloop
        call IssueTargetOrder(ur_shaman, "bloodlust", ur_foot)
    elseif ur_tick == 5 then
        loop
            exitwhen i >= ur_n
            call SetUnitState(ur_u[i], UNIT_STATE_MANA, 0.0)
            set i = i + 1
        endloop
        call UR_Log("t0")
    elseif ur_tick == 40 then
        call Preload("PROBE foot alive Bblo=" + I2S(GetUnitAbilityLevel(ur_foot, 'Bblo')))
        call KillUnit(ur_foot)
        call Preload("PROBE foot killed Bblo=" + I2S(GetUnitAbilityLevel(ur_foot, 'Bblo')))
    elseif ur_tick == 50 then
        call Preload("PROBE foot dead1s Bblo=" + I2S(GetUnitAbilityLevel(ur_foot, 'Bblo')))
    elseif ur_tick == 205 then
        call UR_Log("t20")
        call Preload("PROBE done S end")
        call PreloadGenEnd("unit-mana-regen.txt")
        call PauseTimer(GetExpiredTimer())
    endif
endfunction

function UR_Remove takes nothing returns nothing
    call RemoveUnit(GetEnumUnit())
endfunction

function Probe_Start takes nothing returns nothing
    local group g = CreateGroup()
    local unit f
    call GroupEnumUnitsOfPlayer(g, Player(PLAYER_NEUTRAL_AGGRESSIVE), null)
    call ForGroup(g, function UR_Remove)
    call DestroyGroup(g)
    set g = null
    call PreloadGenClear()
    call PreloadGenStart()
    call SetFloatGameState(GAME_STATE_TIME_OF_DAY, 12.0)
    call SetTimeOfDayScale(0.0)
    call SetPlayerTechResearched(Player(0), 'Rhpt', 2)
    call SetPlayerTechResearched(Player(0), 'Rhst', 2)
    call SetPlayerTechResearched(Player(0), 'Rost', 2)
    call SetPlayerTechResearched(Player(0), 'Rowd', 2)
    call SetPlayerTechResearched(Player(0), 'Rowt', 2)
    call SetPlayerTechResearched(Player(0), 'Rune', 2)
    call SetPlayerTechResearched(Player(0), 'Ruba', 2)
    call SetPlayerTechResearched(Player(0), 'Redc', 2)
    call SetPlayerTechResearched(Player(0), 'Redt', 2)
    call UR_Add("priest-up", 0, 'hmpr', "")
    call UR_Add("priest", 2, 'hmpr', "")
    call UR_Add("sorc-up", 0, 'hsor', "")
    call UR_Add("sorc", 2, 'hsor', "")
    call UR_Add("shaman-up", 0, 'oshm', "")
    call UR_Add("shaman", 2, 'oshm', "")
    call UR_Add("wdoc-up", 0, 'odoc', "")
    call UR_Add("wdoc", 2, 'odoc', "")
    call UR_Add("spw-up", 0, 'ospw', "")
    call UR_Add("spw", 2, 'ospw', "")
    call UR_Add("spw-eth-up", 0, 'ospw', "uncorporealform")
    call UR_Add("necro-up", 0, 'unec', "")
    call UR_Add("necro", 2, 'unec', "")
    call UR_Add("banshee-up", 0, 'uban', "")
    call UR_Add("banshee", 2, 'uban', "")
    call UR_Add("statue", 0, 'uobs', "")
    call UR_Add("claw-up", 0, 'edoc', "")
    call UR_Add("claw", 2, 'edoc', "")
    call UR_Add("claw-bear-up", 0, 'edoc', "bearform")
    call UR_Add("talon-up", 0, 'edot', "")
    call UR_Add("talon", 2, 'edot', "")
    call UR_Add("talon-crow-up", 0, 'edot', "ravenform")
    call UR_Add("talon-crow", 2, 'edot', "ravenform")
    call UR_Add("fdragon", 0, 'efdr', "")
    call UR_Add("breaker", 0, 'hspt', "")
    set f = CreateUnit(Player(0), 'hfoo', 2000.0, 2000.0, 0.0)
    call Preload("PROBE foot cool0=" + R2SW(BlzGetUnitAttackCooldown(f, 0), 1, 2) + " cool1=" + R2SW(BlzGetUnitAttackCooldown(f, 1), 1, 2) + " dmg0=" + I2S(BlzGetUnitBaseDamage(f, 0)) + " dmg1=" + I2S(BlzGetUnitBaseDamage(f, 1)) + " dice0=" + I2S(BlzGetUnitDiceSides(f, 0)) + " dice1=" + I2S(BlzGetUnitDiceSides(f, 1)))
    call RemoveUnit(f)
    set ur_foot = CreateUnit(Player(0), 'hfoo', 2500.0, 2000.0, 0.0)
    set ur_shaman = CreateUnit(Player(0), 'oshm', 2700.0, 2000.0, 180.0)
    call TimerStart(CreateTimer(), 0.1, true, function UR_Tick)
    set f = null
endfunction
