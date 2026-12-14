// PROBE (issue #1462): which level the Blz ability getters and setters count from. Stock data tells the levels apart:
// Lava Spawn (ANlm) cools 32, 32, 32 and 35 at its four data levels, Earth Shock (AEsh) costs 75, 75, 75 and 65, and
// Storm Bolt (AHtb), Immolation (AEim) tooltips name their level. A Sorceress with Storm Bolt at rank 1 gets its
// cooldown set at levels 0 and 1, then casts it: the cooldown left says which level the setter wrote.
// BlzSetUnitAbilityManaCost is left out of the recorded rows; #1509 has 1.29.2's answer (1-based too), and
// t_unit_ability_mana_cost.c holds the engine to it.
// Rows: "PROBE <native> <args> = <answer>".
// Run: tools/oww.py parity tools/parity/probes/blz-ability-levels.j --record
// globals
//     unit bal_caster = null
//     unit bal_plain = null
//     unit bal_foe = null
//     real bal_mana = 0.0
// endglobals

function Bal_Real takes string name, integer level, real value returns nothing
    call Preload("PROBE " + name + " " + I2S(level) + " = " + R2S(value))
endfunction

function Bal_Int takes string name, integer level, integer value returns nothing
    call Preload("PROBE " + name + " " + I2S(level) + " = " + I2S(value))
endfunction

// The text's last 36 characters, where a tooltip names its level ("[Level 2]", "<AHtb,Dur2>").
function Bal_Text takes string name, integer level, string value returns nothing
    local integer n = StringLength(value)
    call Preload("PROBE " + name + " " + I2S(level) + " = " + SubString(value, IMaxBJ(0, n - 36), n))
endfunction

function Bal_Done takes nothing returns nothing
    call Bal_Real("cast-cooldown-left", 1, BlzGetUnitAbilityCooldownRemaining(bal_caster, 'AHtb'))
    call Bal_Int("cast-mana-spent", 1, R2I(bal_mana - GetUnitState(bal_caster, UNIT_STATE_MANA) + 0.5))
    call Preload("PROBE done S end")
    call PreloadGenEnd("blz-ability-levels.txt")
endfunction

function Bal_Cast takes nothing returns nothing
    set bal_mana = GetUnitState(bal_caster, UNIT_STATE_MANA)
    call Bal_Int("cast-ordered", 1, IntegerTertiaryOp(IssueTargetOrder(bal_caster, "thunderbolt", bal_foe), 1, 0))
    call TimerStart(CreateTimer(), 1.0, false, function Bal_Done)
endfunction

function Bal_Read takes nothing returns nothing
    local integer l = -1
    loop
        exitwhen l > 5
        call Bal_Real("BlzGetAbilityCooldown ANlm", l, BlzGetAbilityCooldown('ANlm', l))
        call Bal_Int("BlzGetAbilityManaCost AEsh", l, BlzGetAbilityManaCost('AEsh', l))
        call Bal_Real("BlzGetUnitAbilityCooldown ANlm", l, BlzGetUnitAbilityCooldown(bal_caster, 'ANlm', l))
        call Bal_Int("BlzGetUnitAbilityManaCost AEsh", l, BlzGetUnitAbilityManaCost(bal_caster, 'AEsh', l))
        call Bal_Text("BlzGetAbilityTooltip AHtb", l, BlzGetAbilityTooltip('AHtb', l))
        call Bal_Text("BlzGetAbilityExtendedTooltip AHtb", l, BlzGetAbilityExtendedTooltip('AHtb', l))
        call Bal_Text("BlzGetAbilityResearchTooltip AHtb", l, BlzGetAbilityResearchTooltip('AHtb', l))
        call Bal_Text("BlzGetAbilityResearchExtendedTooltip AHtb", l, BlzGetAbilityResearchExtendedTooltip('AHtb', l))
        call Bal_Text("BlzGetAbilityActivatedTooltip AEim", l, BlzGetAbilityActivatedTooltip('AEim', l))
        call Bal_Text("BlzGetAbilityActivatedExtendedTooltip AEim", l, BlzGetAbilityActivatedExtendedTooltip('AEim', l))
        set l = l + 1
    endloop
    call Bal_Real("BlzGetUnitAbilityCooldown-without ANlm", 1, BlzGetUnitAbilityCooldown(bal_plain, 'ANlm', 1))
    call Bal_Int("BlzGetUnitAbilityManaCost-without AEsh", 1, BlzGetUnitAbilityManaCost(bal_plain, 'AEsh', 1))
    call BlzSetUnitAbilityCooldown(bal_caster, 'AHtb', 0, 20.0)
    call BlzSetUnitAbilityCooldown(bal_caster, 'AHtb', 1, 30.0)
    set l = 0
    loop
        exitwhen l > 3
        call Bal_Real("set-then-BlzGetUnitAbilityCooldown AHtb", l, BlzGetUnitAbilityCooldown(bal_caster, 'AHtb', l))
        call Bal_Int("set-then-BlzGetUnitAbilityManaCost AHtb", l, BlzGetUnitAbilityManaCost(bal_caster, 'AHtb', l))
        call Bal_Real("set-then-BlzGetAbilityCooldown AHtb", l, BlzGetAbilityCooldown('AHtb', l))
        set l = l + 1
    endloop
    call TimerStart(CreateTimer(), 0.5, false, function Bal_Cast)
endfunction

function Probe_Start takes nothing returns nothing
    call PreloadGenClear()
    call PreloadGenStart()
    set bal_caster = CreateUnit(Player(0), 'hsor', -3700.0, -2880.0, 0.0)
    set bal_plain = CreateUnit(Player(0), 'hsor', -3700.0, -2680.0, 0.0)
    set bal_foe = CreateUnit(Player(PLAYER_NEUTRAL_AGGRESSIVE), 'hfoo', -3450.0, -2880.0, 180.0)
    call PauseUnit(bal_foe, true)
    call UnitAddAbility(bal_caster, 'AHtb')
    call UnitAddAbility(bal_caster, 'ANlm')
    call UnitAddAbility(bal_caster, 'AEsh')
    call SetUnitState(bal_caster, UNIT_STATE_MANA, GetUnitState(bal_caster, UNIT_STATE_MAX_MANA))
    call TimerStart(CreateTimer(), 1.0, false, function Bal_Read)
endfunction
