//===========================================================================
// PROBE (JASS discovery): state getters and setters whose values a map reads back. Written in groups, each group in
// its own PreloadGenEnd file so a crash of either engine costs only the later groups (the pp wrapper reads every file).
//   g1 unit state: SetUnitState on life / mana / max life / max mana for a footman (no mana) and a Paladin, percent BJs,
//      GetUnitState on a dead unit, SetUnitState MAX_LIFE keeping or not the life ratio, UnitDamageTarget return values.
//   g2 player state: every PLAYER_STATE read before and after sets (gold below zero, huge, food cap above 300,
//      upkeep rates), names, races, controllers, teams, alliances, tech counts, handicap defaults.
//   g3 locations, rects and regions: Location / Rect natives with swapped or equal bounds, MoveRectTo, SetRect, regions
//      built from a rect and the points tested at the 32-unit cell edges, IsPointInRegion / IsLocationInRegion.
//   g4 terrain: GetLocationZ at a grid of points, cliff level, terrain type id, IsTerrainPathable for the pathing types,
//      GetPlayableMapRect and GetWorldBounds.
//   g5 risky: natives called with null, a removed unit, an out-of-range player, SetUnitX outside the map.
// Run: python3 tools/parity/probes/jass-multi.py tools/parity/probes/jass-state.j build/jass/jass-state
//
// globals
//     unit probe_foot = null
//     unit probe_hero = null
//     real probe_x = 0.0
// endglobals
//===========================================================================
function Probe_P takes string s returns nothing
    call Preload("PROBE " + s)
endfunction

function Probe_B takes boolean b returns string
    if b then
        return "T"
    endif
    return "F"
endfunction

function Probe_R3 takes real r returns string
    return R2SW(r, 1, 3)
endfunction

function Probe_N takes string s returns string
    if s == null then
        return "<null>"
    endif
    return "[" + s + "]"
endfunction

function Probe_U takes string tag, unit u returns nothing
    call Probe_P(tag + " life=" + Probe_R3(GetUnitState(u, UNIT_STATE_LIFE)) + "/" + Probe_R3(GetUnitState(u, UNIT_STATE_MAX_LIFE)) + " mana=" + Probe_R3(GetUnitState(u, UNIT_STATE_MANA)) + "/" + Probe_R3(GetUnitState(u, UNIT_STATE_MAX_MANA)) + " wlife=" + Probe_R3(GetWidgetLife(u)) + " dead=" + Probe_B(IsUnitType(u, UNIT_TYPE_DEAD)))
endfunction

