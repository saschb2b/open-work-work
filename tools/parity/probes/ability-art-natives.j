// #2017: the ability getters and effect constructors that take a string find nothing in 1.29.2, whatever the string;
// their rawcode forms are the positive control. Also which entry of an art list an index outside it reads.
// Run: python3 tools/oww.py parity ability-art-natives --ensure
// globals
//     integer probe_n = 0
// endglobals
function Probe_S takes string what, string s returns nothing
    if s == null then
        call Preload("PROBE " + what + " = null")
    else
        call Preload("PROBE " + what + " = [" + s + "]")
    endif
endfunction
function Probe_E takes string what, effect e returns nothing
    if e == null then
        call Preload("PROBE " + what + " = null effect")
    else
        call Preload("PROBE " + what + " = an effect")
    endif
endfunction
function Probe_List takes string what, integer id, effecttype t returns nothing
    local integer i = -2
    loop
        exitwhen i > 4
        call Probe_S(what + " " + I2S(i), GetAbilityEffectById(id, t, i))
        set i = i + 1
    endloop
    call Probe_S(what + " 999", GetAbilityEffectById(id, t, 999))
endfunction
function Probe_String takes string s, unit u returns nothing
    call Probe_S("GetAbilitySound effect " + s, GetAbilitySound(s, SOUND_TYPE_EFFECT))
    call Probe_S("GetAbilitySound looped " + s, GetAbilitySound(s, SOUND_TYPE_EFFECT_LOOPED))
    call Probe_S("GetAbilityEffect target " + s, GetAbilityEffect(s, EFFECT_TYPE_TARGET, 0))
    call Probe_S("GetAbilityEffect missile " + s, GetAbilityEffect(s, EFFECT_TYPE_MISSILE, 0))
    call Probe_E("AddSpellEffect " + s, AddSpellEffect(s, EFFECT_TYPE_TARGET, 0.0, 0.0))
    call Probe_E("AddSpellEffectLoc " + s, AddSpellEffectLoc(s, EFFECT_TYPE_TARGET, Location(0.0, 0.0)))
    call Probe_E("AddSpellEffectTarget " + s, AddSpellEffectTarget(s, EFFECT_TYPE_TARGET, u, "origin"))
    call Preload("PROBE AbilityId " + s + " = " + I2S(AbilityId(s)))
endfunction
function Probe_Main takes nothing returns nothing
    local unit u = CreateUnit(Player(0), 'hfoo', 0.0, 0.0, 0.0)
    call Probe_S("GetAbilitySoundById ANst", GetAbilitySoundById('ANst', SOUND_TYPE_EFFECT))
    call Probe_E("AddSpellEffectById AHhb", AddSpellEffectById('AHhb', EFFECT_TYPE_TARGET, 0.0, 0.0))
    call Probe_E("AddSpellEffectByIdLoc AHhb", AddSpellEffectByIdLoc('AHhb', EFFECT_TYPE_TARGET, Location(0.0, 0.0)))
    call Probe_E("AddSpellEffectTargetById AHhb", AddSpellEffectTargetById('AHhb', EFFECT_TYPE_TARGET, u, "origin"))
    call Probe_E("AddSpellEffectById AHhb without a missile", AddSpellEffectById('AHhb', EFFECT_TYPE_MISSILE, 0.0, 0.0))
    call Probe_E("AddSpellEffectById ZqXz", AddSpellEffectById('ZqXz', EFFECT_TYPE_TARGET, 0.0, 0.0))
    call Probe_S("AbilityId2String AHhb", AbilityId2String('AHhb'))
    call Probe_String("ANst", u)
    call Probe_String("AHhb", u)
    call Probe_String("AHtb", u)
    call Probe_String("holybolt", u)
    call Probe_String("ZqXz", u)
    call Probe_String("x", u)
    call Probe_String("", u)
    call Probe_List("special AHfs", 'AHfs', EFFECT_TYPE_SPECIAL)
    call Probe_List("lightning AHdr", 'AHdr', EFFECT_TYPE_LIGHTNING)
    call Probe_List("target BUts", 'BUts', EFFECT_TYPE_TARGET)
    call Probe_List("target AHhb", 'AHhb', EFFECT_TYPE_TARGET)
    call Probe_S("missile AHhb 0", GetAbilityEffectById('AHhb', EFFECT_TYPE_MISSILE, 0))
    call Probe_S("missile AHhb 1", GetAbilityEffectById('AHhb', EFFECT_TYPE_MISSILE, 1))
    call Probe_S("lightning AHhb 0", GetAbilityEffectById('AHhb', EFFECT_TYPE_LIGHTNING, 0))
    call Probe_S("target ZqXz 0", GetAbilityEffectById('ZqXz', EFFECT_TYPE_TARGET, 0))
    call Preload("PROBE done S end")
    call PreloadGenEnd("ability-art-natives.txt")
endfunction
function Probe_Start takes nothing returns nothing
    call PreloadGenClear()
    call PreloadGenStart()
    call TimerStart(CreateTimer(), 1.0, false, function Probe_Main)
endfunction
