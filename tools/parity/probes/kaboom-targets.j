//===========================================================================
// PROBE (issue #2915): which targets the Kaboom! order takes and whom the blast hurts. Every case has its own Goblin
// Sapper (or Clockwerk Goblin) of Player 0, the target 60 east of it and an own Footman 60 west. The order goes out at
// 1.0 s; the lives are read 1.5 s later.
//===========================================================================
globals
    unit array bomb
    unit array aim
    destructable array wood
    item array thing
    unit array near
    string array what
    boolean array took
    integer array kind
    integer count = 0
    integer next = 0
    real clock = 0.0
endglobals

function Place takes integer id, player p, real x, real y returns unit
    local unit u = CreateUnit(p, id, x, y, 270.0)
    call SetUnitX(u, x)
    call SetUnitY(u, y)
    call UnitRemoveAbility(u, 'Aatk')
    return u
endfunction

function X takes nothing returns real
    return -2100.0 + 700.0 * I2R(next - (next / 7) * 7)
endfunction

function Y takes nothing returns real
    return 1800.0 - 700.0 * I2R(next / 7)
endfunction

// kind: 0 a unit, 1 a destructable, 2 an item, 3 itself, 4 a point, 5 no target, 6 a unit beside it and its autocast on
function Case takes string name, integer bomber, integer k returns nothing
    set what[next] = name
    set kind[next] = k
    set bomb[next] = Place(bomber, Player(0), X(), Y())
    set near[next] = Place('hfoo', Player(0), X() - 60.0, Y())
    set next = next + 1
    set count = next
endfunction

function UnitCase takes string name, integer bomber, integer id, player p, real gap returns unit
    set aim[next] = Place(id, p, X() + gap, Y())
    call Case(name, bomber, 0)
    return aim[next - 1]
endfunction

function AutoCase takes string name, integer bomber, integer id, player p returns nothing
    set aim[next] = Place(id, p, X() + 60.0, Y())
    call Case(name, bomber, 6)
endfunction

function TreeCase takes string name, integer bomber, integer id returns nothing
    set wood[next] = CreateDestructable(id, X() + 64.0, Y(), 270.0, 1.0, 0)
    call Case(name, bomber, 1)
endfunction

function B2I takes boolean b returns string
    if b then
        return "1"
    endif
    return "0"
endfunction

function Order takes nothing returns nothing
    local integer i = 0
    loop
        exitwhen i >= count
        if kind[i] == 0 then
            set took[i] = IssueTargetOrder(bomb[i], "selfdestruct", aim[i])
        elseif kind[i] == 1 then
            set took[i] = IssueTargetOrder(bomb[i], "selfdestruct", wood[i])
        elseif kind[i] == 2 then
            set took[i] = IssueTargetOrder(bomb[i], "selfdestruct", thing[i])
        elseif kind[i] == 3 then
            set took[i] = IssueTargetOrder(bomb[i], "selfdestruct", bomb[i])
        elseif kind[i] == 4 then
            set took[i] = IssuePointOrder(bomb[i], "selfdestruct", GetUnitX(bomb[i]) + 60.0, GetUnitY(bomb[i]))
        elseif kind[i] == 6 then
            set took[i] = IssueImmediateOrder(bomb[i], "selfdestructon")
        else
            set took[i] = IssueImmediateOrder(bomb[i], "selfdestruct")
        endif
        call Preload("PR order " + what[i] + " took " + B2I(took[i]) + " current " + I2S(GetUnitCurrentOrder(bomb[i])))
        set i = i + 1
    endloop
endfunction

function Report takes nothing returns nothing
    local integer i = 0
    local string s
    loop
        exitwhen i >= count
        set s = "PR end " + what[i] + " dead " + B2I(GetWidgetLife(bomb[i]) < 0.5)
        if kind[i] == 0 or kind[i] == 6 then
            set s = s + " target " + R2S(GetWidgetLife(aim[i]))
        elseif kind[i] == 1 then
            set s = s + " target " + R2S(GetWidgetLife(wood[i]))
        elseif kind[i] == 2 then
            set s = s + " target " + R2S(GetWidgetLife(thing[i]))
        endif
        call Preload(s + " own " + R2S(GetWidgetLife(near[i])) + " order " + I2S(GetUnitCurrentOrder(bomb[i])))
        set i = i + 1
    endloop
    call PreloadGenEnd("kaboom-targets.txt")
