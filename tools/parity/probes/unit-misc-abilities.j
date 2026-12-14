//===========================================================================
// PROBE: ten non-hero unit abilities, each in its own corner of the map, all of player 0 with every research, against
// player 1 units with acquisition range 0 (the map's creeps are removed):
//   ward     - a Witch Doctor with its starting mana and one with 300 mana order healingward at 1 s; three wounded
//              Footmen (100 life) 150, 450 and 650 from the second ward; their life every second.
//   taunt    - three Footmen of player 1 attack a 5000-life Footman next to a Mountain Giant from 1 s; the Giant taunts
//              at 3 s; hits on the Footman and on the Giant before and after.
//   phase    - two Archers attack a Faerie Dragon (Phase Shift autocast by default); each hit's damage, mana, buff.
//   absorb   - a Destroyer (0 mana) absorbmana on a Necromancer with 200 mana at 1 s; both manas at 3 s.
//   devour   - a Kodo Beast devours a Footman at 1 s; the Footman's life, hidden and alive every 10 s.
//   cloud    - an Abomination stands beside a Footman; the Footman's Bapl and life at 2, 5, 10 and 20 s.
//   drums    - a Grunt beside a Kodo Beast and one 2000 away attack 5000-life Footmen for 15 s; hits and damage.
//   cannibal - a Ghoul at 100 life cannibalizes a Footman killed at 0.5 s; its life every second from 3 s.
//   spears   - a Wind Rider attacks a Footman until 6 s; the Footman's Bpoi and life at 6, 8, 10 and 14 s.
//   pillage  - a Grunt attacks a Farm for 15 s; player 0's gold before and after and the hits.
// `python3 tools/oww.py parity tools/parity/probes/unit-misc-abilities.j --record` splices it into (4)LostTemple.w3m.
//
// globals
//     integer um_tick = 0
//     unit um_wd1 = null
//     unit um_wd2 = null
//     unit array um_wf
//     unit um_giant = null
//     unit um_tvic = null
//     unit array um_tatk
//     integer um_thv = 0
//     integer um_thg = 0
//     unit um_fd = null
//     unit array um_fatk
//     integer um_fhits = 0
//     integer um_fbuff = 0
//     unit um_ds = null
//     unit um_nec = null
//     unit um_kodo = null
//     unit um_dfoot = null
//     unit um_abo = null
//     unit um_cfoot = null
//     unit array um_gr
//     unit array um_gv
//     integer array um_gh
//     real array um_gd
//     unit um_ghoul = null
//     unit um_corpse = null
//     unit um_wyv = null
//     unit um_sfoot = null
//     unit um_pgr = null
//     unit um_farm = null
//     integer um_phits = 0
//     integer um_gold0 = 0
// endglobals
//===========================================================================
function B2S takes boolean b returns string
    if b then
        return "1"
    endif
    return "0"
endfunction

function UM_P takes string s returns nothing
    call Preload("PROBE " + s + " t=" + I2S(um_tick))
endfunction

function UM_Foe takes integer id, real x, real y returns unit
    local unit u = CreateUnit(Player(1), id, x, y, 270.0)
    call SetUnitAcquireRange(u, 0.0)
    return u
endfunction

function UM_Mine takes integer id, real x, real y returns unit
    local unit u = CreateUnit(Player(0), id, x, y, 90.0)
    call SetUnitAcquireRange(u, 0.0)
    return u
endfunction

function UM_Damaged takes nothing returns nothing
    local unit v = GetTriggerUnit()
    local unit s = GetEventDamageSource()
    local integer i = 0
    if v == um_tvic then
        set um_thv = um_thv + 1
    elseif v == um_giant then
        set um_thg = um_thg + 1
    elseif v == um_fd then
        set um_fhits = um_fhits + 1
        if um_fhits <= 8 then
            call UM_P("phase hit=" + I2S(um_fhits) + " dmg=" + R2SW(GetEventDamage(), 1, 1) + " mana=" + R2SW(GetUnitState(um_fd, UNIT_STATE_MANA), 1, 0) + " buff=" + I2S(GetUnitAbilityLevel(um_fd, 'Bpsh')))
        endif
    elseif v == um_farm and s == um_pgr then
        set um_phits = um_phits + 1
    endif
    loop
        exitwhen i >= 2
        if v == um_gv[i] then
            set um_gh[i] = um_gh[i] + 1
            set um_gd[i] = um_gd[i] + GetEventDamage()
        endif
        set i = i + 1
    endloop
    set v = null
    set s = null