// ---- g1: unit state ------------------------------------------------------
function Probe_UnitState takes nothing returns nothing
    local unit f = CreateUnit(Player(0), 'hfoo', 0.0, 0.0, 0.0)
    local unit h = CreateUnit(Player(0), 'Hpal', 200.0, 0.0, 0.0)
    local boolean r
    call Probe_P("unit begin")
    call Probe_U("foot initial", f)
    call Probe_U("hero initial", h)
    call SetUnitState(f, UNIT_STATE_MANA, 50.0)
    call Probe_U("foot mana 50", f)
    call SetUnitState(f, UNIT_STATE_MAX_MANA, 100.0)
    call Probe_U("foot maxmana 100", f)
    call SetUnitState(f, UNIT_STATE_MANA, 70.0)
    call Probe_U("foot mana 70 of 100", f)
    call SetUnitState(f, UNIT_STATE_MAX_MANA, 0.0)
    call Probe_U("foot maxmana 0", f)
    call SetUnitState(h, UNIT_STATE_MANA, 5000.0)
    call Probe_U("hero mana 5000", h)
    call SetUnitState(h, UNIT_STATE_MANA, -10.0)
    call Probe_U("hero mana -10", h)
    call SetUnitState(h, UNIT_STATE_MANA, 33.5)
    call SetUnitState(h, UNIT_STATE_MAX_MANA, 1000.0)
    call Probe_U("hero maxmana 1000 (mana 33.5 before)", h)
    call SetUnitState(h, UNIT_STATE_MAX_MANA, 100.0)
    call Probe_U("hero maxmana 100", h)
    call SetUnitState(f, UNIT_STATE_LIFE, 210.0)
    call SetUnitState(f, UNIT_STATE_MAX_LIFE, 840.0)
    call Probe_U("foot life 210 then max 840", f)
    call SetUnitState(f, UNIT_STATE_MAX_LIFE, 100.0)
    call Probe_U("foot max 100", f)
    call SetUnitState(f, UNIT_STATE_MAX_LIFE, 420.0)
    call Probe_U("foot max 420 again", f)
    call SetUnitState(f, UNIT_STATE_LIFE, 420.0)
    call SetUnitState(f, UNIT_STATE_MAX_LIFE, 0.0)
    call Probe_U("foot max 0", f)
    call SetUnitState(f, UNIT_STATE_MAX_LIFE, 420.0)
    call SetUnitState(f, UNIT_STATE_LIFE, 0.5)
    call Probe_U("foot life 0.5", f)
    call SetUnitState(f, UNIT_STATE_LIFE, 0.405)
    call Probe_U("foot life 0.405", f)
    call SetUnitState(f, UNIT_STATE_LIFE, 0.4)
    call Probe_U("foot life 0.4", f)
    call SetUnitLifePercentBJ(h, 50.0)
    call Probe_U("hero life 50 percent", h)
    call SetUnitManaPercentBJ(h, 25.0)
    call Probe_U("hero mana 25 percent", h)
    call SetUnitLifePercentBJ(h, 150.0)
    call Probe_U("hero life 150 percent", h)
    call SetWidgetLife(h, 1.0)
    call Probe_U("hero SetWidgetLife 1", h)
    call SetUnitState(f, UNIT_STATE_LIFE, 420.0)
    call Probe_P("udt_normal_ret=" + Probe_B(UnitDamageTarget(h, f, 10.0, true, false, ATTACK_TYPE_NORMAL, DAMAGE_TYPE_NORMAL, WEAPON_TYPE_WHOKNOWS)))
    call Probe_P("udt_zero_ret=" + Probe_B(UnitDamageTarget(h, f, 0.0, true, false, ATTACK_TYPE_NORMAL, DAMAGE_TYPE_NORMAL, WEAPON_TYPE_WHOKNOWS)))
    call Probe_U("after zero damage", f)
    call Probe_P("udt_negative_ret=" + Probe_B(UnitDamageTarget(h, f, -50.0, true, false, ATTACK_TYPE_NORMAL, DAMAGE_TYPE_UNIVERSAL, WEAPON_TYPE_WHOKNOWS)))
    call Probe_U("after -50 damage", f)
    call SetUnitInvulnerable(f, true)
    call Probe_P("udt_invuln_ret=" + Probe_B(UnitDamageTarget(h, f, 100.0, true, false, ATTACK_TYPE_NORMAL, DAMAGE_TYPE_UNIVERSAL, WEAPON_TYPE_WHOKNOWS)))
    call Probe_U("after invulnerable hit", f)
    call SetUnitInvulnerable(f, false)
    call Probe_P("invuln_get=" + Probe_B(BlzIsUnitInvulnerable(f)))
    call KillUnit(f)
    call Probe_U("killed foot", f)
    call Probe_P("udt_dead_ret=" + Probe_B(UnitDamageTarget(h, f, 100.0, true, false, ATTACK_TYPE_NORMAL, DAMAGE_TYPE_UNIVERSAL, WEAPON_TYPE_WHOKNOWS)))
    call SetUnitState(f, UNIT_STATE_LIFE, 50.0)
    call Probe_U("dead foot life 50 set", f)
    call Probe_P("unit end")
endfunction

