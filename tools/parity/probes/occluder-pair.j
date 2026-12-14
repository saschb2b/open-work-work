// PROBE (issue #1614): do sight blockers other than trees shade by the tile walk 1.29.2 uses for trees (#1189,
// fog-and-cinematics.md)? grove-pair.j's scene: Lost Temple with the grove south-east of (1600,-6400) cleared and a
// paused Peasant of player 0 at (1600,-6400), at noon. Each one-second scene places one blocker, then samples
// IsVisibleToPlayer every 64 units over (-128..+1024, -128..+1024) from (1536,-6400), one row per y, top row first.
// Scenes, the blocker and where (from (1536,-6400)):
//   0  none
//   1  LTlt tree at (+256,+256): grove-pair's near tree, the tile walk's reference
//   2  YTlb line of sight blocker (2x2) at (+256,+256)
//   3  YTlb at (+320,+256), half a tile east
//   4  YTlb at (+320,+320), half a tile off a corner
//   5  Ytlc large line of sight blocker (4x4) at (+256,+256)
//   6  Ytlc at (+320,+320)
//   7  LTrc rock chunks (4x4) at (+256,+256)
//   8  YTlb at (+384,+64), on the Peasant's row
//   9 to 35   LTlt, then YTlb, then Ytlc, each at (+256,+256) moved -32, 0 or +32 in x (fastest) and in y: which
//             tile a blocker on or near a tile corner shades from
//   36 ITcr icy rock (8x8) at (+256,+256); 37, 38 LTg1 and LTg3 closed gates (occluder height 400) at (+320,+320)
// Lines "PROBE OCC SCENE ROW BITS", X visible, and "PROBE POS SCENE X Y" where the blocker stands once created.
// Run: tools/oww.py parity tools/parity/probes/occluder-pair.j --record
// globals
//     integer oc_step = 0
//     unit oc_scout = null
//     destructable oc_block = null
//     integer array oc_kind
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
    if scene == 1 then
        set oc_block = CreateDestructable('LTlt', 1792, -6144, 270, 1, 0)
    elseif scene == 2 then
        set oc_block = CreateDestructable('YTlb', 1792, -6144, 270, 1, 0)
    elseif scene == 3 then
        set oc_block = CreateDestructable('YTlb', 1856, -6144, 270, 1, 0)
    elseif scene == 4 then
        set oc_block = CreateDestructable('YTlb', 1856, -6080, 270, 1, 0)
    elseif scene == 5 then
        set oc_block = CreateDestructable('Ytlc', 1792, -6144, 270, 1, 0)
    elseif scene == 6 then
        set oc_block = CreateDestructable('Ytlc', 1856, -6080, 270, 1, 0)
    elseif scene == 7 then
        set oc_block = CreateDestructable('LTrc', 1792, -6144, 270, 1, 0)
    elseif scene == 8 then
        set oc_block = CreateDestructable('YTlb', 1920, -6336, 270, 1, 0)
    elseif scene == 36 then
        set oc_block = CreateDestructable('ITcr', 1792, -6144, 270, 1, 0)
    elseif scene == 37 then
        set oc_block = CreateDestructable('LTg1', 1856, -6080, 270, 1, 0)
    elseif scene == 38 then
        set oc_block = CreateDestructable('LTg3', 1856, -6080, 270, 1, 0)
    elseif scene >= 9 then
        set oc_block = CreateDestructable(oc_kind[(scene - 9) / 9], 1792 + 32 * (ModuloInteger(scene - 9, 3) - 1), -6144 + 32 * (ModuloInteger((scene - 9) / 3, 3) - 1), 270, 1, 0)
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
        call PreloadGenEnd("occluder-pair.txt")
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
    set oc_kind[0] = 'LTlt'
    set oc_kind[1] = 'YTlb'
    set oc_kind[2] = 'Ytlc'
    call EnumDestructablesInRect(Rect(1280, -7040, 2816, -5120), null, function Oc_Clear)
    call TimerStart(CreateTimer(), 1.0, true, function Oc_Step)
endfunction