endfunction

function UM_CountWards takes nothing returns integer
    local group g = CreateGroup()
    local integer n = 0
    local unit u
    call GroupEnumUnitsOfPlayer(g, Player(0), null)
    loop
        set u = FirstOfGroup(g)
        exitwhen u == null
        if GetUnitTypeId(u) == 'ohwd' then
            set n = n + 1
        endif
        call GroupRemoveUnit(g, u)
    endloop
    call DestroyGroup(g)
    set g = null
    return n
endfunction

function UM_Tick takes nothing returns nothing
    local integer i = 0
    set um_tick = um_tick + 1
    if GetUnitAbilityLevel(um_fd, 'Bpsh') != um_fbuff then
        set um_fbuff = GetUnitAbilityLevel(um_fd, 'Bpsh')
        call UM_P("phase buff=" + I2S(um_fbuff) + " mana=" + R2SW(GetUnitState(um_fd, UNIT_STATE_MANA), 1, 0))
    endif
    if um_tick == 5 then
        call KillUnit(um_corpse)
    elseif um_tick == 10 then
        call UM_P("wd mana=" + R2SW(GetUnitState(um_wd1, UNIT_STATE_MANA), 1, 0) + "," + R2SW(GetUnitState(um_wd2, UNIT_STATE_MANA), 1, 0))
        call UM_P("ward low-order=" + B2S(IssuePointOrder(um_wd1, "healingward", GetUnitX(um_wd1), GetUnitY(um_wd1) + 200.0)))
        call UM_P("ward order=" + B2S(IssuePointOrder(um_wd2, "healingward", GetUnitX(um_wd2), GetUnitY(um_wd2) + 200.0)))
        loop
            exitwhen i >= 3
            call IssueTargetOrder(um_tatk[i], "attack", um_tvic)
            set i = i + 1
        endloop
        call IssueTargetOrder(um_fatk[0], "attack", um_fd)
        call IssueTargetOrder(um_fatk[1], "attack", um_fd)
        call UM_P("absorb order=" + B2S(IssueTargetOrder(um_ds, "absorbmana", um_nec)))
        call UM_P("devour order=" + B2S(IssueTargetOrder(um_kodo, "devour", um_dfoot)))
        call IssueTargetOrder(um_gr[0], "attack", um_gv[0])
        call IssueTargetOrder(um_gr[1], "attack", um_gv[1])
        call IssueTargetOrder(um_wyv, "attack", um_sfoot)
        set um_gold0 = GetPlayerState(Player(0), PLAYER_STATE_RESOURCE_GOLD)
        call IssueTargetOrder(um_pgr, "attack", um_farm)
    elseif um_tick == 30 then
        call UM_P("taunt before victim=" + I2S(um_thv) + " giant=" + I2S(um_thg))
        set um_thv = 0
        set um_thg = 0
        call UM_P("taunt order=" + B2S(IssueImmediateOrder(um_giant, "taunt")))
        call UM_P("absorb mana=" + R2SW(GetUnitState(um_ds, UNIT_STATE_MANA), 1, 0) + "," + R2SW(GetUnitState(um_nec, UNIT_STATE_MANA), 1, 0))
        call UM_P("wards=" + I2S(UM_CountWards()) + " wd mana=" + R2SW(GetUnitState(um_wd1, UNIT_STATE_MANA), 1, 0) + "," + R2SW(GetUnitState(um_wd2, UNIT_STATE_MANA), 1, 0))
        call UM_P("cannibal order=" + B2S(IssueImmediateOrder(um_ghoul, "cannibalize")))
    elseif um_tick == 60 then
        call IssueImmediateOrder(um_wyv, "stop")
    elseif um_tick == 80 then
        call UM_P("taunt after victim=" + I2S(um_thv) + " giant=" + I2S(um_thg))
    elseif um_tick == 130 then
        call UM_P("taunt late victim=" + I2S(um_thv) + " giant=" + I2S(um_thg))
    elseif um_tick == 160 then
        call UM_P("drums near hits=" + I2S(um_gh[0]) + " dmg=" + R2SW(um_gd[0], 1, 1) + " far hits=" + I2S(um_gh[1]) + " dmg=" + R2SW(um_gd[1], 1, 1))
        call UM_P("pillage hits=" + I2S(um_phits) + " gold=" + I2S(GetPlayerState(Player(0), PLAYER_STATE_RESOURCE_GOLD) - um_gold0) + " farm=" + R2SW(GetWidgetLife(um_farm), 1, 0))
        call IssueImmediateOrder(um_gr[0], "stop")
        call IssueImmediateOrder(um_gr[1], "stop")
        call IssueImmediateOrder(um_pgr, "stop")
    endif
    if um_tick >= 20 and um_tick <= 120 and ModuloInteger(um_tick, 10) == 0 then
        call UM_P("ward life=" + R2SW(GetWidgetLife(um_wf[0]), 1, 0) + "," + R2SW(GetWidgetLife(um_wf[1]), 1, 0) + "," + R2SW(GetWidgetLife(um_wf[2]), 1, 0))
    endif
    if um_tick >= 30 and um_tick <= 150 and ModuloInteger(um_tick, 10) == 0 then
        call UM_P("cannibal life=" + R2SW(GetWidgetLife(um_ghoul), 1, 0) + " corpse=" + B2S(GetUnitTypeId(um_corpse) != 0))
    endif
    if um_tick == 20 or um_tick == 50 or um_tick == 100 or um_tick == 200 then
        call UM_P("cloud buff=" + I2S(GetUnitAbilityLevel(um_cfoot, 'Bapl')) + " life=" + R2SW(GetWidgetLife(um_cfoot), 1, 1))
    endif
    if um_tick == 60 or um_tick == 80 or um_tick == 100 or um_tick == 140 then
        call UM_P("spears buff=" + I2S(GetUnitAbilityLevel(um_sfoot, 'Bpoi')) + I2S(GetUnitAbilityLevel(um_sfoot, 'Bpsd')) + " life=" + R2SW(GetWidgetLife(um_sfoot), 1, 1))
    endif
    if ModuloInteger(um_tick, 100) == 20 then
        call UM_P("devour life=" + R2SW(GetWidgetLife(um_dfoot), 1, 0) + " hidden=" + B2S(IsUnitHidden(um_dfoot)) + " alive=" + B2S(not IsUnitType(um_dfoot, UNIT_TYPE_DEAD)) + " kodo=" + I2S(GetUnitAbilityLevel(um_kodo, 'Bdig')) + I2S(GetUnitAbilityLevel(um_dfoot, 'Bdvv')))
    endif
    if um_tick == 720 then
        call Preload("PROBE done S end")
        call PreloadGenEnd("unit-misc-abilities.txt")
        call PauseTimer(GetExpiredTimer())
    endif