// ---- g2: player state ----------------------------------------------------
function Probe_PS takes string tag, player p returns nothing
    call Probe_P(tag + " gold=" + I2S(GetPlayerState(p, PLAYER_STATE_RESOURCE_GOLD)) + " lumber=" + I2S(GetPlayerState(p, PLAYER_STATE_RESOURCE_LUMBER)) + " foodcap=" + I2S(GetPlayerState(p, PLAYER_STATE_RESOURCE_FOOD_CAP)) + " foodused=" + I2S(GetPlayerState(p, PLAYER_STATE_RESOURCE_FOOD_USED)) + " foodceil=" + I2S(GetPlayerState(p, PLAYER_STATE_FOOD_CAP_CEILING)) + " upkeep=" + I2S(GetPlayerState(p, PLAYER_STATE_GOLD_UPKEEP_RATE)) + "/" + I2S(GetPlayerState(p, PLAYER_STATE_LUMBER_UPKEEP_RATE)))
endfunction

function Probe_PlayerState takes nothing returns nothing
    local player p = Player(0)
    local integer i = 0
    call Probe_P("pstate begin")
    call Probe_PS("p0 initial", p)
    call Probe_PS("p1 initial", Player(1))
    loop
        exitwhen i > 30
        call Probe_P("pstate raw " + I2S(i) + "=" + I2S(GetPlayerState(p, ConvertPlayerState(i))))
        set i = i + 1
    endloop
    call SetPlayerState(p, PLAYER_STATE_RESOURCE_GOLD, -100)
    call Probe_PS("gold -100", p)
    call SetPlayerState(p, PLAYER_STATE_RESOURCE_GOLD, 2000000000)
    call Probe_PS("gold 2e9", p)
    call SetPlayerState(p, PLAYER_STATE_RESOURCE_GOLD, 500)
    call SetPlayerState(p, PLAYER_STATE_RESOURCE_LUMBER, -5)
    call Probe_PS("lumber -5", p)
    call SetPlayerState(p, PLAYER_STATE_RESOURCE_LUMBER, 100)
    call SetPlayerState(p, PLAYER_STATE_RESOURCE_FOOD_CAP, 1000)
    call Probe_PS("foodcap 1000", p)
    call SetPlayerState(p, PLAYER_STATE_RESOURCE_FOOD_CAP, 40)
    call SetPlayerState(p, PLAYER_STATE_RESOURCE_FOOD_USED, 55)
    call Probe_PS("foodcap 40 used 55", p)
    call SetPlayerState(p, PLAYER_STATE_RESOURCE_FOOD_USED, -3)
    call Probe_PS("foodused -3", p)
    call SetPlayerState(p, PLAYER_STATE_FOOD_CAP_CEILING, 120)
    call SetPlayerState(p, PLAYER_STATE_RESOURCE_FOOD_CAP, 500)
    call Probe_PS("ceiling 120 then foodcap 500", p)
    call SetPlayerState(p, PLAYER_STATE_GOLD_UPKEEP_RATE, 77)
    call Probe_PS("upkeep set 77", p)
    call SetPlayerState(p, PLAYER_STATE_GOLD_GATHERED, 321)
    call Probe_P("gold gathered after set=" + I2S(GetPlayerState(p, PLAYER_STATE_GOLD_GATHERED)))
    call Probe_P("p0 name=" + Probe_N(GetPlayerName(p)) + " p1=" + Probe_N(GetPlayerName(Player(1))) + " p12=" + Probe_N(GetPlayerName(Player(12))) + " p15=" + Probe_N(GetPlayerName(Player(15))))
    call Probe_P("p0 race=" + I2S(GetHandleId(GetPlayerRace(p))) + " race_pref_human=" + Probe_B(GetPlayerRace(p) == RACE_HUMAN) + " controller=" + I2S(GetHandleId(GetPlayerController(p))) + " slot=" + I2S(GetHandleId(GetPlayerSlotState(p))))
    call Probe_P("p1 controller=" + I2S(GetHandleId(GetPlayerController(Player(1)))) + " p5=" + I2S(GetHandleId(GetPlayerController(Player(5)))) + " p12=" + I2S(GetHandleId(GetPlayerController(Player(12)))) + " slot5=" + I2S(GetHandleId(GetPlayerSlotState(Player(5)))))
    call Probe_P("team p0=" + I2S(GetPlayerTeam(p)) + " p1=" + I2S(GetPlayerTeam(Player(1))) + " p12=" + I2S(GetPlayerTeam(Player(12))) + " start p0=" + I2S(GetPlayerStartLocation(p)) + " p1=" + I2S(GetPlayerStartLocation(Player(1))))
    call Probe_P("color p0=" + I2S(GetHandleId(GetPlayerColor(p))) + " p1=" + I2S(GetHandleId(GetPlayerColor(Player(1)))) + " p12=" + I2S(GetHandleId(GetPlayerColor(Player(12)))))
    call Probe_P("handicap p0=" + Probe_R3(GetPlayerHandicap(p)) + " xp=" + Probe_R3(GetPlayerHandicapXP(p)))
    call SetPlayerHandicap(p, 0.5)
    call Probe_P("handicap set .5=" + Probe_R3(GetPlayerHandicap(p)))
    call SetPlayerHandicap(p, -1.0)
    call Probe_P("handicap set -1=" + Probe_R3(GetPlayerHandicap(p)))
    call SetPlayerHandicap(p, 5.0)
    call Probe_P("handicap set 5=" + Probe_R3(GetPlayerHandicap(p)))
    call Probe_P("tech footman count=" + I2S(GetPlayerTechCount(p, 'hfoo', true)) + " research count=" + I2S(GetPlayerTechCount(p, 'Rhme', true)) + " max allowed=" + I2S(GetPlayerTechMaxAllowed(p, 'hfoo')) + " researched=" + Probe_B(GetPlayerTechResearched(p, 'Rhme', true)))
    call SetPlayerTechMaxAllowed(p, 'hfoo', 3)
    call Probe_P("tech max allowed 3 -> " + I2S(GetPlayerTechMaxAllowed(p, 'hfoo')))
    call SetPlayerTechResearched(p, 'Rhme', 2)
    call Probe_P("tech researched set 2 -> " + I2S(GetPlayerTechCount(p, 'Rhme', true)) + " have=" + Probe_B(GetPlayerTechResearched(p, 'Rhme', true)) + " lvl2=" + Probe_B(GetPlayerTechResearched(p, 'Rhme', false)))
    call SetPlayerTechResearched(p, 'Rhme', 9)
    call Probe_P("tech researched set 9 -> " + I2S(GetPlayerTechCount(p, 'Rhme', true)))
    call SetPlayerTechResearched(p, 'Rhme', -1)
    call Probe_P("tech researched set -1 -> " + I2S(GetPlayerTechCount(p, 'Rhme', true)))
    call Probe_P("enemy p0 p1=" + Probe_B(IsPlayerEnemy(p, Player(1))) + " ally p0 p0=" + Probe_B(IsPlayerAlly(p, p)) + " enemy p0 p0=" + Probe_B(IsPlayerEnemy(p, p)) + " ally p0 p1=" + Probe_B(IsPlayerAlly(p, Player(1))) + " p0 p12 enemy=" + Probe_B(IsPlayerEnemy(p, Player(12))))
    call SetPlayerAlliance(p, Player(1), ALLIANCE_PASSIVE, true)
    call Probe_P("alliance passive p0->p1=" + Probe_B(GetPlayerAlliance(p, Player(1), ALLIANCE_PASSIVE)) + " reverse=" + Probe_B(GetPlayerAlliance(Player(1), p, ALLIANCE_PASSIVE)) + " ally=" + Probe_B(IsPlayerAlly(p, Player(1))) + " enemy=" + Probe_B(IsPlayerEnemy(p, Player(1))))
    call SetPlayerAlliance(p, Player(1), ALLIANCE_SHARED_VISION, true)
    call Probe_P("alliance vision p0->p1=" + Probe_B(GetPlayerAlliance(p, Player(1), ALLIANCE_SHARED_VISION)) + " ally=" + Probe_B(IsPlayerAlly(p, Player(1))))
    call SetPlayerAlliance(p, p, ALLIANCE_PASSIVE, false)
    call Probe_P("alliance self passive false -> " + Probe_B(GetPlayerAlliance(p, p, ALLIANCE_PASSIVE)))
    call Probe_P("pstate end")
