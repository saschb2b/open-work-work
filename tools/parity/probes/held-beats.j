//===========================================================================
// PROBE (#3114): the repeated damage held-ticks.j leaves out, and how soon after a hit a pause stops the next one.
// Needs open flat ground of 9000 by 6000 around the middle: run it on an empty map (docs/retail-measurement.md, "A probe
// map") with --stock. Twelve cells at a time, 16 s each. A cell's target is paused for 5 s, a set delay after its second
// hit (or at 5 s when fewer came).
// Rows: effect, delay | hits before the pause | hits while paused, as seconds since the pause began = amount | the first
// four after it, as seconds since the pause ended | buffs UnitCountBuffsEx counts 0.05 s after the second hit, and which
// of the known ones it has then | how long that buff stayed after the last hit, the source being removed at 14 s.
// globals
//     unit array hb_target
//     unit array hb_caster
//     string array hb_name
//     string array hb_held
//     string array hb_later
//     real array hb_delay
//     real array hb_pause
//     real array hb_free
//     real array hb_hit2
//     integer array hb_before
//     integer array hb_during
//     integer array hb_after
//     integer array hb_buffs
//     integer array hb_mark
//     string array hb_marks
//     real array hb_last
//     real array hb_gone
//     unit array hb_source
//     unit hb_carrier = null
//     timer hb_clock = null
//     trigger hb_hits = null
//     integer hb_wave = 0
// endglobals
//===========================================================================
function HB_Now takes nothing returns real
    return TimerGetElapsed(hb_clock)
endfunction

function HB_X takes integer i returns real
    return -3600.0 + 2400.0 * I2R(ModuloInteger(i, 4))
endfunction

function HB_Y takes integer i returns real
    return -2200.0 + 2200.0 * I2R(i / 4)
endfunction

function HB_Hit takes nothing returns nothing
    local unit u = GetTriggerUnit()
    local integer i = 0
    loop
        exitwhen i > 11 or u == hb_target[i]
        set i = i + 1
    endloop
    set u = null
    if i > 11 then
        return
    endif
    set hb_last[i] = HB_Now()
    if hb_pause[i] == 0.0 then
        set hb_before[i] = hb_before[i] + 1
        if hb_before[i] == 2 then
            set hb_hit2[i] = HB_Now()
        endif
    elseif hb_free[i] == 0.0 then
        set hb_during[i] = hb_during[i] + 1
        if hb_during[i] <= 8 then
            set hb_held[i] = hb_held[i] + " " + R2SW(HB_Now() - hb_pause[i], 1, 2) + "=" + R2SW(GetEventDamage(), 1, 1)
        endif
    else
        set hb_after[i] = hb_after[i] + 1
        if hb_after[i] <= 4 then
            set hb_later[i] = hb_later[i] + " " + R2SW(HB_Now() - hb_free[i], 1, 2) + "=" + R2SW(GetEventDamage(), 1, 1)
        endif
    endif
endfunction

function HB_Mark takes integer i, integer id, string name returns nothing
    if GetUnitAbilityLevel(hb_target[i], id) > 0 then
        set hb_mark[i] = id
        set hb_marks[i] = hb_marks[i] + " " + name
    endif
endfunction

function HB_Marks takes integer i returns nothing
    call HB_Mark(i, 'BEim', "BEim")
    call HB_Mark(i, 'BEia', "BEia")
    call HB_Mark(i, 'BNpi', "BNpi")
    call HB_Mark(i, 'BIcf', "BIcf")
    call HB_Mark(i, 'BOww', "BOww")
    call HB_Mark(i, 'BOwd', "BOwd")
    call HB_Mark(i, 'Blsh', "Blsh")
    call HB_Mark(i, 'Blsa', "Blsa")
    call HB_Mark(i, 'Bliq', "Bliq")
    call HB_Mark(i, 'Bbof', "Bbof")
    call HB_Mark(i, 'BNbf', "BNbf")
    call HB_Mark(i, 'BNdh', "BNdh")
    call HB_Mark(i, 'BOeq', "BOeq")
    call HB_Mark(i, 'BOea', "BOea")
endfunction

function HB_Poll takes nothing returns nothing
    local integer i = 0
    local real now = HB_Now()
    loop
        exitwhen i > 11
        if hb_target[i] != null then
            if hb_buffs[i] < 0 and hb_hit2[i] > 0.0 and now >= hb_hit2[i] + 0.05 then
                set hb_buffs[i] = UnitCountBuffsEx(hb_target[i], true, true, false, false, false, false, false)
                call HB_Marks(i)
            endif
            if now >= 14.0 and hb_source[i] != null then
                call RemoveUnit(hb_source[i])
                set hb_source[i] = null
            endif
            if now >= 14.0 and hb_gone[i] == 0.0 and hb_mark[i] != 0 and GetUnitAbilityLevel(hb_target[i], hb_mark[i]) == 0 then
                set hb_gone[i] = now - hb_last[i]
            endif
            if hb_pause[i] == 0.0 then
                if (hb_hit2[i] > 0.0 and now >= hb_hit2[i] + hb_delay[i]) or now >= 5.0 then
                    call PauseUnit(hb_target[i], true)
                    set hb_pause[i] = now
                endif
            elseif hb_free[i] == 0.0 and now >= hb_pause[i] + 5.0 then
                call PauseUnit(hb_target[i], false)
                set hb_free[i] = now
            endif
        endif
        set i = i + 1
    endloop
