// PROBE (issue #1614): occluder-pair.j's 39 scenes with each blocker created where 1.29.2 put it (that probe's POS
// rows), so the comparison isolates the fog's tile walk from the placement snap ours lacks (#1639). Lost Temple, the
// grove south-east of (1600,-6400) cleared, a paused Peasant of player 0 at (1600,-6400), at noon; each one-second
// scene places one blocker (oc_kind, oc_x, oc_y below), then samples IsVisibleToPlayer every 64 units over
// (-128..+1024, -128..+1024) from (1536,-6400), one row per y, top row first. Retail's rows equal occluder-pair.j's.
// Lines "PROBE OCC SCENE ROW BITS", X visible, and "PROBE POS SCENE X Y" where the blocker stands once created.
// Run: tools/oww.py parity tools/parity/probes/occluder-snapped.j --record
// globals
//     integer oc_step = 0
//     unit oc_scout = null
//     destructable oc_block = null
//     integer array oc_kind
//     real array oc_x
//     real array oc_y
// endglobals

function Oc_Clear takes nothing returns nothing
    call RemoveDestructable(GetEnumDestructable())
endfunction

function Oc_Grid takes integer scene returns nothing
    local integer x
    local integer y = 16
    local string row
    loop
        set row = ""
        set x = -2
        loop
            if IsVisibleToPlayer(1536 + x * 64, -6400 + y * 64, Player(0)) then
                set row = row + "X"
            else
                set row = row + "."
            endif
            set x = x + 1
            exitwhen x > 16
        endloop
        call Preload("PROBE OCC " + I2S(scene) + " " + I2S(16 - y) + " " + row)
        set y = y - 1
        exitwhen y < -2
    endloop
endfunction

function Oc_Place takes integer scene returns nothing
    if scene > 0 then
        set oc_block = CreateDestructable(oc_kind[scene], oc_x[scene], oc_y[scene], 270, 1, 0)
    endif
    if oc_block != null then
        call Preload("PROBE POS " + I2S(scene) + " " + R2S(GetDestructableX(oc_block)) + " " + R2S(GetDestructableY(oc_block)))
    endif
endfunction

function Oc_Step takes nothing returns nothing
    if oc_step > 0 then
        call Oc_Grid(oc_step - 1)
        call RemoveUnit(oc_scout)
        if oc_block != null then
            call RemoveDestructable(oc_block)
            set oc_block = null
        endif
    endif
    if oc_step == 39 then
        call PauseTimer(GetExpiredTimer())
        call Preload("PROBE done S end")
        call PreloadGenEnd("occluder-snapped.txt")
        return
    endif
    call Oc_Place(oc_step)
    set oc_scout = CreateUnit(Player(0), 'hpea', 1600, -6400, 270)
    call PauseUnit(oc_scout, true)
    set oc_step = oc_step + 1
endfunction