endfunction

// ---- g3: locations, rects, regions ----------------------------------------
function Probe_Rc takes string tag, rect r returns nothing
    call Probe_P(tag + " min=" + Probe_R3(GetRectMinX(r)) + "," + Probe_R3(GetRectMinY(r)) + " max=" + Probe_R3(GetRectMaxX(r)) + "," + Probe_R3(GetRectMaxY(r)) + " center=" + Probe_R3(GetRectCenterX(r)) + "," + Probe_R3(GetRectCenterY(r)))
endfunction

function Probe_Reg takes region g, real x, real y returns nothing
    call Probe_P("region point " + Probe_R3(x) + "," + Probe_R3(y) + " in=" + Probe_B(IsPointInRegion(g, x, y)))
endfunction

function Probe_Geo takes nothing returns nothing
    local rect r = Rect(0.0, 0.0, 100.0, 100.0)
    local rect r2
    local location l = Location(1.5, -2.5)
    local region g = CreateRegion()
    local real x = 0.0
    call Probe_P("geo begin")
    call Probe_Rc("rect basic", r)
    set r2 = Rect(100.0, 100.0, 0.0, 0.0)
    call Probe_Rc("rect swapped", r2)
    set r2 = Rect(5.0, 5.0, 5.0, 5.0)
    call Probe_Rc("rect empty", r2)
    call MoveRectTo(r, 500.0, -500.0)
    call Probe_Rc("rect moved to 500,-500", r)
    call SetRect(r, 10.0, 20.0, 5.0, 15.0)
    call Probe_Rc("rect set swapped", r)
    call SetRect(r, 10.0, 20.0, 30.0, 40.0)
    call MoveRectToLoc(r, l)
    call Probe_Rc("rect moved to loc", r)
    set r2 = RectFromLoc(Location(0.0, 0.0), Location(64.0, 32.0))
    call Probe_Rc("rect from loc", r2)
    call Probe_P("loc " + Probe_R3(GetLocationX(l)) + "," + Probe_R3(GetLocationY(l)))
    call MoveLocation(l, 10.0, 20.0)
    call Probe_P("loc moved " + Probe_R3(GetLocationX(l)) + "," + Probe_R3(GetLocationY(l)))
    call RemoveLocation(l)
    call Probe_P("loc removed " + Probe_R3(GetLocationX(l)) + "," + Probe_R3(GetLocationY(l)))
    set r = Rect(0.0, 0.0, 100.0, 100.0)
    call RegionAddRect(g, r)
    set x = -40.0
    loop
        exitwhen x > 140.0
        call Probe_P("region x " + Probe_R3(x) + " y=50 in=" + Probe_B(IsPointInRegion(g, x, 50.0)) + " y=0 in=" + Probe_B(IsPointInRegion(g, x, 0.0)) + " y=100 in=" + Probe_B(IsPointInRegion(g, x, 100.0)) + " y=-1 in=" + Probe_B(IsPointInRegion(g, x, -1.0)) + " y=101 in=" + Probe_B(IsPointInRegion(g, x, 101.0)))
        set x = x + 4.0
    endloop
    set g = CreateRegion()
    call RegionAddRect(g, Rect(-16.0, -16.0, 16.0, 16.0))
    call Probe_Reg(g, 0.0, 0.0)
    call Probe_Reg(g, 16.0, 16.0)
    call Probe_Reg(g, 17.0, 0.0)
    call Probe_Reg(g, 31.0, 0.0)
    call Probe_Reg(g, 32.0, 0.0)
    call Probe_Reg(g, -17.0, 0.0)
    call Probe_Reg(g, -32.0, 0.0)
    call Probe_Reg(g, -33.0, 0.0)
    call RegionClearRect(g, Rect(-16.0, -16.0, 16.0, 16.0))
    call Probe_Reg(g, 0.0, 0.0)
    set g = CreateRegion()
    call RegionAddCell(g, 40.0, 40.0)
    call Probe_Reg(g, 40.0, 40.0)
    call Probe_Reg(g, 32.0, 32.0)
    call Probe_Reg(g, 63.9, 63.9)
    call Probe_Reg(g, 64.0, 64.0)
    call Probe_Reg(g, 31.9, 40.0)
    call RegionClearCell(g, 50.0, 50.0)
    call Probe_Reg(g, 40.0, 40.0)
    call Probe_P("region in loc=" + Probe_B(IsLocationInRegion(g, Location(40.0, 40.0))))
    call Probe_P("geo end")