endfunction

function HB_Target takes integer i, string name, real delay, integer id, integer owner returns nothing
    set hb_name[i] = name
    set hb_delay[i] = delay
    set hb_held[i] = ""
    set hb_later[i] = ""
    set hb_pause[i] = 0.0
    set hb_free[i] = 0.0
    set hb_hit2[i] = 0.0
    set hb_before[i] = 0
    set hb_during[i] = 0
    set hb_after[i] = 0
    set hb_buffs[i] = -1
    set hb_mark[i] = 0
    set hb_marks[i] = ""
    set hb_gone[i] = 0.0
    set hb_source[i] = null
    set hb_target[i] = CreateUnit(Player(owner), id, HB_X(i), HB_Y(i), 270.0)
    if not IsUnitType(hb_target[i], UNIT_TYPE_STRUCTURE) then
        call UnitAddAbility(hb_target[i], 'Abun')
        call SetUnitAcquireRange(hb_target[i], 0.0)
        call IssueImmediateOrder(hb_target[i], "holdposition")
    endif
    call TriggerRegisterUnitEvent(hb_hits, hb_target[i], EVENT_UNIT_DAMAGED)
endfunction

function HB_Caster takes integer i, integer id, real gap, integer skill returns unit
    local unit u = CreateUnit(Player(0), id, HB_X(i) + gap, HB_Y(i), 180.0)
    call SetUnitAcquireRange(u, 0.0)
    if IsUnitType(u, UNIT_TYPE_HERO) then
        call SetHeroLevel(u, 6, false)
        call SelectHeroSkill(u, skill)
    elseif skill != 0 then
        call UnitAddAbility(u, skill)
    endif
    call SetUnitState(u, UNIT_STATE_MANA, 1000.0)
    set hb_caster[i] = u
    set hb_source[i] = u
    set u = null
    return hb_caster[i]
endfunction

function HB_Immolation takes integer i, real delay returns nothing
    call HB_Target(i, "Immolation", delay, 'hkni', 1)
    call HB_Caster(i, 'Edem', 130.0, 'AEim')
    call UnitAddAbility(hb_caster[i], 'Abun')
    call IssueImmediateOrder(hb_caster[i], "immolation")
endfunction

// Lightning Shield on a unit of the caster's side 100 from the target; the carrier is paused when `carrier` is set.
function HB_Shield takes integer i, boolean carrier returns nothing
    local unit u = CreateUnit(Player(0), 'hfoo', HB_X(i) + 100.0, HB_Y(i), 180.0)
    call UnitAddAbility(u, 'Abun')
    call IssueImmediateOrder(u, "holdposition")
    call HB_Target(i, "Lightning Shield", 0.2, 'hkni', 1)
    call HB_Caster(i, 'oshm', 450.0, 0)
    call UnitAddAbility(hb_caster[i], 'ACls')
    call UnitAddAbility(hb_caster[i], 'Abun')
    call IssueTargetOrder(hb_caster[i], "lightningshield", u)
    set hb_source[i] = u
    if carrier then
        set hb_name[i] = "Lightning Shield, carrier paused from 3 s"
        set hb_delay[i] = 9.0
        set hb_carrier = u
    endif
    set u = null
endfunction

function HB_Third takes nothing returns nothing
    call DestroyTimer(GetExpiredTimer())
    if hb_wave == 0 then
        call PauseUnit(hb_carrier, true)
    else
        call IssuePointOrder(hb_caster[1], "breathoffire", HB_X(1), HB_Y(1))
    endif
endfunction

