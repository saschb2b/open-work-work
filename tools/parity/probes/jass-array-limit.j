// How far a script's array reaches (#2139): common.j gives JASS_MAX_ARRAY_SIZE as 32768, and AMAI 3.8.1 keeps a Hero
// under its rawcode, far past that. A row names the key, what it reads after 7 was written there, and what the first
// slot and the one the key would wrap to read then. The last rows do the same with a local array and with units.
// Run with: python3 tools/oww.py parity jass-array-limit
// globals
//     integer array al_i
//     unit array al_u
// endglobals

function AL_Try takes string name, integer at returns nothing
    set al_i[at] = 7
    call Preload("PROBE " + name + " reads " + I2S(al_i[at]) + ", first " + I2S(al_i[0]) + ", wrapped " + I2S(al_i[at - at / 32768 * 32768]))
    set al_i[at] = 0
endfunction

function AL_Local takes string name, integer at returns nothing
    local integer array a
    set a[at] = 7
    call Preload("PROBE local " + name + " reads " + I2S(a[at]))
endfunction

function AL_Unit takes string name, integer at returns nothing
    set al_u[at] = CreateUnit(Player(0), 'hfoo', 0.0, 0.0, 270.0)
    if al_u[at] == null then
        call Preload("PROBE unit " + name + " reads null")
    else
        call Preload("PROBE unit " + name + " reads the unit")
    endif
endfunction

function Probe_Start takes nothing returns nothing
    call PreloadGenClear()
    call PreloadGenStart()
    call Preload("PROBE limit " + I2S(JASS_MAX_ARRAY_SIZE))
    call Preload("PROBE never written at 40000 reads " + I2S(al_i[40000]))
    call AL_Try("8192", 8192)
    call AL_Try("32766", 32766)
    call AL_Try("32767", 32767)
    call AL_Try("32768", 32768)
    call AL_Try("32769", 32769)
    call AL_Try("40000", 40000)
    call AL_Try("65536", 65536)
    call AL_Try("100000", 100000)
    call AL_Try("Hamg", 'Hamg')
    call AL_Local("32767", 32767)
    call AL_Local("32768", 32768)
    call AL_Local("Hamg", 'Hamg')
    call AL_Unit("32767", 32767)
    call AL_Unit("32768", 32768)
    call AL_Unit("Hamg", 'Hamg')
    call Preload("PROBE done S end")
    call PreloadGenEnd("jass-array-limit.txt")
endfunction