endfunction

// ---- g4: terrain ---------------------------------------------------------
function Probe_Terrain takes nothing returns nothing
    local rect pm = GetPlayableMapRect()
    local rect wb = GetWorldBounds()
    local real cx = GetRectCenterX(pm)
    local real cy = GetRectCenterY(pm)
    local real x
    local real y
    local integer ix = -4
    local integer iy
    call Probe_P("terrain begin")
    call Probe_Rc("playable", pm)
    call Probe_Rc("world", wb)
    loop
        exitwhen ix > 4
        set iy = -4
        loop
            exitwhen iy > 4
            set x = cx + I2R(ix) * 400.0 + 13.0
            set y = cy + I2R(iy) * 400.0 + 7.0
            call Probe_P("terrain " + I2S(ix) + "," + I2S(iy) + " z=" + Probe_R3(GetLocationZ(Location(x, y))) + " cliff=" + I2S(GetTerrainCliffLevel(x, y)) + " type=" + I2S(GetTerrainType(x, y)) + " var=" + I2S(GetTerrainVariance(x, y)) + " walk=" + Probe_B(not IsTerrainPathable(x, y, PATHING_TYPE_WALKABILITY)) + " fly=" + Probe_B(not IsTerrainPathable(x, y, PATHING_TYPE_FLYABILITY)) + " build=" + Probe_B(not IsTerrainPathable(x, y, PATHING_TYPE_BUILDABILITY)) + " float=" + Probe_B(not IsTerrainPathable(x, y, PATHING_TYPE_FLOATABILITY)) + " blight=" + Probe_B(IsPointBlighted(x, y)))
            set iy = iy + 1
        endloop
        set ix = ix + 1
    endloop
    call Probe_P("terrain end")
