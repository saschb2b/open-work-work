// PROBE (issue #1639): where does 1.29.2 put a destructable that CreateDestructable is asked to place off its grid,
// and does it move the ones the map placed (war3map.doo)? On Lost Temple:
//   "PROBE DOO TYPE X Y" for every destructable the map placed, as GetDestructableX/Y reads it at start;
//   "PROBE SNAP TYPE FACING AX AY X Y" for each kind created at (AX,AY) and removed again: AX steps 0..60 by 4 from
//   1792 (and -1792) with AY on the 64 grid, then AY steps the same way from -6144 (and 6144), so ties and signs show.
// Kinds and their pathing textures: YTlb 2x2, Ytlc 4x4, LTlt tree 4x4, ITcr 8x8, XTmx 8x2 (facing 0 and 90),
// XTm5 12x10, LTw0 10x2, LTg1 20x4 at 270, LTg3 20x4 at 0, OTsp none.
// Run: tools/oww.py parity tools/parity/probes/destructable-snap.j --record
// globals
//     integer sn_kind = 0
//     integer array sn_type
//     real array sn_face
// endglobals

function Sn_Doo takes nothing returns nothing
    local destructable d = GetEnumDestructable()
    call Preload("PROBE DOO " + I2S(GetDestructableTypeId(d)) + " " + R2S(GetDestructableX(d)) + " " + R2S(GetDestructableY(d)))
    set d = null
endfunction

function Sn_One takes real x, real y returns nothing
    local destructable d = CreateDestructable(sn_type[sn_kind], x, y, sn_face[sn_kind], 1, 0)
    call Preload("PROBE SNAP " + I2S(sn_type[sn_kind]) + " " + I2S(R2I(sn_face[sn_kind])) + " " + I2S(R2I(x)) + " " + I2S(R2I(y)) + " " + R2S(GetDestructableX(d)) + " " + R2S(GetDestructableY(d)))
    call RemoveDestructable(d)
    set d = null
endfunction

function Sn_Kind takes nothing returns nothing
    local integer i = 0
    loop
        exitwhen i > 15
        call Sn_One(1792 + i * 4, -6144)
        call Sn_One(-1792 - i * 4, 6144)
        call Sn_One(1792, -6144 - i * 4)
        call Sn_One(-1792, 6144 + i * 4)
        set i = i + 1
    endloop
endfunction

function Probe_Start takes nothing returns nothing
    call PreloadGenClear()
    call PreloadGenStart()
    call EnumDestructablesInRect(GetWorldBounds(), null, function Sn_Doo)
    set sn_type[0] = 'YTlb'
    set sn_face[0] = 270
    set sn_type[1] = 'Ytlc'
    set sn_face[1] = 270
    set sn_type[2] = 'LTlt'
    set sn_face[2] = 270
    set sn_type[3] = 'ITcr'
    set sn_face[3] = 270
    set sn_type[4] = 'XTmx'
    set sn_face[4] = 0
    set sn_type[5] = 'XTmx'
    set sn_face[5] = 90
    set sn_type[6] = 'XTm5'
    set sn_face[6] = 270
    set sn_type[7] = 'LTw0'
    set sn_face[7] = 270
    set sn_type[8] = 'LTg1'
    set sn_face[8] = 270
    set sn_type[9] = 'LTg3'
    set sn_face[9] = 0
    set sn_type[10] = 'OTsp'
    set sn_face[10] = 270
    loop
        exitwhen sn_kind > 10
        call ExecuteFunc("Sn_Kind")
        set sn_kind = sn_kind + 1
    endloop
    call Preload("PROBE done S end")
    call PreloadGenEnd("destructable-snap.txt")
endfunction
