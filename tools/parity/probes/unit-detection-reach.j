//===========================================================================
// PROBE: where True Sight's reach ends and how soon a detector reveals (#1725). Player 0 sees the map through a fog
// modifier. A: a Shade of player 0 (True Sight, Atru Rng 900) with twelve enemy Shades (player 1, permanently
// invisible, acquisition 0) around it, one every 30 degrees, at 900, 910, ... 1000 and 1050. D: the same with Shades
// at 905 to 925 and, between them, Footmen given Permanent Invisibility (collision 31, the Shade's 16) at 920 to 945.
// B: a Shade of player 0 made at 1.15 s beside four enemy Shades 400 away. C: a Shade of player 0; at 2.0 s an enemy
// Shade 1500 west of it walks onto it and one 500 north of it walks 1500 further north (both distances logged every
// 0.5 s). Logged every 0.05 s: each change of IsUnitInvisible(unit, Player(0)), with the unit's distance to its
// detector at that moment.
// `python3 tools/oww.py parity tools/parity/probes/unit-detection-reach.j --record` splices it into (4)LostTemple.w3m.
//
// globals
//     unit array ur_s
//     unit array ur_d
//     string array ur_name
//     integer array ur_last
//     integer ur_n = 0
//     integer ur_tick = 0
//     unit ur_b = null
//     real ur_bx = 0.0
//     real ur_by = 0.0
//     integer ur_id = 'ushd'
// endglobals
//===========================================================================
function UR_Log takes string s returns nothing
    call Preload("PROBE t=" + I2S(ur_tick) + " " + s)
endfunction

function UR_Dist takes integer i returns integer
    local real dx = GetUnitX(ur_s[i]) - GetUnitX(ur_d[i])
    local real dy = GetUnitY(ur_s[i]) - GetUnitY(ur_d[i])
    return R2I(SquareRoot(dx * dx + dy * dy) + 0.5)
endfunction

function UR_Add takes string name, unit det, real x, real y returns nothing
    set ur_s[ur_n] = CreateUnit(Player(1), ur_id, x, y, 180.0)
    call SetUnitAcquireRange(ur_s[ur_n], 0.0)
    set ur_d[ur_n] = det
    set ur_name[ur_n] = name
    set ur_last[ur_n] = -1
    set ur_n = ur_n + 1
endfunction

// One target of type id around the detector det, at k * 30 degrees and dist away; a Footman gets Permanent
// Invisibility (collision 31 against the Shade's 16), which fades in over 2 s.
function UR_Ring takes integer id, unit det, integer k, real dist returns nothing
    local string name = "s"
    if id == 'hfoo' then
        set name = "f"
    endif
    set ur_id = id
    call UR_Add("d" + name + I2S(R2I(dist)) + "@" + I2S(k * 30), det, GetUnitX(det) + dist * Cos(I2R(k) * 0.5235988), GetUnitY(det) + dist * Sin(I2R(k) * 0.5235988))
    set ur_id = 'ushd'
    if id == 'hfoo' then
        call UnitAddAbility(ur_s[ur_n - 1], 'Apiv')
    endif
endfunction