endfunction

// ---- g5: risky -----------------------------------------------------------
function Probe_N1 takes nothing returns nothing
    local unit u = null
    call Probe_P("null1 begin")
    call Probe_P("null getunitx=" + Probe_R3(GetUnitX(u)) + " state=" + Probe_R3(GetUnitState(u, UNIT_STATE_LIFE)) + " typeid=" + I2S(GetUnitTypeId(u)) + " name=" + Probe_N(GetUnitName(u)))
endfunction

function Probe_N2 takes nothing returns nothing
    local unit u = null
    call Probe_P("null2 begin")
    call Probe_P("null owner is null=" + Probe_B(GetOwningPlayer(u) == null))
    call Probe_P("null2 alive=" + Probe_B(IsUnitType(u, UNIT_TYPE_DEAD)))
endfunction

function Probe_N3 takes nothing returns nothing
    local unit u = CreateUnit(Player(0), 'hfoo', 0.0, 0.0, 0.0)
    call Probe_P("removed begin")
    call RemoveUnit(u)
    call Probe_P("removed x=" + Probe_R3(GetUnitX(u)) + " life=" + Probe_R3(GetUnitState(u, UNIT_STATE_LIFE)) + " typeid=" + I2S(GetUnitTypeId(u)) + " name=" + Probe_N(GetUnitName(u)) + " owner=" + I2S(GetPlayerId(GetOwningPlayer(u))))
    call SetUnitState(u, UNIT_STATE_LIFE, 100.0)
    call Probe_P("removed after set life=" + Probe_R3(GetUnitState(u, UNIT_STATE_LIFE)))
    call KillUnit(u)
    call Probe_P("removed after kill")
endfunction

