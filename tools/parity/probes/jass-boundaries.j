// Lost Temple, two unallied players. Check both empty and prefilled forces.
// globals
//     string probe_ids = ""
// endglobals

function Probe_Id takes nothing returns nothing
    set probe_ids = probe_ids + I2S(GetPlayerId(GetEnumPlayer()))
endfunction

function Probe_List takes string label, force f returns nothing
    set probe_ids = ""
    call ForForce(f, function Probe_Id)
    call Preload("PROBE " + label + " " + probe_ids)
    call DestroyForce(f)
endfunction

function Probe_Bit takes boolean b returns string
    if b then
        return "1"
    endif
    return "0"
endfunction

function Probe_Zero takes string label, real a, real b returns nothing
    call Preload("PROBE " + label + " " + Probe_Bit(a == b) + Probe_Bit(a != b) + Probe_Bit(a < b) + Probe_Bit(a > b))
endfunction

function Probe_Slice takes string s, integer a, integer b returns nothing
    local string t = SubString(s, a, b)
    local integer n = StringLength(t)
    call Preload("PROBE slice " + I2S(StringLength(s)) + " " + I2S(a) + " " + I2S(b) + " " + I2S(n) + " " + SubString(t, n-1, n))
endfunction

function Probe_Start takes nothing returns nothing
    local force f = CreateForce()
    local real z = I2R(0)
    local string h = ""
    local integer i = 0
    call PreloadGenClear()
    call PreloadGenStart()
    call ForceEnumAllies(f, Player(0), null)
    call Probe_List("allies", f)
    set f = CreateForce()
    call ForceEnumEnemies(f, Player(0), null)
    call Probe_List("enemies", f)
    set f = CreateForce()
    call ForceAddPlayer(f, Player(1))
    call ForceEnumAllies(f, Player(0), null)
    call Probe_List("plus_allies", f)
    set f = CreateForce()
    call ForceAddPlayer(f, Player(0))
    call ForceEnumEnemies(f, Player(0), null)
    call Probe_List("plus_enemies", f)
    call Probe_Zero("literal", -(0.0), z)
    call Probe_Zero("short", -(0.), z)
    call Probe_Zero("reverse", z, -z)
    call Probe_Zero("product", z * -1.0, z)
    call Probe_Zero("left", -1.0 * z, z)
    call Probe_Zero("negative", (-z) * 1.0, z)
    call Probe_Zero("quotient", z / -1.0, z)
    call Probe_Zero("same", -z, -z)
    call Probe_Zero("plain", 0.0, z)
    call Preload("PROBE mixed " + Probe_Bit(-z != 0) + Probe_Bit(0 != -z))
    loop
        exitwhen i == 12
        set h = h + h + "Q"
        set i = i + 1
    endloop
    call Probe_Slice(h, 0, 4094)
    set h = h + "X"
    call Probe_Slice(h, 0, 1)
    call Probe_Slice(h, 0, 512)
    call Probe_Slice(h, 0, 513)
    call Probe_Slice(h, 0, 768)
    call Probe_Slice(h, 0, 1000)
    call Probe_Slice(h, 0, 1022)
    call Probe_Slice(h, 0, 1023)
    call Probe_Slice(h, 0, 1024)
    call Probe_Slice(h, 1, 1024)
    call Probe_Slice(h, 0, 4095)
    call Probe_Slice(h, 1, 4095)
    call Probe_Slice(h, 1, 4096)
    call Probe_Slice(h, 4094, 4095)
    call Probe_Slice("Z" + h, 0, 4095)
    set h = "0123456789ABCDEF"
    loop
        exitwhen StringLength(h) == 2048
        set h = h + h
    endloop
    call Probe_Slice(h, 0, 1022)
    call Probe_Slice(h, 0, 1023)
    call Probe_Slice(h, 0, 1024)
    call Probe_Slice(h, 0, 1900)
    call Probe_Slice("abcdef", 0, 5)
    call Preload("PROBE done S end")
    call PreloadGenEnd("jass-boundaries.txt")
endfunction
