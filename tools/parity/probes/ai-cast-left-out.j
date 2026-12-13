//===========================================================================
// PROBE (issue #581): which spells 1.29.2's creep casters (Neutral Hostile, no AI script anywhere) use that the
// engine's cast policy leaves out. Eight scenes near the map's middle, 40 s each, every unit removed between them:
// ults (Blademaster Bladestorm, Beastmaster Stampede, Pit Lord Doom), naga_dh (Sea Witch Tornado and Mana Shield,
// Demon Hunter Metamorphosis and Immolation), friends (Sorceress, Spirit Walker, Necromancer, Shaman, Alchemist's
// Healing Spray, Shadow Hunter's Big Bad Voodoo beside four own Footmen at half life), corpses (Paladin's
// Resurrection, Death Knight's Animate Dead, Spirit Walker's Ancestral Spirit beside four dead own Footmen and two
// dead Tauren), toggles (Footmen with Defend, Gargoyles with Stone Form, Druids of the Claw with Bear Form, against
// Riflemen), steal (Spell Breakers against Footmen under a Priest's Inner Fire), cannibal (a Ghoul and an
// Abomination at 40% life beside three corpses, no enemy) and voodoo (a Shadow Hunter beside four own Footmen at a
// quarter of their life). Enemies are player 0's, with 1500 life so the fight lasts. Logs every Neutral Hostile spell
// effect and every order other than attack, move, smart and stop, with the caster's life.
// Splice into (2)PlunderIsle.w3m's war3map.j with these globals, call Probe_Start from main, write it back with
// `build/bin/maptool -script MAP -data War3.mpq -data War3x.mpq -j PROBE.j -save OUT.w3m` and play it in 1.29.2:
// Preloader writes each PROBE line to cast581.txt. The results (2026-12-13) are in
// docs/games/warcraft-3/ai-spell-casting.md, "Measured in 1.29.2".
//
// globals
//         timer probe_clock = null
//         string array probe_lines
//         integer probe_n = 0
//         string probe_file = "cast581.txt"
//         string probe_scene = "start"
//         integer probe_step = 0
//         real probe_x = 0.0
//         real probe_y = 0.0
//         group probe_units = CreateGroup()
// endglobals
//===========================================================================
function Probe_Flush takes nothing returns nothing
    local integer i = 0
    call PreloadGenClear()
    call PreloadGenStart()
    loop
        exitwhen i >= probe_n
        call Preload(probe_lines[i])
        set i = i + 1
    endloop
    call PreloadGenEnd(probe_file)
endfunction

function Probe_Log takes string s returns nothing
    if probe_n < 8000 then
        set probe_lines[probe_n] = "PROBE t=" + R2S(TimerGetElapsed(probe_clock)) + " scene=" + probe_scene + " " + s
        set probe_n = probe_n + 1
    endif
endfunction

function Probe_Alive takes nothing returns boolean
    return GetWidgetLife(GetFilterUnit()) > 0.405 and not IsUnitType(GetFilterUnit(), UNIT_TYPE_STRUCTURE)
endfunction

function Probe_Count takes real x, real y, player p returns integer
    local group g = CreateGroup()
    local integer n = 0
    local unit u
    call GroupEnumUnitsInRange(g, x, y, 400.0, Condition(function Probe_Alive))
    loop
        set u = FirstOfGroup(g)
        exitwhen u == null
        if GetOwningPlayer(u) == p then
            set n = n + 1
        endif
        call GroupRemoveUnit(g, u)
    endloop
    call DestroyGroup(g)
    return n
endfunction

function Probe_Life takes unit u returns string
    return I2S(R2I(100.0 * GetWidgetLife(u) / GetUnitState(u, UNIT_STATE_MAX_LIFE))) + "%"
endfunction

function Probe_Cast takes nothing returns nothing
    local unit c = GetTriggerUnit()
    local unit t = GetSpellTargetUnit()
    local string tn = "-"
    if t != null then
        set tn = GetUnitName(t) + "(" + GetPlayerName(GetOwningPlayer(t)) + "," + Probe_Life(t) + ")"
    endif
    call Probe_Log("cast " + GetUnitName(c) + " life=" + Probe_Life(c) + " spell=" + GetObjectName(GetSpellAbilityId()) + " target=" + tn + " own=" + I2S(Probe_Count(GetUnitX(c), GetUnitY(c), Player(PLAYER_NEUTRAL_AGGRESSIVE))) + " enemy=" + I2S(Probe_Count(GetUnitX(c), GetUnitY(c), Player(0))))