endfunction

// Storm Bolt has the same `enemy,neutral` sides: does it take a player who is passive only, and a full ally?
function Bolt takes string name, player p, real x returns nothing
    local unit king = Place('Hmkg', Player(0), x, 2700.0)
    local unit prey = Place('ogru', p, x + 200.0, 2700.0)
    call SelectHeroSkill(king, 'AHtb')
    call Preload("PR bolt " + name + " took " + B2I(IssueTargetOrder(king, "thunderbolt", prey)))
endfunction

function Tick takes nothing returns nothing
    set clock = clock + 0.5
    if clock == 1.0 then
        call Bolt("passive ally", Player(2), -2000.0)
        call Bolt("full ally", Player(3), -1000.0)
        call Bolt("enemy", Player(1), 0.0)
        call Order()
    elseif clock == 2.5 then
        call Report()
        call PauseTimer(GetExpiredTimer())
    endif
endfunction

function main takes nothing returns nothing
    local unit u
    call InitBlizzard()
    call PreloadGenClear()
    call PreloadGenStart()
    call FogEnable(false)
    call FogMaskEnable(false)
    call SetPlayerAlliance(Player(0), Player(2), ALLIANCE_PASSIVE, true)
    call SetPlayerAlliance(Player(2), Player(0), ALLIANCE_PASSIVE, true)
    call SetPlayerAlliance(Player(0), Player(1), ALLIANCE_PASSIVE, false)
    call SetPlayerAlliance(Player(1), Player(0), ALLIANCE_PASSIVE, false)
    call SetPlayerAllianceStateBJ(Player(0), Player(3), bj_ALLIANCE_ALLIED)
    call SetPlayerAllianceStateBJ(Player(3), Player(0), bj_ALLIANCE_ALLIED)
    call Preload("PR player 2 ally " + B2I(IsPlayerAlly(Player(2), Player(0))) + " player 1 enemy " + B2I(IsPlayerEnemy(Player(1), Player(0))))
    call UnitCase("own Grunt", 'ngsp', 'ogru', Player(0), 60.0)
    call UnitCase("allied Grunt", 'ngsp', 'ogru', Player(2), 60.0)
    call UnitCase("passive Grunt", 'ngsp', 'ogru', Player(PLAYER_NEUTRAL_PASSIVE), 60.0)
    call UnitCase("enemy Grunt", 'ngsp', 'ogru', Player(1), 60.0)
    set u = UnitCase("invulnerable Grunt", 'ngsp', 'ogru', Player(1), 60.0)
    call SetUnitInvulnerable(u, true)
    call UnitCase("enemy Gryphon", 'ngsp', 'hgry', Player(1), 60.0)
    call UnitCase("enemy Ward", 'ngsp', 'ohwd', Player(1), 60.0)
    call UnitCase("enemy Spell Breaker", 'ngsp', 'hspt', Player(1), 60.0)
    call UnitCase("own Farm", 'ngsp', 'hhou', Player(0), 120.0)
    call UnitCase("enemy Farm", 'ngsp', 'hhou', Player(1), 120.0)
    set u = UnitCase("dead Grunt", 'ngsp', 'ogru', Player(1), 60.0)
    call KillUnit(u)
    call UnitCase("enemy Hero", 'ngsp', 'Hpal', Player(1), 60.0)
    call AutoCase("autocast own Grunt", 'ngsp', 'ogru', Player(0))
    call AutoCase("autocast allied Grunt", 'ngsp', 'ogru', Player(2))
    call AutoCase("autocast passive Grunt", 'ngsp', 'ogru', Player(PLAYER_NEUTRAL_PASSIVE))
    call AutoCase("autocast enemy Grunt", 'ngsp', 'ogru', Player(1))
    call AutoCase("autocast enemy Gryphon", 'ngsp', 'hgry', Player(1))
    call AutoCase("autocast enemy Farm", 'ngsp', 'hhou', Player(1))
    call AutoCase("Clockwerk autocast enemy Grunt", 'ncgb', 'ogru', Player(1))
    call TreeCase("tree", 'ngsp', 'LTlt')
    call TreeCase("crates", 'ngsp', 'LTcr')
    call TreeCase("wall", 'ngsp', 'LTg1')
    set thing[next] = CreateItem('ratc', X() + 60.0, Y())
    call Case("item", 'ngsp', 2)
    call Case("itself", 'ngsp', 3)
    call Case("point", 'ngsp', 4)
    call Case("no target", 'ngsp', 5)
    call UnitCase("far own Grunt", 'ngsp', 'ogru', Player(0), 250.0)
    call UnitCase("Clockwerk own Grunt", 'ncgb', 'ogru', Player(0), 60.0)
    call UnitCase("Clockwerk allied Grunt", 'ncgb', 'ogru', Player(2), 60.0)
    call UnitCase("Clockwerk passive Grunt", 'ncgb', 'ogru', Player(PLAYER_NEUTRAL_PASSIVE), 60.0)
    call UnitCase("Clockwerk enemy Grunt", 'ncgb', 'ogru', Player(1), 60.0)
    call UnitCase("Clockwerk own Farm", 'ncgb', 'hhou', Player(0), 120.0)
    call TreeCase("Clockwerk tree", 'ncgb', 'LTlt')
    call TreeCase("Clockwerk crates", 'ncgb', 'LTcr')
    call UnitCase("Clockwerk full ally Grunt", 'ncgb', 'ogru', Player(3), 60.0)
    call UnitCase("Clockwerk enemy Gryphon", 'ncgb', 'hgry', Player(1), 60.0)
    call UnitCase("Clockwerk enemy Ward", 'ncgb', 'ohwd', Player(1), 60.0)
    set u = UnitCase("Clockwerk dead Grunt", 'ncgb', 'ogru', Player(1), 60.0)
    call KillUnit(u)
    set thing[next] = CreateItem('ratc', X() + 60.0, Y())
    call Case("Clockwerk item", 'ncgb', 2)
    call Case("Clockwerk itself", 'ncgb', 3)
    call Case("Clockwerk point", 'ncgb', 4)
    call TimerStart(CreateTimer(), 0.5, true, function Tick)
