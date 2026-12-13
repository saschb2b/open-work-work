// Retail 1.29.2 probe (issue #573): whether a player's handicap scales hit points from items, upgrades, abilities and
// Hero strength, or only a unit type's own (docs/games/warcraft-3/game-difficulty.md, "Player handicap"). Splice into a
// copy of a melee map's war3map.j as tools/parity/route_probe.py splices routes.j: these globals before endglobals, the
// functions before main, and main calls Probe_Start() instead of InitCustomTriggers()/RunInitializationTriggers().
// Measured on (4)LostTemple.w3m; Open Work Work runs it with -tft, as retail plays every map with The Frozen Throne's
// data. Results: CustomMapData/handicap.txt, one line per unit and step,
//   PROBE <step> <player> <unit> max=<UNIT_STATE_MAX_LIFE> life=<UNIT_STATE_LIFE> handicap=<GetPlayerHandicap>
// Player 0 plays at 50%, player 1 at 100% (the control), player 2 at 100% until step "change" sets it to 50%, player 3
// at 75% (a Knight's 835 * 0.75 = 626.25 tells rounding from rounding up).
//
// globals
//     timer probe_clock = null
//     integer probe_step = 0
//     unit array probe_unit
//     string array probe_name
//     integer array probe_owner
//     integer probe_n = 0
// endglobals

function Probe_Log takes string step returns nothing
    local integer i = 0
    local unit u
    loop
        exitwhen i >= probe_n
        set u = probe_unit[i]
        call Preload("PROBE " + step + " p" + I2S(probe_owner[i]) + " " + probe_name[i] + " max=" + R2S(GetUnitState(u, UNIT_STATE_MAX_LIFE)) + " life=" + R2S(GetUnitState(u, UNIT_STATE_LIFE)) + " handicap=" + R2S(GetPlayerHandicap(Player(probe_owner[i]))))
        set i = i + 1
    endloop
    set u = null
endfunction

function Probe_Unit takes integer owner, integer id, string name returns unit
    local unit u = CreateUnit(Player(owner), id, -2400.0 + 160.0 * probe_n, -1700.0 + 250.0 * owner, 270.0)
    set probe_unit[probe_n] = u
    set probe_name[probe_n] = name
    set probe_owner[probe_n] = owner
    set probe_n = probe_n + 1
    return u
endfunction

// One player's set: a Paladin (Periapt of Vitality, +10 strength), a Knight (Animal War Training, +150), a Footman
// (the Periapt's own ability AIlf, +150), a Town Hall and an Arcane Vault (Improved Masonry, +10%: 150 and 48.5), a
// Mountain King (Avatar, +500).
function Probe_Spawn takes integer p returns nothing
    call Probe_Unit(p, 'Hpal', "paladin")
    call Probe_Unit(p, 'hkni', "knight")
    call Probe_Unit(p, 'hfoo', "footman")
    call Probe_Unit(p, 'htow', "townhall")
    call Probe_Unit(p, 'Hmkg', "mountainking")
    call Probe_Unit(p, 'hvlt', "vault")
endfunction

function Probe_Bonus takes integer p returns nothing
    local integer i = 0
    local unit u
    call SetPlayerTechResearched(Player(p), 'Rhan', 1)
    call SetPlayerTechResearched(Player(p), 'Rhac', 1)
    loop
        exitwhen i >= probe_n
        set u = probe_unit[i]
        if probe_owner[i] == p then
            if probe_name[i] == "paladin" then
                call UnitAddItemById(u, 'prvt')
                call SetHeroStr(u, GetHeroStr(u, false) + 10, true)
            elseif probe_name[i] == "footman" then
                call UnitAddAbility(u, 'AIlf')
            elseif probe_name[i] == "mountainking" then
                call SetHeroLevel(u, 6, false)
                call SelectHeroSkill(u, 'AHav')
                call IssueImmediateOrder(u, "avatar")
            endif
        endif
        set i = i + 1
    endloop
    set u = null
endfunction

function Probe_Step takes nothing returns nothing
    set probe_step = probe_step + 1
    if probe_step == 1 then
        call Probe_Log("base")
        call Probe_Bonus(0)
        call Probe_Bonus(1)
        call Probe_Bonus(2)
        call Probe_Bonus(3)
    elseif probe_step == 3 then
        call Probe_Log("bonus")
        call SetPlayerHandicap(Player(2), 0.5)
    elseif probe_step == 4 then
        call Probe_Log("change")
        call Preload("PROBE done S end")
        call PreloadGenEnd("handicap.txt")
        call PauseTimer(probe_clock)
    endif
endfunction

function Probe_Start takes nothing returns nothing
    local group g = CreateGroup()
    local unit u
    call GroupEnumUnitsInRect(g, GetWorldBounds(), null)
    loop
        set u = FirstOfGroup(g)
        exitwhen u == null
        call GroupRemoveUnit(g, u)
        if not IsUnitType(u, UNIT_TYPE_STRUCTURE) then
            call RemoveUnit(u)
        endif
    endloop
    call DestroyGroup(g)
    set u = null
    call PreloadGenClear()
    call PreloadGenStart()
    call SetPlayerHandicap(Player(0), 0.5)
    call SetPlayerHandicap(Player(1), 1.0)
    call SetPlayerHandicap(Player(2), 1.0)
    call SetPlayerHandicap(Player(3), 0.75)
    call Probe_Spawn(0)
    call Probe_Spawn(1)
    call Probe_Spawn(2)
    call Probe_Spawn(3)
    set probe_clock = CreateTimer()
    call TimerStart(probe_clock, 1.0, true, function Probe_Step)
endfunction