endfunction

function Probe_Order takes nothing returns nothing
    local string o = OrderId2String(GetIssuedOrderId())
    local unit c = GetTriggerUnit()
    if o == "attack" or o == "move" or o == "smart" or o == "stop" then
        return
    endif
    if o == null then
        set o = "#" + I2S(GetIssuedOrderId())
    endif
    call Probe_Log("order " + GetUnitName(c) + " life=" + Probe_Life(c) + " order=" + o)
endfunction

function Probe_Clear takes nothing returns nothing
    call RemoveUnit(GetEnumUnit())
endfunction

function Probe_Add takes player p, integer id, real x, real y, real life returns unit
    local unit u = CreateUnit(p, id, x, y, 0.0)
    if life > 1.0 then
        call BlzSetUnitMaxHP(u, R2I(life))
        call SetWidgetLife(u, life)
    elseif life > 0.0 then
        call SetWidgetLife(u, GetUnitState(u, UNIT_STATE_MAX_LIFE) * life)
    endif
    call SetUnitState(u, UNIT_STATE_MANA, GetUnitState(u, UNIT_STATE_MAX_MANA))
    call GroupAddUnit(probe_units, u)
    return u
endfunction

function Probe_Row takes player p, integer id, integer n, real x, real y, real life returns nothing
    local integer i = 0
    loop
        exitwhen i >= n
        call Probe_Add(p, id, x, y + 70.0 * I2R(i) - 35.0 * I2R(n - 1), life)
        set i = i + 1
    endloop
endfunction

function Probe_Corpses takes integer id, integer n, real x, real y returns nothing
    local integer i = 0
    loop
        exitwhen i >= n
        call KillUnit(Probe_Add(Player(PLAYER_NEUTRAL_AGGRESSIVE), id, x, y + 70.0 * I2R(i), 0.0))
        set i = i + 1
    endloop
endfunction

function Probe_Hero takes integer id, real x, real y, integer a, integer b returns unit
    local unit u = Probe_Add(Player(PLAYER_NEUTRAL_AGGRESSIVE), id, x, y, 0.0)
    call SetHeroLevel(u, 10, false)
    call SelectHeroSkill(u, a)
    if b != 0 then
        call SelectHeroSkill(u, b)
        call SelectHeroSkill(u, b)
        call SelectHeroSkill(u, b)
    endif
    call SetUnitState(u, UNIT_STATE_MANA, GetUnitState(u, UNIT_STATE_MAX_MANA))
    return u
endfunction