function Probe_N4 takes nothing returns nothing
    call Probe_P("player16 begin")
    call Probe_P("player16 null=" + Probe_B(Player(16) == null) + " m1 null=" + Probe_B(Player(-1) == null) + " p24 null=" + Probe_B(Player(24) == null))
    call Probe_P("player16 id=" + I2S(GetPlayerId(Player(16))))
endfunction

function Probe_N5 takes nothing returns nothing
    local unit u = CreateUnit(Player(0), 'hfoo', 0.0, 0.0, 0.0)
    call Probe_P("setx begin")
    call SetUnitX(u, 1000000.0)
    call SetUnitY(u, -1000000.0)
    call Probe_P("setx out of map: " + Probe_R3(GetUnitX(u)) + "," + Probe_R3(GetUnitY(u)))
    call SetUnitPosition(u, 2000000.0, 2000000.0)
    call Probe_P("setpos out of map: " + Probe_R3(GetUnitX(u)) + "," + Probe_R3(GetUnitY(u)))
    call SetUnitX(u, 100.0)
    call SetUnitY(u, 100.0)
    call SetUnitFacing(u, 450.0)
    call Probe_P("facing 450=" + Probe_R3(GetUnitFacing(u)))
    call SetUnitFacing(u, -90.0)
    call Probe_P("facing -90=" + Probe_R3(GetUnitFacing(u)))
    call SetUnitFacing(u, 1000000000.0)
    call Probe_P("facing 1e9=" + Probe_R3(GetUnitFacing(u)))
    call Probe_P("setx end")
endfunction

function Probe_F1 takes nothing returns nothing
    call Probe_P("g1 done S end")
    call PreloadGenEnd("jass-state-g1.txt")
    call PreloadGenClear()
    call PreloadGenStart()
endfunction

function Probe_F2 takes nothing returns nothing
    call Probe_P("g2 done S end")
    call PreloadGenEnd("jass-state-g2.txt")
    call PreloadGenClear()
    call PreloadGenStart()
endfunction

function Probe_F3 takes nothing returns nothing
    call Probe_P("g3 done S end")
    call PreloadGenEnd("jass-state-g3.txt")
    call PreloadGenClear()
    call PreloadGenStart()
endfunction

function Probe_F4 takes nothing returns nothing
    call Probe_P("g4 done S end")
    call PreloadGenEnd("jass-state-g4.txt")
    call PreloadGenClear()
    call PreloadGenStart()
endfunction

function Probe_F5a takes nothing returns nothing
    call Probe_P("g5a done S end")
    call PreloadGenEnd("jass-state-g5a.txt")
    call PreloadGenClear()
    call PreloadGenStart()
endfunction

function Probe_F5b takes nothing returns nothing
    call Probe_P("g5b done S end")
    call PreloadGenEnd("jass-state-g5b.txt")
    call PreloadGenClear()
    call PreloadGenStart()
endfunction

function Probe_F5c takes nothing returns nothing
    call Probe_P("g5c done S end")
    call PreloadGenEnd("jass-state-g5c.txt")
    call PreloadGenClear()
    call PreloadGenStart()
endfunction

function Probe_End takes nothing returns nothing
    call Probe_P("done S end")
    call PreloadGenEnd("jass-state.txt")
endfunction

function Probe_Run takes nothing returns nothing
    call ExecuteFunc("Probe_UnitState")
    call Probe_F1()
    call ExecuteFunc("Probe_PlayerState")
    call Probe_F2()
    call ExecuteFunc("Probe_Geo")
    call Probe_F3()
    call ExecuteFunc("Probe_Terrain")
    call Probe_F4()
    call ExecuteFunc("Probe_N5")
    call Probe_F5a()
    call ExecuteFunc("Probe_N1")
    call ExecuteFunc("Probe_N2")
    call ExecuteFunc("Probe_N3")
    call Probe_F5b()
    call ExecuteFunc("Probe_N4")
    call Probe_F5c()
    call TimerStart(CreateTimer(), 0.5, false, function Probe_End)
endfunction

function Probe_Start takes nothing returns nothing
    call PreloadGenClear()
    call PreloadGenStart()
    call TimerStart(CreateTimer(), 0.5, false, function Probe_Run)
endfunction