endfunction

function UM_Remove takes nothing returns nothing
    call RemoveUnit(GetEnumUnit())
endfunction

function Probe_Start takes nothing returns nothing
    local group g = CreateGroup()
    local trigger t = CreateTrigger()
    local integer i = 0
    call GroupEnumUnitsOfPlayer(g, Player(PLAYER_NEUTRAL_AGGRESSIVE), null)
    call ForGroup(g, function UM_Remove)
    call DestroyGroup(g)
    set g = null
    call PreloadGenClear()
    call PreloadGenStart()
    call SetFloatGameState(GAME_STATE_TIME_OF_DAY, 12.0)
    call SetTimeOfDayScale(0.0)
    call SetPlayerTechResearched(Player(0), 'Rowd', 2)
    call SetPlayerTechResearched(Player(0), 'Ruac', 1)
    call SetPlayerTechResearched(Player(0), 'Rupc', 1)
    call SetPlayerTechResearched(Player(0), 'Rovs', 1)
    call SetPlayerTechResearched(Player(0), 'Ropg', 1)
    call SetPlayerState(Player(0), PLAYER_STATE_RESOURCE_GOLD, 1000)
    // ward
    set um_wd1 = UM_Mine('odoc', -3000.0, -2400.0)
    set um_wd2 = UM_Mine('odoc', -2400.0, -2400.0)
    call SetUnitState(um_wd2, UNIT_STATE_MANA, 300.0)
    set um_wf[0] = UM_Mine('hfoo', -2400.0, -2050.0)
    set um_wf[1] = UM_Mine('hfoo', -2400.0, -1750.0)
    set um_wf[2] = UM_Mine('hfoo', -2400.0, -1550.0)
    call SetWidgetLife(um_wf[0], 100.0)
    call SetWidgetLife(um_wf[1], 100.0)
    call SetWidgetLife(um_wf[2], 100.0)
    // taunt
    set um_giant = UM_Mine('emtg', -1500.0, -2400.0)
    call BlzSetUnitMaxHP(um_giant, 5000)
    call SetWidgetLife(um_giant, 5000.0)
    set um_tvic = UM_Mine('hfoo', -1500.0, -2200.0)
    call BlzSetUnitMaxHP(um_tvic, 5000)
    call SetWidgetLife(um_tvic, 5000.0)
    loop
        exitwhen i >= 3
        set um_tatk[i] = UM_Foe('hfoo', -1650.0 + I2R(i) * 150.0, -1950.0)
        set i = i + 1
    endloop
    // phase
    set um_fd = UM_Mine('efdr', -500.0, -2400.0)
    set um_fatk[0] = UM_Foe('earc', -650.0, -2000.0)
    set um_fatk[1] = UM_Foe('earc', -350.0, -2000.0)
    // absorb
    set um_ds = UM_Mine('ubsp', 600.0, -2400.0)
    call SetUnitState(um_ds, UNIT_STATE_MANA, 0.0)
    set um_nec = UM_Mine('unec', 600.0, -2100.0)
    call SetUnitState(um_nec, UNIT_STATE_MANA, 200.0)
    call IssueImmediateOrder(um_nec, "raisedeadoff")
    // devour
    set um_kodo = UM_Mine('okod', 1600.0, -2400.0)
    set um_dfoot = UM_Foe('hfoo', 1600.0, -2250.0)
    // cloud
    set um_abo = UM_Mine('uabo', 2600.0, -2400.0)
    set um_cfoot = UM_Foe('hfoo', 2600.0, -2300.0)
    // drums
    set um_gr[0] = UM_Mine('ogru', -3000.0, -800.0)
    set um_gv[0] = UM_Foe('hfoo', -3000.0, -650.0)
    set um_gr[1] = UM_Mine('ogru', -1000.0, -800.0)
    set um_gv[1] = UM_Foe('hfoo', -1000.0, -650.0)
    call UM_Mine('okod', -3150.0, -900.0)
    set i = 0
    loop
        exitwhen i >= 2
        call BlzSetUnitMaxHP(um_gv[i], 5000)
        call SetWidgetLife(um_gv[i], 5000.0)
        set um_gh[i] = 0
        set um_gd[i] = 0.0
        call TriggerRegisterUnitEvent(t, um_gv[i], EVENT_UNIT_DAMAGED)
        set i = i + 1
    endloop
    // cannibal
    set um_ghoul = UM_Mine('ugho', 600.0, -800.0)
    call SetWidgetLife(um_ghoul, 100.0)
    set um_corpse = UM_Foe('hfoo', 650.0, -800.0)
    // spears
    set um_wyv = UM_Mine('owyv', 1600.0, -900.0)
    set um_sfoot = UM_Foe('hfoo', 1600.0, -600.0)
    // pillage
    set um_pgr = UM_Mine('ogru', 2600.0, -900.0)
    set um_farm = CreateUnit(Player(1), 'hhou', 2600.0, -600.0, 270.0)
    call TriggerRegisterUnitEvent(t, um_tvic, EVENT_UNIT_DAMAGED)
    call TriggerRegisterUnitEvent(t, um_giant, EVENT_UNIT_DAMAGED)
    call TriggerRegisterUnitEvent(t, um_fd, EVENT_UNIT_DAMAGED)
    call TriggerRegisterUnitEvent(t, um_farm, EVENT_UNIT_DAMAGED)
    call TriggerAddAction(t, function UM_Damaged)
    set t = null
    call TimerStart(CreateTimer(), 0.1, true, function UM_Tick)
endfunction
