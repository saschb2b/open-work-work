//===========================================================================
// PROBE: which target points refuse a ward spell (#1813)? Player 1 has Rowd 2. Its Witch Doctor at (-2512, 944) is
// ordered healingward, stasistrap and evileye at each point of a 32-unit grid of 9 x 6 from (-2576, 948), round the
// rock doodads (LRrk) beside (-2496, 1024), and stopped at once with full mana each time. "PROBE <H|S|W> x y ok w":
// ok = 1 when IssuePointOrder took the order, w = IsTerrainPathable(x, y, WALKABILITY). Then a Shadow Hunter with
// Serpent Ward (AOsw) and an Archmage with Blizzard (AHbz) try ward and blizzard, and the Witch Doctor evileye, at a
// tree (YTct at (-2496, 448)), beside it, on the rock, on open ground, under the Witch Doctor and under player 1's
// Barracks. "PROBE <order> <place> ok".
// `python3 tools/oww.py parity tools/parity/probes/ward-target-pathing.j --record` splices it into (4)LostTemple.w3m.
//
// globals
//     unit wp_doc = null
//     unit wp_sh = null
//     unit wp_am = null
//     unit wp_bar = null
//     integer wp_n = 0
// endglobals
//===========================================================================
function Wp_B takes boolean b returns string
    if b then
        return "1"
    endif
    return "0"
endfunction

function Wp_Try takes unit u, string o, string tag, real x, real y returns boolean
    local boolean ok
    call SetUnitState(u, UNIT_STATE_MANA, 1000.0)
    set ok = IssuePointOrder(u, o, x, y)
    call IssueImmediateOrder(u, "stop")
    return ok
endfunction

function Wp_Point takes string tag, string o, real x, real y returns nothing
    local string w = Wp_B(IsTerrainPathable(x, y, PATHING_TYPE_WALKABILITY))
    call Preload("PROBE " + tag + " " + I2S(R2I(x)) + " " + I2S(R2I(y)) + " " + Wp_B(Wp_Try(wp_doc, o, tag, x, y)) + " " + w)
endfunction

function Wp_Place takes string tag, real x, real y returns nothing
    call Preload("PROBE evileye " + tag + " " + Wp_B(Wp_Try(wp_doc, "evileye", tag, x, y)))
    call Preload("PROBE ward " + tag + " " + Wp_B(Wp_Try(wp_sh, "ward", tag, x, y)))
    call Preload("PROBE blizzard " + tag + " " + Wp_B(Wp_Try(wp_am, "blizzard", tag, x, y)))
endfunction

function Wp_Places takes nothing returns nothing
    call Preload("PROBE AOsw " + I2S(GetUnitAbilityLevel(wp_sh, 'AOsw')) + " AHbz " + I2S(GetUnitAbilityLevel(wp_am, 'AHbz')))
    call Wp_Place("tree", -2496.0, 448.0)
    call Wp_Place("treeedge", -2496.0, 488.0)
    call Wp_Place("rock", -2512.0, 1044.0)
    call Wp_Place("open", -2412.0, 944.0)
    call Wp_Place("unit", GetUnitX(wp_doc), GetUnitY(wp_doc))
    call Wp_Place("structure", GetUnitX(wp_bar), GetUnitY(wp_bar))
    call Preload("PROBE barracks " + I2S(R2I(GetUnitX(wp_bar))) + " " + I2S(R2I(GetUnitY(wp_bar))))
    call Preload("PROBE done S end")
    call PreloadGenEnd("ward-target-pathing.txt")
endfunction

function Wp_Row takes nothing returns nothing
    local integer k = 0
    local real x
    local real y = 948.0 + 32.0 * wp_n
    loop
        exitwhen k >= 9
        set x = -2576.0 + 32.0 * k
        call Wp_Point("H", "healingward", x, y)
        call Wp_Point("S", "stasistrap", x, y)
        call Wp_Point("W", "evileye", x, y)
        set k = k + 1
    endloop
    set wp_n = wp_n + 1
    if wp_n >= 6 then
        call PauseTimer(GetExpiredTimer())
        call Wp_Places()
    endif
endfunction

function Probe_Start takes nothing returns nothing
    call PreloadGenClear()
    call PreloadGenStart()
    call SetPlayerTechResearched(Player(1), 'Rowd', 2)
    set wp_doc = CreateUnit(Player(1), 'odoc', -2512.0, 944.0, 90.0)
    call SetUnitX(wp_doc, -2512.0)
    call SetUnitY(wp_doc, 944.0)
    set wp_sh = CreateUnit(Player(1), 'Oshd', -2448.0, 880.0, 90.0)
    set wp_am = CreateUnit(Player(1), 'Hamg', -2576.0, 880.0, 90.0)
    call SetHeroLevel(wp_sh, 6, false)
    call SetHeroLevel(wp_am, 6, false)
    call UnitAddAbility(wp_sh, 'AOsw')
    call SelectHeroSkill(wp_am, 'AHbz')
    set wp_bar = CreateUnit(Player(1), 'obar', -2304.0, 1216.0, 270.0)
    call TimerStart(CreateTimer(), 0.2, true, function Wp_Row)
endfunction
