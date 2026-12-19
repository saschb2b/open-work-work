// SCENE for input-probe.py on the map of alpha-cuts.py (#3162): strips whose alpha goes from 0 to 255, seen from
// straight above, a row for each of CASES there.
//   s1   particles in the west, geoset layers in the east
//   s2   ribbons
//   s4   geoset layers again, with the geoset's alpha
//   s5   the layers of s1 as effects at alpha 128
//   s3   FINE there: small squares of one alpha each, five rows of particles, then seven of layers
// globals
//     boolean ac_made = false
//     effect ac_effect
// endglobals

function AC_Modulated takes integer column, integer row returns boolean
    if column == 0 then
        return row >= 6 and row < 12
    endif
    return row >= 10
endfunction

function Scene_Stage takes nothing returns nothing
    local integer c = 0
    local integer r
    local real x
    local real y
    if not ac_made then
        set ac_made = true
        loop
            exitwhen c > 11
            set r = 0
            loop
                exitwhen r > 8
                set x = (r - 4) * 44.0
                set y = (5.5 - c) * 44.0 + 2000.0
                if (c == 2 or c == 3 or c > 9) and r == 4 then
                    call AddSpecialEffect("under.mdx", x, y)
                endif
                call AddSpecialEffect("af" + I2S(c) + "_" + I2S(r) + ".mdx", x, y)
                set r = r + 1
            endloop
            set c = c + 1
        endloop
        set c = 0
        loop
            exitwhen c > 4
            set r = 0
            loop
                exitwhen r > 14 or (c > 0 and r > 13)
                set x = (c - 0.5) * 440.0
                set y = (7 - r) * 44.0
                if c == 2 then
                    set x = 0.0
                    set y = y - 2000.0
                elseif c == 3 then
                    set x = 0.0
                    set y = y + 1000.0
                elseif c == 4 then
                    set x = 0.0
                    set y = y - 1000.0
                endif
                if AC_Modulated(c, r) then
                    call AddSpecialEffect("under.mdx", x, y)
                endif
                set ac_effect = AddSpecialEffect("ac" + I2S(c) + "_" + I2S(r) + ".mdx", x, y)
                if c == 4 then
                    call BlzSetSpecialEffectAlpha(ac_effect, 128)
                endif
                set r = r + 1
            endloop
            set c = c + 1
        endloop
    endif
    call SetCameraField(CAMERA_FIELD_FARZ, 10000.0, 0.0)
    call SetCameraField(CAMERA_FIELD_ANGLE_OF_ATTACK, 270.0, 0.0)
    call SetCameraField(CAMERA_FIELD_TARGET_DISTANCE, 1400.0, 0.0)
    if ip_stage == 1 then
        call SetCameraPosition(0.0, 0.0)
    elseif ip_stage == 2 then
        call SetCameraPosition(0.0, -2000.0)
    elseif ip_stage == 4 then
        call SetCameraPosition(0.0, 1000.0)
    elseif ip_stage == 5 then
        call SetCameraPosition(0.0, -1000.0)
    else
        call SetCameraPosition(0.0, 2000.0)
    endif
endfunction

function Probe_Start takes nothing returns nothing
    call IP_Clean()
    call SuspendTimeOfDay(true)
    call FogEnable(false)
    call FogMaskEnable(false)
    call IP_Begin(40.0)
endfunction
