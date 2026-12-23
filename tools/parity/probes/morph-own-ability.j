// PROBE (#3267, #3077): whether the morph's own ability outlives the morph when a script gave it to the unit and did not
// make it permanent. A Footman with Phoenix Morphing (Aphx) dies twice, once as it was given and once made permanent. An
// Alchemist gets Chemical Rage (ANcr), a Demon Hunter Metamorphosis (AEme), a Tinker Robo-Goblin (ANrg), a statue its own
// Destroyer Form (Aave) taken and given again. Rows: the unit's type, the level of that ability, its order and its life, when
// any of them but the life changes; and what the orders back answer.
// Run: tools/oww.py parity morph-own-ability --ensure --timeout 300
//
// globals
//     unit array moa_u
//     integer array moa_abil
//     string array moa_was
//     integer moa_n = 0
//     integer moa_beat = 0
//     timer moa_t = null
// endglobals

function MOA_Clear takes nothing returns nothing
    call RemoveUnit(GetEnumUnit())
endfunction

function MOA_B takes boolean b returns string
    if b then
        return "true"
    endif
    return "false"
endfunction

function MOA_End takes nothing returns nothing
    call Preload("PROBE done S end")
    call PreloadGenEnd("morph-own-ability.txt")
endfunction

function MOA_Key takes integer i returns string
    return UnitId2String(GetUnitTypeId(moa_u[i])) + " level " + I2S(GetUnitAbilityLevel(moa_u[i], moa_abil[i])) + " ord " + I2S(GetUnitCurrentOrder(moa_u[i]))
endfunction

function MOA_Look takes nothing returns nothing
    local integer i = 0
    local string s
    loop
        exitwhen i == moa_n
        set s = MOA_Key(i)
        if s != moa_was[i] then
            set moa_was[i] = s
            call Preload("PROBE " + R2SW(I2R(moa_beat) * 0.1, 0, 1) + " " + I2S(i) + " " + s + " life " + I2S(R2I(GetWidgetLife(moa_u[i]) + 0.5)))
        endif
        set i = i + 1
    endloop
endfunction

function MOA_Make takes integer id, integer spell, boolean keep, real x, real y returns nothing
    set moa_u[moa_n] = CreateUnit(Player(0), id, x, y, 270.0)
    set moa_abil[moa_n] = spell
    call SetUnitState(moa_u[moa_n], UNIT_STATE_MANA, 1000.0)
    if GetUnitAbilityLevel(moa_u[moa_n], spell) > 0 then
        call UnitRemoveAbility(moa_u[moa_n], spell)
    endif
    call Preload("PROBE gift " + I2S(moa_n) + " " + MOA_B(UnitAddAbility(moa_u[moa_n], spell)) + " " + MOA_B(keep and UnitMakeAbilityPermanent(moa_u[moa_n], true, spell)))
    set moa_n = moa_n + 1
endfunction

function MOA_Beat takes nothing returns nothing
    if moa_beat == 10 then
        call KillUnit(moa_u[0])
        call KillUnit(moa_u[1])
        call Preload("PROBE chemicalrage " + MOA_B(IssueImmediateOrder(moa_u[2], "chemicalrage")))
        call Preload("PROBE metamorphosis " + MOA_B(IssueImmediateOrder(moa_u[3], "metamorphosis")))
        call Preload("PROBE robogoblin " + MOA_B(IssueImmediateOrder(moa_u[4], "robogoblin")))
        call Preload("PROBE avengerform " + MOA_B(IssueImmediateOrder(moa_u[5], "avengerform")))
        call Preload("PROBE bearform " + MOA_B(IssueImmediateOrder(moa_u[6], "bearform")))
    elseif moa_beat == 60 then
        call Preload("PROBE unrobogoblin " + MOA_B(IssueImmediateOrder(moa_u[4], "unrobogoblin")))
        call Preload("PROBE unbearform " + MOA_B(IssueImmediateOrder(moa_u[6], "unbearform")))
    elseif moa_beat == 140 then
        call KillUnit(moa_u[0])
        call KillUnit(moa_u[1])
    endif
    call MOA_Look()
    set moa_beat = moa_beat + 1
    if moa_beat > 270 then
        call MOA_End()
        call PauseTimer(moa_t)
    endif
endfunction

function MOA_Run takes nothing returns nothing
    set moa_t = CreateTimer()
    call SetTimeOfDay(12.0)
    call SuspendTimeOfDay(true)
    call SetPlayerTechResearched(Player(0), 'Redc', 2)
    call SetPlayerState(Player(0), PLAYER_STATE_RESOURCE_GOLD, 5000)
    call SetPlayerState(Player(0), PLAYER_STATE_RESOURCE_LUMBER, 5000)
    call SetPlayerState(Player(0), PLAYER_STATE_RESOURCE_FOOD_CAP, 300)
    call MOA_Make('hfoo', 'Aphx', false, 4736.0, 3008.0)
    call MOA_Make('hfoo', 'Aphx', true, 4736.0, 2700.0)
    call MOA_Make('Nalc', 'ANcr', false, 2240.0, 3008.0)
    call MOA_Make('Edem', 'AEme', false, -256.0, 3008.0)
    call MOA_Make('Ntin', 'ANrg', false, -2752.0, 3008.0)
    call MOA_Make('uobs', 'Aave', false, 4736.0, -1500.0)
    call MOA_Make('edoc', 'Abrf', false, 2240.0, -1500.0)
    call TimerStart(moa_t, 0.1, true, function MOA_Beat)
endfunction

function Probe_Start takes nothing returns nothing
    local group g = CreateGroup()
    local trigger t = CreateTrigger()
    call GroupEnumUnitsInRect(g, bj_mapInitialPlayableArea, null)
    call ForGroup(g, function MOA_Clear)
    call DestroyGroup(g)
    call PreloadGenClear()
    call PreloadGenStart()
    call TriggerRegisterTimerEvent(t, 0.5, false)
    call TriggerAddAction(t, function MOA_Run)
endfunction