function Probe_Start takes nothing returns nothing
    call PreloadGenClear()
    call PreloadGenStart()
    call SetFloatGameState(GAME_STATE_TIME_OF_DAY, 12.0)
    call SuspendTimeOfDay(true)
    set oc_kind[1] = 'LTlt'
    set oc_x[1] = 1792.000
    set oc_y[1] = -6144.000
    set oc_kind[2] = 'YTlb'
    set oc_x[2] = 1824.000
    set oc_y[2] = -6176.000
    set oc_kind[3] = 'YTlb'
    set oc_x[3] = 1888.000
    set oc_y[3] = -6176.000
    set oc_kind[4] = 'YTlb'
    set oc_x[4] = 1888.000
    set oc_y[4] = -6112.000
    set oc_kind[5] = 'Ytlc'
    set oc_x[5] = 1792.000
    set oc_y[5] = -6144.000
    set oc_kind[6] = 'Ytlc'
    set oc_x[6] = 1856.000
    set oc_y[6] = -6080.000
    set oc_kind[7] = 'LTrc'
    set oc_x[7] = 1792.000
    set oc_y[7] = -6144.000
    set oc_kind[8] = 'YTlb'
    set oc_x[8] = 1952.000
    set oc_y[8] = -6368.000
    set oc_kind[9] = 'LTlt'
    set oc_x[9] = 1728.000
    set oc_y[9] = -6144.000
    set oc_kind[10] = 'LTlt'
    set oc_x[10] = 1792.000
    set oc_y[10] = -6144.000
    set oc_kind[11] = 'LTlt'
    set oc_x[11] = 1792.000
    set oc_y[11] = -6144.000
    set oc_kind[12] = 'LTlt'
    set oc_x[12] = 1728.000
    set oc_y[12] = -6144.000
    set oc_kind[13] = 'LTlt'
    set oc_x[13] = 1792.000
    set oc_y[13] = -6144.000
    set oc_kind[14] = 'LTlt'
    set oc_x[14] = 1792.000
    set oc_y[14] = -6144.000
    set oc_kind[15] = 'LTlt'
    set oc_x[15] = 1728.000
    set oc_y[15] = -6080.000
    set oc_kind[16] = 'LTlt'
    set oc_x[16] = 1792.000
    set oc_y[16] = -6080.000
    set oc_kind[17] = 'LTlt'
    set oc_x[17] = 1792.000
    set oc_y[17] = -6080.000
    set oc_kind[18] = 'YTlb'
    set oc_x[18] = 1760.000
    set oc_y[18] = -6176.000
    set oc_kind[19] = 'YTlb'
    set oc_x[19] = 1824.000
    set oc_y[19] = -6176.000
    set oc_kind[20] = 'YTlb'
    set oc_x[20] = 1824.000
    set oc_y[20] = -6176.000
    set oc_kind[21] = 'YTlb'
    set oc_x[21] = 1760.000
    set oc_y[21] = -6176.000
    set oc_kind[22] = 'YTlb'
    set oc_x[22] = 1824.000
    set oc_y[22] = -6176.000
    set oc_kind[23] = 'YTlb'
    set oc_x[23] = 1824.000
    set oc_y[23] = -6176.000
    set oc_kind[24] = 'YTlb'
    set oc_x[24] = 1760.000
    set oc_y[24] = -6112.000
    set oc_kind[25] = 'YTlb'
    set oc_x[25] = 1824.000
    set oc_y[25] = -6112.000
    set oc_kind[26] = 'YTlb'
    set oc_x[26] = 1824.000
    set oc_y[26] = -6112.000
    set oc_kind[27] = 'Ytlc'
    set oc_x[27] = 1728.000
    set oc_y[27] = -6144.000
    set oc_kind[28] = 'Ytlc'
    set oc_x[28] = 1792.000
    set oc_y[28] = -6144.000
    set oc_kind[29] = 'Ytlc'
    set oc_x[29] = 1792.000
    set oc_y[29] = -6144.000
    set oc_kind[30] = 'Ytlc'
    set oc_x[30] = 1728.000
    set oc_y[30] = -6144.000
    set oc_kind[31] = 'Ytlc'
    set oc_x[31] = 1792.000
    set oc_y[31] = -6144.000
    set oc_kind[32] = 'Ytlc'
    set oc_x[32] = 1792.000
    set oc_y[32] = -6144.000
    set oc_kind[33] = 'Ytlc'
    set oc_x[33] = 1728.000
    set oc_y[33] = -6080.000
    set oc_kind[34] = 'Ytlc'
    set oc_x[34] = 1792.000
    set oc_y[34] = -6080.000
    set oc_kind[35] = 'Ytlc'
    set oc_x[35] = 1792.000
    set oc_y[35] = -6080.000
    set oc_kind[36] = 'ITcr'
    set oc_x[36] = 1792.000
    set oc_y[36] = -6144.000
    set oc_kind[37] = 'LTg1'
    set oc_x[37] = 1856.000
    set oc_y[37] = -6080.000
    set oc_kind[38] = 'LTg3'
    set oc_x[38] = 1856.000
    set oc_y[38] = -6080.000
    call EnumDestructablesInRect(Rect(1280, -7040, 2816, -5120), null, function Oc_Clear)
    call TimerStart(CreateTimer(), 1.0, true, function Oc_Step)
endfunction