endfunction

function config takes nothing returns nothing
    call SetPlayers(4)
    call SetTeams(4)
    call SetGamePlacement(MAP_PLACEMENT_TEAMS_TOGETHER)
    call DefineStartLocation(0, 0.0, 0.0)
    call DefineStartLocation(1, 0.0, 0.0)
    call DefineStartLocation(2, 0.0, 0.0)
    call DefineStartLocation(3, 0.0, 0.0)
    call SetPlayerStartLocation(Player(0), 0)
    call SetPlayerColor(Player(0), ConvertPlayerColor(0))
    call SetPlayerRacePreference(Player(0), RACE_PREF_HUMAN)
    call SetPlayerRaceSelectable(Player(0), true)
    call SetPlayerController(Player(0), MAP_CONTROL_USER)
    call SetPlayerTeam(Player(0), 0)
    call SetPlayerSlotAvailable(Player(0), MAP_CONTROL_USER)
    call SetPlayerStartLocation(Player(1), 1)
    call SetPlayerColor(Player(1), ConvertPlayerColor(1))
    call SetPlayerRacePreference(Player(1), RACE_PREF_ORC)
    call SetPlayerController(Player(1), MAP_CONTROL_COMPUTER)
    call SetPlayerTeam(Player(1), 1)
    call SetPlayerStartLocation(Player(2), 2)
    call SetPlayerColor(Player(2), ConvertPlayerColor(2))
    call SetPlayerRacePreference(Player(2), RACE_PREF_ORC)
    call SetPlayerController(Player(2), MAP_CONTROL_COMPUTER)
    call SetPlayerTeam(Player(2), 2)
    call SetPlayerStartLocation(Player(3), 3)
    call SetPlayerColor(Player(3), ConvertPlayerColor(3))
    call SetPlayerRacePreference(Player(3), RACE_PREF_ORC)
    call SetPlayerController(Player(3), MAP_CONTROL_COMPUTER)
    call SetPlayerTeam(Player(3), 3)
    call InitGenericPlayerSlots()
endfunction
