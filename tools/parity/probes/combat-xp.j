// Hero experience per kill in 1.29.2: creep kills by Hero level (creep XP falloff), enemy unit and enemy Hero kills,
// sharing between Heroes, and the range in which a kill by another unit still gives a Hero experience. One scenario
// every 0.6 s at the same spot: fresh Paladins (Player 0) at the given level, a paused victim, the kill
// (UnitDamageTarget for 100000), the Heroes' experience 0.3 s later, then everything removed. Lines:
//   x <n> <victim>/<victim level> killer=<hero level or footman> heroes=<count> dist=<hero distance> xp=<gain>...
// Splice into (4)LostTemple.w3m: python3 tools/oww.py parity tools/parity/probes/combat-xp.j --record
// globals
//     integer array cxp_vid
//     integer array cxp_vown
//     integer array cxp_vlvl
//     integer array cxp_klvl
//     integer array cxp_heroes
//     real array cxp_dist
//     integer cxp_n = 0
//     integer cxp_i = 0
//     unit array cxp_h
//     integer array cxp_xp0
//     unit cxp_victim = null
//     unit cxp_foot = null
//     string cxp_tag = ""
// endglobals

function CXP_Sc takes integer vid, integer vown, integer vlvl, integer klvl, integer heroes, real dist returns nothing
    set cxp_vid[cxp_n] = vid
    set cxp_vown[cxp_n] = vown
    set cxp_vlvl[cxp_n] = vlvl
    set cxp_klvl[cxp_n] = klvl
    set cxp_heroes[cxp_n] = heroes
    set cxp_dist[cxp_n] = dist
    set cxp_n = cxp_n + 1
endfunction

function CXP_Read takes nothing returns nothing
    local integer k = 0
    local string s = cxp_tag
    loop
        exitwhen k >= cxp_heroes[cxp_i]
        set s = s + " xp=" + I2S(GetHeroXP(cxp_h[k]) - cxp_xp0[k]) + "/lvl" + I2S(GetHeroLevel(cxp_h[k]))
        call RemoveUnit(cxp_h[k])
        set k = k + 1
    endloop
    call Preload("PROBE x " + I2S(cxp_i) + " " + s)
    call RemoveUnit(cxp_victim)
    if cxp_foot != null then
        call RemoveUnit(cxp_foot)
        set cxp_foot = null
    endif
    set cxp_i = cxp_i + 1
endfunction

function CXP_Step takes nothing returns nothing
    local integer i = cxp_i
    local integer k = 0
    local unit killer
    if i >= cxp_n then
        call PauseTimer(GetExpiredTimer())
        call Preload("PROBE done S end")
        call PreloadGenEnd("combat-xp.txt")
        return
    endif
    set cxp_victim = CreateUnit(Player(cxp_vown[i]), cxp_vid[i], -2000.0, -3000.0, 90.0)
    if cxp_vlvl[i] > 1 and IsHeroUnitId(cxp_vid[i]) then
        call SetHeroLevel(cxp_victim, cxp_vlvl[i], false)
    endif
    call PauseUnit(cxp_victim, true)
    loop
        exitwhen k >= cxp_heroes[i]
        set cxp_h[k] = CreateUnit(Player(0), 'Hpal', -2000.0 - cxp_dist[i] - 80.0 * k, -3000.0, 0.0)
        call PauseUnit(cxp_h[k], true)
        if cxp_klvl[i] > 1 then
            call SetHeroLevel(cxp_h[k], cxp_klvl[i], false)
        endif
        set cxp_xp0[k] = GetHeroXP(cxp_h[k])
        set k = k + 1
    endloop
    if cxp_dist[i] > 0.0 then
        set cxp_foot = CreateUnit(Player(0), 'hfoo', -2000.0, -2900.0, 270.0)
        set killer = cxp_foot
    else
        set killer = cxp_h[0]
    endif
    set cxp_tag = UnitId2String(cxp_vid[i]) + "/" + I2S(cxp_vlvl[i]) + " killer=" + I2S(cxp_klvl[i]) + " heroes=" + I2S(cxp_heroes[i]) + " dist=" + I2S(R2I(cxp_dist[i]))
    call UnitDamageTarget(killer, cxp_victim, 100000.0, true, false, ATTACK_TYPE_CHAOS, DAMAGE_TYPE_UNIVERSAL, WEAPON_TYPE_WHOKNOWS)
    call TimerStart(CreateTimer(), 0.3, false, function CXP_Read)
    set killer = null
endfunction

function Probe_Start takes nothing returns nothing
    local group g = CreateGroup()
    local unit u
    local integer h = 1
    local integer c
    local integer array creep
    local integer array clvl
    call GroupEnumUnitsInRect(g, GetWorldBounds(), null)
    loop
        set u = FirstOfGroup(g)
        exitwhen u == null
        call GroupRemoveUnit(g, u)
        call RemoveUnit(u)
    endloop
    call DestroyGroup(g)
    set u = null
    call PreloadGenClear()
    call PreloadGenStart()
    set creep[0] = 'nkob'
    set clvl[0] = 1
    set creep[1] = 'nftr'
    set clvl[1] = 2
    set creep[2] = 'nogr'
    set clvl[2] = 3
    set creep[3] = 'nfrl'
    set clvl[3] = 4
    set creep[4] = 'nogm'
    set clvl[4] = 5
    set creep[5] = 'nfor'
    set clvl[5] = 6
    set creep[6] = 'nbal'
    set clvl[6] = 8
    loop
        exitwhen h > 10
        set c = 0
        loop
            exitwhen c > 6
            call CXP_Sc(creep[c], PLAYER_NEUTRAL_AGGRESSIVE, clvl[c], h, 1, 0.0)
            set c = c + 1
        endloop
        call CXP_Sc('hpea', 1, 1, h, 1, 0.0)
        call CXP_Sc('hfoo', 1, 2, h, 1, 0.0)
        call CXP_Sc('hkni', 1, 4, h, 1, 0.0)
        call CXP_Sc('Hamg', 1, 1, h, 1, 0.0)
        call CXP_Sc('Hamg', 1, 5, h, 1, 0.0)
        call CXP_Sc('Hamg', 1, 10, h, 1, 0.0)
        if h == 1 then
            set h = 3
        elseif h == 3 then
            set h = 5
        elseif h == 5 then
            set h = 8
        else
            set h = h + 2
        endif
    endloop
    call CXP_Sc('hfoo', 1, 2, 1, 2, 0.0)
    call CXP_Sc('hfoo', 1, 2, 1, 3, 0.0)
    call CXP_Sc('nogm', PLAYER_NEUTRAL_AGGRESSIVE, 5, 1, 2, 0.0)
    call CXP_Sc('nogm', PLAYER_NEUTRAL_AGGRESSIVE, 5, 1, 4, 0.0)
    call CXP_Sc('hfoo', 1, 2, 1, 1, 300.0)
    call CXP_Sc('hfoo', 1, 2, 1, 1, 1000.0)
    call CXP_Sc('hfoo', 1, 2, 1, 1, 1150.0)
    call CXP_Sc('hfoo', 1, 2, 1, 1, 1250.0)
    call CXP_Sc('hfoo', 1, 2, 1, 1, 1400.0)
    call CXP_Sc('nogm', PLAYER_NEUTRAL_AGGRESSIVE, 5, 1, 1, 300.0)
    call CXP_Sc('nogm', PLAYER_NEUTRAL_AGGRESSIVE, 5, 5, 2, 300.0)
    call TimerStart(CreateTimer(), 0.6, true, function CXP_Step)
endfunction
