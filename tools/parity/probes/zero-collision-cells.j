//===========================================================================
// PROBE (issue #703): does a unit with collision 0 take up its pathing cell for the next unit CreateUnit places?
// docs/games/warcraft-3/unit-placement-cells.md has the results and the commands.
// The map sets the collision of the Peasant, the Shade and the Knight to 0 and the Knight's movement type to none
// (maptool -obj hpea.ucol=0 -obj ushd.ucol=0 -obj hkni.ucol=0 -obj hkni.umvt=); the stock Shade has Ghost (Agho).
// Batches, each made by CreateUnit on one point: P, 10 Peasants at (0,0); Q, 10 Peasants at (10,10), off the cell
// grid; S, 10 Shades at (1024,0); G, 10 Peasants at (0,1024), each given Ghost before the next is made; H, a Peasant at
// (1024,1024) and then 3 Ghouls on it; R, 10 Peasants of Player 11 at (-1024,0); L, 10 Peasants at (2048,0), each
// given Locust (Aloc) before the next is made; K, 10 Knights at (2048,1024), which cannot move; M, a Knight at
// (3072,0) and then a Peasant on it; N, a Peasant at (3072,1024) and then a Shade on it; V, 10 Peasants at (0,2048),
// each given Ghost (Visible) (Aeth) before the next is made; U, 10 Peasants at (1024,2048), each with
// SetUnitPathing(u, false) before the next is made; F and E, 10 stock Footmen (collision 16) at (2048,2048) and
// (3072,2048), each given Ghost (F) or Ghost (Visible) (E) before the next is made; Z, a Peasant on a cell corner
// and then one unit asked for a point outside its cell that the unit's circle overlaps: a Footman 8 below it, a
// Ghoul 8 right of it and a Footman 8 left of it; at y=-1536, a Footman 4 below, a Ghoul 15.25 right and a Ghoul 12
// right and 12 above the cell's north-east corner; W, 10 stock Footmen (collision 16) at (-1024,-1024); O, 10 stock
// Ghouls (collision 31) at (-2048,-1024). Rows "PC <batch> <n> x=.. y=..". The result is in cells.txt.
//===========================================================================
globals
    integer count = 0
endglobals

function Row takes unit u, string what returns unit
    call Preload("PC " + what + " x=" + R2SW(GetUnitX(u), 1, 2) + " y=" + R2SW(GetUnitY(u), 1, 2))
    return u
endfunction

function Batch takes player p, integer id, real x, real y, string what, integer add returns nothing
    local integer i = 0
    local unit u
    loop
        exitwhen i >= 10
        set u = Row(CreateUnit(p, id, x, y, 270.0), what + " " + I2S(i))
        if add == 'path' then
            call SetUnitPathing(u, false)
        elseif add != 0 then
            call UnitAddAbility(u, add)
        endif
        set i = i + 1
    endloop
endfunction

function Start takes nothing returns nothing
    local integer i = 0
    call Batch(Player(0), 'hpea', 0.0, 0.0, "P", 0)
    call Batch(Player(0), 'hpea', 10.0, 10.0, "Q", 0)
    call Batch(Player(0), 'ushd', 1024.0, 0.0, "S", 0)
    call Batch(Player(0), 'hpea', 0.0, 1024.0, "G", 'Agho')
    call Batch(Player(11), 'hpea', -1024.0, 0.0, "R", 0)
    call Batch(Player(0), 'hpea', 2048.0, 0.0, "L", 'Aloc')
    call Batch(Player(0), 'hkni', 2048.0, 1024.0, "K", 0)
    call Batch(Player(0), 'hpea', 0.0, 2048.0, "V", 'Aeth')
    call Batch(Player(0), 'hpea', 1024.0, 2048.0, "U", 'path')
    call Batch(Player(0), 'hfoo', 2048.0, 2048.0, "F", 'Agho')
    call Batch(Player(0), 'hfoo', 3072.0, 2048.0, "E", 'Aeth')
    call Batch(Player(0), 'hfoo', -1024.0, -1024.0, "W", 0)
    call Batch(Player(0), 'ugho', -2048.0, -1024.0, "O", 0)
    call Row(CreateUnit(Player(0), 'hpea', 0.0, -1024.0, 270.0), "Z1 peasant")
    call Row(CreateUnit(Player(0), 'hfoo', 16.0, -1032.0, 270.0), "Z1 footman")
    call Row(CreateUnit(Player(0), 'hpea', 1024.0, -1024.0, 270.0), "Z2 peasant")
    call Row(CreateUnit(Player(0), 'ugho', 1064.0, -1008.0, 270.0), "Z2 ghoul")
    call Row(CreateUnit(Player(0), 'hpea', 2048.0, -1024.0, 270.0), "Z3 peasant")
    call Row(CreateUnit(Player(0), 'hfoo', 2040.0, -1008.0, 270.0), "Z3 footman")
    call Row(CreateUnit(Player(0), 'hpea', 0.0, -1536.0, 270.0), "Z4 peasant")
    call Row(CreateUnit(Player(0), 'hfoo', 16.0, -1540.0, 270.0), "Z4 footman")
    call Row(CreateUnit(Player(0), 'hpea', 1024.0, -1536.0, 270.0), "Z5 peasant")
    call Row(CreateUnit(Player(0), 'ugho', 1071.25, -1520.0, 270.0), "Z5 ghoul")
    call Row(CreateUnit(Player(0), 'hpea', 2048.0, -1536.0, 270.0), "Z6 peasant")
    call Row(CreateUnit(Player(0), 'ugho', 2092.0, -1492.0, 270.0), "Z6 ghoul")
    call Row(CreateUnit(Player(0), 'hkni', 3072.0, 0.0, 270.0), "M knight")
    call Row(CreateUnit(Player(0), 'hpea', 3072.0, 0.0, 270.0), "M peasant")
    call Row(CreateUnit(Player(0), 'hpea', 3072.0, 1024.0, 270.0), "N peasant")
    call Row(CreateUnit(Player(0), 'ushd', 3072.0, 1024.0, 270.0), "N shade")
    call Row(CreateUnit(Player(0), 'hpea', 1024.0, 1024.0, 270.0), "H peasant")
    loop
        exitwhen i >= 3
        call Row(CreateUnit(Player(0), 'ugho', 1024.0, 1024.0, 270.0), "H ghoul " + I2S(i))
        set i = i + 1
    endloop
    call PreloadGenEnd("cells.txt")
endfunction

function main takes nothing returns nothing
    call InitBlizzard()
    call PreloadGenClear()
    call PreloadGenStart()
    call FogEnable(false)
    call FogMaskEnable(false)
    call TimerStart(CreateTimer(), 2.0, false, function Start)
endfunction

function config takes nothing returns nothing
    call SetPlayers(1)
    call SetTeams(1)
    call SetGamePlacement(MAP_PLACEMENT_TEAMS_TOGETHER)
    call DefineStartLocation(0, -2048.0, 2048.0)
    call SetPlayerStartLocation(Player(0), 0)
    call SetPlayerColor(Player(0), ConvertPlayerColor(0))
    call SetPlayerRacePreference(Player(0), RACE_PREF_HUMAN)
    call SetPlayerRaceSelectable(Player(0), true)
    call SetPlayerController(Player(0), MAP_CONTROL_USER)
    call SetPlayerTeam(Player(0), 0)
    call SetPlayerSlotAvailable(Player(0), MAP_CONTROL_USER)
    call InitGenericPlayerSlots()
endfunction