function Probe_NextScene takes nothing returns nothing
    local player n = Player(PLAYER_NEUTRAL_AGGRESSIVE)
    local real x = probe_x
    local real y = probe_y
    local unit u
    call ForGroup(probe_units, function Probe_Clear)
    call GroupClear(probe_units)
    set probe_step = probe_step + 1
    if probe_step == 1 then
        set probe_scene = "ults"
        call Probe_Hero('Obla', x - 350.0, y - 150.0, 'AOww', 0)
        call Probe_Hero('Nbst', x - 350.0, y, 'ANst', 0)
        call Probe_Hero('Nplh', x - 350.0, y + 150.0, 'ANdo', 0)
        call Probe_Row(Player(0), 'hfoo', 6, x, y, 1500.0)
    elseif probe_step == 2 then
        set probe_scene = "naga_dh"
        call Probe_Hero('Nngs', x - 350.0, y - 100.0, 'ANto', 'ANms')
        call Probe_Hero('Edem', x - 350.0, y + 100.0, 'AEme', 'AEim')
        call Probe_Row(Player(0), 'hfoo', 6, x, y, 1500.0)
    elseif probe_step == 3 then
        set probe_scene = "friends"
        call Probe_Add(n, 'hsor', x - 450.0, y - 250.0, 0.0)
        call Probe_Add(n, 'ospw', x - 450.0, y - 150.0, 0.0)
        call Probe_Add(n, 'unec', x - 450.0, y - 50.0, 0.0)
        call Probe_Add(n, 'oshm', x - 450.0, y + 50.0, 0.0)
        call Probe_Hero('Nalc', x - 450.0, y + 150.0, 'ANhs', 0)
        call Probe_Hero('Oshd', x - 450.0, y + 250.0, 'AOvd', 0)
        call Probe_Row(n, 'hfoo', 4, x - 150.0, y, 0.5)
        call Probe_Row(Player(0), 'hfoo', 6, x, y, 1500.0)
    elseif probe_step == 4 then
        set probe_scene = "corpses"
        call Probe_Corpses('hfoo', 4, x - 250.0, y - 100.0)
        call Probe_Corpses('otau', 2, x - 300.0, y + 200.0)
        call Probe_Hero('Hpal', x - 450.0, y - 150.0, 'AHre', 0)
        call Probe_Hero('Udea', x - 450.0, y, 'AUan', 0)
        call Probe_Add(n, 'ospw', x - 450.0, y + 150.0, 0.0)
        call Probe_Row(Player(0), 'hfoo', 4, x, y, 1500.0)
    elseif probe_step == 5 then
        set probe_scene = "toggles"
        call Probe_Row(n, 'hfoo', 2, x - 350.0, y - 200.0, 0.0)
        call Probe_Row(n, 'ugar', 2, x - 350.0, y, 0.0)
        call Probe_Row(n, 'edoc', 2, x - 350.0, y + 200.0, 0.0)
        call Probe_Row(Player(0), 'hrif', 4, x, y, 1500.0)
    elseif probe_step == 6 then
        set probe_scene = "steal"
        call Probe_Row(n, 'hspt', 2, x - 350.0, y, 0.0)
        call Probe_Row(Player(0), 'hfoo', 4, x, y, 1500.0)
        set u = Probe_Add(Player(0), 'hmpr', x + 250.0, y, 0.0)
        call IssueImmediateOrder(u, "innerfireon")
    elseif probe_step == 7 then
        set probe_scene = "cannibal"
        call Probe_Corpses('hfoo', 3, x - 100.0, y - 70.0)
        call Probe_Add(n, 'ugho', x - 200.0, y - 100.0, 0.4)
        call Probe_Add(n, 'uabo', x - 200.0, y + 100.0, 0.4)
    elseif probe_step == 8 then
        set probe_scene = "voodoo"
        call Probe_Hero('Oshd', x - 450.0, y, 'AOvd', 0)
        call Probe_Row(n, 'hfoo', 4, x - 150.0, y, 0.25)
        call Probe_Row(Player(0), 'hfoo', 6, x, y, 1500.0)
    else
        set probe_scene = "done"
        call Probe_Flush()
        return
    endif
    call Probe_Log("start x=" + I2S(R2I(x)) + " y=" + I2S(R2I(y)))
    call TimerStart(CreateTimer(), 40.0, false, function Probe_NextScene)
endfunction

function Probe_Event takes player p, playerunitevent e, code c returns nothing
    local trigger t = CreateTrigger()
    call TriggerRegisterPlayerUnitEvent(t, p, e, null)
    call TriggerAddAction(t, c)
endfunction

function Probe_Start takes nothing returns nothing
    local location s
    local player n = Player(PLAYER_NEUTRAL_AGGRESSIVE)
    set probe_clock = CreateTimer()
    call TimerStart(probe_clock, 100000.0, false, null)
    call MeleeStartingVisibility()
    call MeleeStartingHeroLimit()
    call MeleeGrantHeroItems()
    call MeleeStartingResources()
    call MeleeClearExcessUnits()
    call MeleeStartingUnits()
    call SetPlayerTechResearched(n, 'Rhst', 2)
    call SetPlayerTechResearched(n, 'Rowt', 2)
    call SetPlayerTechResearched(n, 'Rune', 2)
    call SetPlayerTechResearched(n, 'Rost', 2)
    call SetPlayerTechResearched(n, 'Redc', 2)
    call SetPlayerTechResearched(n, 'Rusf', 1)
    call SetPlayerTechResearched(n, 'Rhde', 1)
    call SetPlayerTechResearched(Player(0), 'Rhpt', 2)
    set s = GetStartLocationLoc(GetPlayerStartLocation(Player(PLAYER_NEUTRAL_AGGRESSIVE)))
    set probe_x = GetLocationX(s) * 0.7
    set probe_y = GetLocationY(s) * 0.7
    call Probe_Event(n, EVENT_PLAYER_UNIT_SPELL_EFFECT, function Probe_Cast)
    call Probe_Event(n, EVENT_PLAYER_UNIT_ISSUED_ORDER, function Probe_Order)
    call Probe_Event(n, EVENT_PLAYER_UNIT_ISSUED_TARGET_ORDER, function Probe_Order)
    call Probe_Event(n, EVENT_PLAYER_UNIT_ISSUED_POINT_ORDER, function Probe_Order)
    call TimerStart(CreateTimer(), 20.0, false, function Probe_NextScene)
    call TimerStart(CreateTimer(), 10.0, true, function Probe_Flush)
endfunction