function UR_Tick takes nothing returns nothing
    local integer i = 0
    local integer s
    set ur_tick = ur_tick + 1
    if ur_tick == 23 then
        set ur_b = CreateUnit(Player(0), 'ushd', ur_bx, ur_by, 0.0)
        call UR_Log("b made")
        loop
            exitwhen i >= ur_n
            if ur_d[i] == null then
                set ur_d[i] = ur_b
            endif
            set i = i + 1
        endloop
        set i = 0
    elseif ur_tick == 40 then
        call IssuePointOrder(ur_s[ur_n - 2], "move", GetUnitX(ur_d[ur_n - 2]), GetUnitY(ur_d[ur_n - 2]))
        call IssuePointOrder(ur_s[ur_n - 1], "move", GetUnitX(ur_s[ur_n - 1]), GetUnitY(ur_s[ur_n - 1]) + 1500.0)
        call UR_Log("walk")
    endif
    if ur_tick >= 40 and ur_tick - (ur_tick / 10) * 10 == 0 then
        call UR_Log("cin d=" + I2S(UR_Dist(ur_n - 2)) + " cout d=" + I2S(UR_Dist(ur_n - 1)))
    endif
    loop
        exitwhen i >= ur_n
        if ur_d[i] != null then
            set s = 0
            if IsUnitInvisible(ur_s[i], Player(0)) then
                set s = 1
            endif
            if s != ur_last[i] then
                call UR_Log(ur_name[i] + " invis=" + I2S(s) + " d=" + I2S(UR_Dist(i)))
                set ur_last[i] = s
            endif
        endif
        set i = i + 1
    endloop
    if ur_tick >= 140 then
        call Preload("PROBE done S end")
        call PreloadGenEnd("unit-detection-reach.txt")
        call PauseTimer(GetExpiredTimer())
    endif
endfunction

function UR_Remove takes nothing returns nothing
    call RemoveUnit(GetEnumUnit())
endfunction

function Probe_Start takes nothing returns nothing
    local group g = CreateGroup()
    local unit a
    local unit c
    local real array d
    local integer k = 0
    call GroupEnumUnitsOfPlayer(g, Player(PLAYER_NEUTRAL_AGGRESSIVE), null)
    call ForGroup(g, function UR_Remove)
    call DestroyGroup(g)
    set g = null
    call PreloadGenClear()
    call PreloadGenStart()
    call SetFloatGameState(GAME_STATE_TIME_OF_DAY, 12.0)
    call SetTimeOfDayScale(0.0)
    call FogModifierStart(CreateFogModifierRect(Player(0), FOG_OF_WAR_VISIBLE, Rect(-8000.0, -8000.0, 8000.0, 8000.0), true, false))
    set a = CreateUnit(Player(0), 'ushd', -2500.0, -1200.0, 0.0)
    loop
        exitwhen k >= 12
        set d[k] = 900.0 + 10.0 * I2R(k)
        if k == 11 then
            set d[k] = 1050.0
        endif
        call UR_Add("a" + I2S(R2I(d[k])) + "@" + I2S(k * 30), a, -2500.0 + d[k] * Cos(I2R(k) * 0.5235988), -1200.0 + d[k] * Sin(I2R(k) * 0.5235988))
        set k = k + 1
    endloop
    set a = CreateUnit(Player(0), 'ushd', -500.0, -2600.0, 0.0)
    call UR_Ring('ushd', a, 0, 905.0)
    call UR_Ring('hfoo', a, 1, 920.0)
    call UR_Ring('ushd', a, 2, 912.0)
    call UR_Ring('hfoo', a, 3, 926.0)
    call UR_Ring('ushd', a, 4, 914.0)
    call UR_Ring('hfoo', a, 5, 930.0)
    call UR_Ring('ushd', a, 6, 916.0)
    call UR_Ring('hfoo', a, 7, 932.0)
    call UR_Ring('ushd', a, 8, 918.0)
    call UR_Ring('hfoo', a, 9, 936.0)
    call UR_Ring('ushd', a, 10, 925.0)
    call UR_Ring('hfoo', a, 11, 945.0)
    set ur_bx = -500.0
    set ur_by = 1800.0
    call UR_Add("b400e", null, ur_bx + 400.0, ur_by)
    call UR_Add("b400n", null, ur_bx, ur_by + 400.0)
    call UR_Add("b400w", null, ur_bx - 400.0, ur_by)
    call UR_Add("b400s", null, ur_bx, ur_by - 400.0)
    set c = CreateUnit(Player(0), 'ushd', 2000.0, -1500.0, 0.0)
    call UR_Add("cin", c, 500.0, -1500.0)
    call UR_Add("cout", c, 2000.0, -1000.0)
    call TimerStart(CreateTimer(), 0.05, true, function UR_Tick)
    set a = null
    set c = null
endfunction
