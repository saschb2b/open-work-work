//===========================================================================
// PROBE: how far unit detectors see invisible units, and the Stasis Trap. Player 0 sees the whole map through a fog
// modifier. Detectors of player 0, one per row: a Sentry Ward (placed by a Witch Doctor at 0.5 s), a Shade, a Guard
// Tower with Magic Sentry researched, and a Footman (no detector, the control). Beside each, Shades of player 1
// (permanently invisible, acquisition range 0) stand 400, 700, 850, 950, 1100 and 1400 east of it. Logged: every
// change of IsUnitInvisible(shade, Player(0)) per Shade. Stasis Trap: a Witch Doctor of player 0 places a trap at
// 0.5 s; at 3 s three Footmen of player 1 walk past it, 150, 350 and 500 north of it; logged: when each gets the
// stasis buff (Bstt) and loses it, and when the trap dies. The map's creeps are removed.
// `python3 tools/oww.py parity tools/parity/probes/unit-detection.j --record` splices it into (4)LostTemple.w3m.
//
// globals
//     unit array ui_s
//     string array ui_name
//     integer array ui_last
//     integer ui_n = 0
//     integer ui_tick = 0
//     unit ui_wd = null
//     unit ui_wd2 = null
//     unit array ui_walk
//     integer array ui_wl
//     unit ui_trap = null
// endglobals
//===========================================================================
function UI_Row takes string name, real x, real y returns nothing
    local real array d
    local integer k = 0
    set d[0] = 400.0
    set d[1] = 700.0
    set d[2] = 850.0
    set d[3] = 950.0
    set d[4] = 1100.0
    set d[5] = 1400.0
    loop
        exitwhen k >= 6
        set ui_s[ui_n] = CreateUnit(Player(1), 'ushd', x + d[k], y, 180.0)
        call SetUnitAcquireRange(ui_s[ui_n], 0.0)
        set ui_name[ui_n] = name + "-" + I2S(R2I(d[k]))
        set ui_last[ui_n] = -1
        set ui_n = ui_n + 1
        set k = k + 1
    endloop
endfunction

function UI_Log takes string s returns nothing
    call Preload("PROBE t=" + I2S(ui_tick) + " " + s)
endfunction

function UI_Enter takes nothing returns nothing
    local unit u = GetTriggerUnit()
    if GetUnitTypeId(u) == 'otot' then
        set ui_trap = u
        call UI_Log("trap made x=" + I2S(R2I(GetUnitX(u))) + " y=" + I2S(R2I(GetUnitY(u))))
    elseif GetUnitTypeId(u) == 'oeye' then
        call UI_Log("ward made x=" + I2S(R2I(GetUnitX(u))) + " y=" + I2S(R2I(GetUnitY(u))))
    endif
    set u = null
endfunction

function UI_Tick takes nothing returns nothing
    local integer i = 0
    local integer s
    set ui_tick = ui_tick + 1
    loop
        exitwhen i >= ui_n
        set s = 0
        if IsUnitInvisible(ui_s[i], Player(0)) then
            set s = 1
        endif
        if s != ui_last[i] then
            call UI_Log(ui_name[i] + " invis=" + I2S(s))
            set ui_last[i] = s
        endif
        set i = i + 1
    endloop
    set i = 0
    loop
        exitwhen i >= 3
        set s = GetUnitAbilityLevel(ui_walk[i], 'Bstt')
        if s != ui_wl[i] then
            call UI_Log("walker" + I2S(i) + " Bstt=" + I2S(s) + " x=" + I2S(R2I(GetUnitX(ui_walk[i]) - GetUnitX(ui_wd2))))
            set ui_wl[i] = s
        endif
        set i = i + 1
    endloop
    if ui_trap != null and GetWidgetLife(ui_trap) < 0.405 then
        call UI_Log("trap gone")
        set ui_trap = null
    endif
    if ui_tick == 5 then
        call IssuePointOrder(ui_wd, "evileye", GetUnitX(ui_wd) + 100.0, GetUnitY(ui_wd))
        call IssuePointOrder(ui_wd2, "stasistrap", GetUnitX(ui_wd2) + 100.0, GetUnitY(ui_wd2))
    elseif ui_tick == 30 then
        loop
            exitwhen i >= 3
            call IssuePointOrder(ui_walk[i], "move", GetUnitX(ui_walk[i]) + 1600.0, GetUnitY(ui_walk[i]))
            set i = i + 1
        endloop
    elseif ui_tick >= 300 then
        call Preload("PROBE done S end")
        call PreloadGenEnd("unit-detection.txt")
        call PauseTimer(GetExpiredTimer())
    endif
endfunction

function UI_Remove takes nothing returns nothing
    call RemoveUnit(GetEnumUnit())
endfunction

function Probe_Start takes nothing returns nothing
    local group g = CreateGroup()
    local trigger t = CreateTrigger()
    local unit u
    local integer i = 0
    call GroupEnumUnitsOfPlayer(g, Player(PLAYER_NEUTRAL_AGGRESSIVE), null)
    call ForGroup(g, function UI_Remove)
    call DestroyGroup(g)
    set g = null
    call PreloadGenClear()
    call PreloadGenStart()
    call SetFloatGameState(GAME_STATE_TIME_OF_DAY, 12.0)
    call SetTimeOfDayScale(0.0)
    call FogModifierStart(CreateFogModifierRect(Player(0), FOG_OF_WAR_VISIBLE, Rect(-8000.0, -8000.0, 8000.0, 8000.0), true, false))
    call SetPlayerTechResearched(Player(0), 'Rowd', 2)
    call SetPlayerTechResearched(Player(0), 'Rhse', 1)
    set ui_wd = CreateUnit(Player(0), 'odoc', -3200.0, -2700.0, 0.0)
    call SetUnitAcquireRange(ui_wd, 0.0)
    call UI_Row("ward", -3100.0, -2700.0)
    set u = CreateUnit(Player(0), 'ushd', -3100.0, -1500.0, 0.0)
    call UI_Row("shade", -3100.0, -1500.0)
    set u = CreateUnit(Player(0), 'hgtw', -3100.0, -300.0, 0.0)
    call UI_Row("tower", -3100.0, -300.0)
    set u = CreateUnit(Player(0), 'hfoo', -3100.0, 900.0, 0.0)
    call SetUnitAcquireRange(u, 0.0)
    call UI_Row("none", -3100.0, 900.0)
    set ui_wd2 = CreateUnit(Player(0), 'odoc', 1500.0, 2000.0, 0.0)
    call SetUnitAcquireRange(ui_wd2, 0.0)
    loop
        exitwhen i >= 3
        set ui_walk[i] = CreateUnit(Player(1), 'hfoo', 800.0, 2000.0 + 150.0 + I2R(i) * 175.0 + I2R(i / 2) * 25.0, 0.0)
        call SetUnitAcquireRange(ui_walk[i], 0.0)
        set ui_wl[i] = 0
        set i = i + 1
    endloop
    call TriggerRegisterEnterRectSimple(t, Rect(-8000.0, -8000.0, 8000.0, 8000.0))
    call TriggerAddAction(t, function UI_Enter)
    call TimerStart(CreateTimer(), 0.1, true, function UI_Tick)
    set u = null
endfunction
