// CreateUnit with a rawcode no unit table has (hmtr; the Mortar Team is hmtm): does 1.29.2 return null? Lines:
// created-null, GetUnitTypeId of the result, of null and of a global set to it. 1.29.2 returns null (#1746).
// Run: python3 tools/oww.py parity tools/parity/probes/create-unit-unknown-id.j --record
// globals
//     unit nt_u = null
// endglobals
function Probe_Start takes nothing returns nothing
    local unit u = CreateUnit(Player(0), 'hmtr', 0.0, -3000.0, 0.0)
    call PreloadGenClear()
    call PreloadGenStart()
    call Preload("PROBE created-null=" + I2S(IntegerTertiaryOp(u == null, 1, 0)))
    call Preload("PROBE typeid-local=" + I2S(GetUnitTypeId(u)))
    call Preload("PROBE typeid-null=" + I2S(GetUnitTypeId(null)))
    call Preload("PROBE typeid-global=" + I2S(GetUnitTypeId(nt_u)))
    set nt_u = u
    call Preload("PROBE typeid-global2=" + I2S(GetUnitTypeId(nt_u)))
    call Preload("PROBE done S end")
    call PreloadGenEnd("create-unit-unknown-id.txt")
endfunction