function HB_Start takes nothing returns nothing
    call DestroyTimer(GetExpiredTimer())
    call TimerStart(hb_clock, 1000.0, false, null)
    if hb_wave == 0 then
        call HB_Immolation(0, 0.05)
        call HB_Immolation(1, 0.25)
        call HB_Immolation(2, 0.45)
        call HB_Immolation(3, 0.65)
        call HB_Immolation(4, 0.85)
        call HB_Target(5, "Permanent Immolation", 0.25, 'hkni', 1)
        call HB_Caster(5, 'hfoo', 130.0, 'ANpi')
        call UnitAddAbility(hb_caster[5], 'Abun')
        call HB_Target(6, "Permanent Immolation", 0.85, 'hkni', 1)
        call HB_Caster(6, 'hfoo', 130.0, 'ANpi')
        call UnitAddAbility(hb_caster[6], 'Abun')
        call HB_Target(7, "Cloak of Flames", 0.25, 'hkni', 1)
        call HB_Caster(7, 'Hpal', 100.0, 'AHhb')
        call UnitAddAbility(hb_caster[7], 'Abun')
        call UnitAddItemById(hb_caster[7], 'clfm')
        call HB_Target(8, "Bladestorm", 0.1, 'hkni', 1)
        call HB_Caster(8, 'Obla', 120.0, 'AOww')
        call UnitAddAbility(hb_caster[8], 'Abun')
        call IssueImmediateOrder(hb_caster[8], "whirlwind")
        call HB_Shield(9, false)
        call HB_Target(10, "Liquid Fire", 0.25, 'hhou', 1)
        call HB_Caster(10, 'otbr', 400.0, 'Aliq')
        call SetPlayerTechResearched(Player(0), 'Rolf', 1)
        call IssueTargetOrder(hb_caster[10], "attack", hb_target[10])
        call HB_Shield(11, true)
    else
        call HB_Target(0, "Burning Oil", 0.25, 'hkni', 1)
        call SetPlayerTechResearched(Player(0), 'Robf', 1)
        call HB_Caster(0, 'ocat', 700.0, 0)
        call IssueTargetOrder(hb_caster[0], "attack", hb_target[0])
        call HB_Target(1, "Breath of Fire after Drunken Haze", 0.25, 'hkni', 1)
        call HB_Caster(1, 'Npbm', 300.0, 'ANdh')
        call SelectHeroSkill(hb_caster[1], 'ANbf')
        call UnitAddAbility(hb_caster[1], 'Abun')
        call IssueTargetOrder(hb_caster[1], "drunkenhaze", hb_target[1])
        call HB_Target(2, "Earthquake", 0.25, 'hhou', 1)
        call HB_Caster(2, 'Ofar', 500.0, 'AOeq')
        call IssuePointOrder(hb_caster[2], "earthquake", HB_X(2), HB_Y(2))
        call HB_Target(3, "Stampede", 0.25, 'hkni', 1)
        call HB_Caster(3, 'Nbst', 500.0, 'ANst')
        call IssuePointOrder(hb_caster[3], "stampede", HB_X(3), HB_Y(3))
        call HB_Target(4, "Permanent Immolation", 0.05, 'hkni', 1)
        call HB_Caster(4, 'hfoo', 130.0, 'ANpi')
        call UnitAddAbility(hb_caster[4], 'Abun')
        call HB_Target(5, "two Immolations", 0.05, 'hkni', 1)
        call HB_Caster(5, 'Edem', 130.0, 'AEim')
        call UnitAddAbility(hb_caster[5], 'Abun')
        call IssueImmediateOrder(hb_caster[5], "immolation")
        call HB_Caster(5, 'Edem', -130.0, 'AEim')
        call UnitAddAbility(hb_caster[5], 'Abun')
        call IssueImmediateOrder(hb_caster[5], "immolation")
    endif
    call TimerStart(CreateTimer(), 3.0, false, function HB_Third)
endfunction

function HB_End takes nothing returns nothing
    local integer i = 0
    local group g = CreateGroup()
    local unit u
    loop
        exitwhen i > 11
        if hb_target[i] != null then
            call Preload("PROBE " + hb_name[i] + " +" + R2SW(hb_delay[i], 1, 2) + " | " + I2S(hb_before[i]) + " | " + I2S(hb_during[i]) + ":" + hb_held[i] + " | " + I2S(hb_after[i]) + ":" + hb_later[i] + " | buffs " + I2S(hb_buffs[i]) + hb_marks[i] + " | " + R2SW(hb_gone[i], 1, 2))
            set hb_target[i] = null
        endif
        set i = i + 1
    endloop
    set hb_wave = hb_wave + 1
    if hb_wave > 1 then
        call DestroyTimer(GetExpiredTimer())
        call Preload("PROBE done S end")
        call PreloadGenEnd("held-beats.txt")
        return
    endif
    call GroupEnumUnitsInRect(g, bj_mapInitialPlayableArea, null)
    loop
        set u = FirstOfGroup(g)
        exitwhen u == null
        call GroupRemoveUnit(g, u)
        call RemoveUnit(u)
    endloop
    call DestroyGroup(g)
    set g = null
    call TimerStart(CreateTimer(), 1.0, false, function HB_Start)
endfunction

function Probe_Start takes nothing returns nothing
    call FogEnable(false)
    call FogMaskEnable(false)
    call SetPlayerAllianceStateBJ(Player(0), Player(1), bj_ALLIANCE_UNALLIED)
    call SetPlayerAllianceStateBJ(Player(1), Player(0), bj_ALLIANCE_UNALLIED)
    call PreloadGenClear()
    call PreloadGenStart()
    set hb_clock = CreateTimer()
    set hb_hits = CreateTrigger()
    call TriggerAddAction(hb_hits, function HB_Hit)
    call TimerStart(CreateTimer(), 0.01, true, function HB_Poll)
    call TimerStart(CreateTimer(), 1.0, false, function HB_Start)
    call TimerStart(CreateTimer(), 18.0, true, function HB_End)
endfunction
