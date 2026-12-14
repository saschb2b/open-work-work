// Does 1.29.2 refuse an ability until the research its profile names (Requires) is done (#2224)? One ability per race
// whose link is only in Units\*AbilityFunc.txt, each checkDep with a gate-only research (no rlev effect):
//   flare     Mortar Team (hmtm), Flare (Afla) needs Rhfl; point order "flare"
//   ensnare   Raider (orai), Ensnare (Aens) needs Roen; target order "ensnare" on a Footman of player 1
//   stone     Gargoyle (ugar), Stone Form (Astn) needs Rusf; immediate order "stoneform"
//   faerie    Druid of the Talon in crow form (edtm), Faerie Fire (Afa2) needs Reec; target order "faeriefire"
// Each caster is ordered once before the research and once after SetPlayerTechResearched gives it, stopped between.
// Lines:
//   o <phase> <name> <issued> <order>   phase b before, a after; issued the Issue*Order result; order the caster's
//                                       current order id 0.2 s later (0 none)
// Splice into (4)LostTemple.w3m: python3 tools/oww.py parity tools/parity/probes/ability-requires.j
// globals
//     unit array arq_cast
//     unit array arq_foe
//     string array arq_name
//     boolean array arq_ok
//     string arq_phase = "b"
// endglobals

function ARQ_Order takes integer i returns boolean
    local unit c = arq_cast[i]
    if i == 0 then
        return IssuePointOrder(c, "flare", GetUnitX(c) + 300.0, GetUnitY(c))
    elseif i == 1 then
        return IssueTargetOrder(c, "ensnare", arq_foe[i])
    elseif i == 2 then
        return IssueImmediateOrder(c, "stoneform")
    endif
    return IssueTargetOrder(c, "faeriefire", arq_foe[i])
endfunction

function ARQ_Record takes nothing returns nothing
    local integer i = 0
    loop
        exitwhen i > 3
        call Preload("PROBE o " + arq_phase + " " + arq_name[i] + " " + I2S(IntegerTertiaryOp(arq_ok[i], 1, 0)) + " " + I2S(GetUnitCurrentOrder(arq_cast[i])))
        call IssueImmediateOrder(arq_cast[i], "stop")
        set i = i + 1
    endloop
endfunction

function ARQ_Issue takes nothing returns nothing
    local integer i = 0
    loop
        exitwhen i > 3
        set arq_ok[i] = ARQ_Order(i)
        set i = i + 1
    endloop
    call TimerStart(GetExpiredTimer(), 0.2, false, function ARQ_Record)
endfunction

function ARQ_End takes nothing returns nothing
    call Preload("PROBE done S end")
    call PreloadGenEnd("ability-requires.txt")
endfunction

function ARQ_After takes nothing returns nothing
    set arq_phase = "a"
    call SetPlayerTechResearched(Player(0), 'Rhfl', 1)
    call SetPlayerTechResearched(Player(0), 'Roen', 1)
    call SetPlayerTechResearched(Player(0), 'Rusf', 1)
    call SetPlayerTechResearched(Player(0), 'Reec', 1)
    call TimerStart(CreateTimer(), 0.5, false, function ARQ_Issue)
    call TimerStart(CreateTimer(), 2.0, false, function ARQ_End)
endfunction

// The caster `id` of player 0 at (x, y) with full mana, and a Footman of player 1 300 east of it.
function ARQ_Pair takes integer i, integer id, real x, real y, string name returns nothing
    set arq_cast[i] = CreateUnit(Player(0), id, x, y, 0.0)
    set arq_foe[i] = CreateUnit(Player(1), 'hfoo', x + 300.0, y, 180.0)
    call SetUnitState(arq_cast[i], UNIT_STATE_MANA, GetUnitState(arq_cast[i], UNIT_STATE_MAX_MANA))
    call PauseUnit(arq_foe[i], true)
    set arq_name[i] = name
endfunction

function ARQ_Go takes nothing returns nothing
    call ARQ_Pair(0, 'hmtm', -4400.0, -2500.0, "flare")
    call ARQ_Pair(1, 'orai', -3200.0, -2500.0, "ensnare")
    call ARQ_Pair(2, 'ugar', -2000.0, -2500.0, "stone")
    call ARQ_Pair(3, 'edtm', -800.0, -2500.0, "faerie")
    call TimerStart(CreateTimer(), 0.5, false, function ARQ_Issue)
    call TimerStart(CreateTimer(), 1.5, false, function ARQ_After)
endfunction

function Probe_Start takes nothing returns nothing
    local group g = CreateGroup()
    local unit u
    call GroupEnumUnitsInRect(g, GetWorldBounds(), null)
    loop
        set u = FirstOfGroup(g)
        exitwhen u == null
        call GroupRemoveUnit(g, u)
        call RemoveUnit(u)
    endloop
    call DestroyGroup(g)
    set u = null
    call PreloadGenClear()
    call PreloadGenStart()
    call FogEnable(false)
    call FogMaskEnable(false)
    call SetTimeOfDay(12.0)
    call SuspendTimeOfDay(true)
    call TimerStart(CreateTimer(), 1.0, false, function ARQ_Go)
endfunction
