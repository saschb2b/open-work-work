// PROBE (#3349, #3080, #3350): where Mirror Image sets its images down by the hero's facing, which units enter a region for
// them, and what a removed caster does to its illusions.
// Eight Blademasters stand at (0, 0) of their own place. Rows "spots": the rank, the facing at the cast, the hero's place
// 2.5 s later, then each image's in the order in which they entered. Rows "events": the seconds since the order at which each
// illusion entered the map's region (e, h if it was hidden, with its place), its summon event came (s) and it was gone (g).
// Rows "remove": at 5 s the caster is removed (or killed); the seconds from then at which each illusion died (d, with its
// killer) and was gone (g), "stays" if it lived 3 s on.
// Run: tools/oww.py parity image-spots --ensure --timeout 200
//
// globals
//     timer ims_clock = null
//     unit array ims_hero
//     unit array ims_img
//     integer array ims_of
//     real array ims_x
//     real array ims_y
//     real array ims_start
//     string array ims_name
//     string array ims_log
//     string array ims_fate
//     boolean array ims_gone
//     integer ims_n = 0
//     integer ims_images = 0
//     integer ims_heroes = 0
//     real ims_cut = 0.0
// endglobals

function IMS_Clear takes nothing returns nothing
    call RemoveUnit(GetEnumUnit())
endfunction

function IMS_B takes boolean b returns string
    if b then
        return "true"
    endif
    return "false"
endfunction

function IMS_End takes nothing returns nothing
    call Preload("PROBE done S end")
    call PreloadGenEnd("image-spots.txt")
endfunction

function IMS_Off takes real v returns string
    return I2S(R2I(v + 10000.5) - 10000)
endfunction

function IMS_Owner takes unit u returns integer
    local integer i = 1
    local integer best = 0
    local real d
    local real least = 1000.0
    loop
        exitwhen i > ims_n
        set d = SquareRoot((GetUnitX(u) - ims_x[i]) * (GetUnitX(u) - ims_x[i]) + (GetUnitY(u) - ims_y[i]) * (GetUnitY(u) - ims_y[i]))
        if d < least then
            set least = d
            set best = i
        endif
        set i = i + 1
    endloop
    return best
endfunction

function IMS_Index takes unit u returns integer
    local integer i = 1
    loop
        exitwhen i > ims_images
        if ims_img[i] == u then
            return i
        endif
        set i = i + 1
    endloop
    return 0
endfunction

function IMS_Enter takes nothing returns nothing
    local unit u = GetTriggerUnit()
    local integer i
    if not IsUnitIllusion(u) then
        return
    endif
    set i = IMS_Owner(u)
    set ims_images = ims_images + 1
    set ims_img[ims_images] = u
    set ims_of[ims_images] = i
    set ims_fate[ims_images] = ""
    set ims_log[i] = ims_log[i] + " e" + I2S(ims_images) + "=" + R2SW(TimerGetElapsed(ims_clock) - ims_start[i], 1, 2)
    if IsUnitHidden(u) then
        set ims_log[i] = ims_log[i] + "h"
    endif
    set ims_log[i] = ims_log[i] + "(" + IMS_Off(GetUnitX(u) - ims_x[i]) + "," + IMS_Off(GetUnitY(u) - ims_y[i]) + ")"
endfunction

function IMS_Summon takes nothing returns nothing
    local unit u = GetSummonedUnit()
    local integer i = IMS_Owner(u)
    set ims_log[i] = ims_log[i] + " s" + I2S(IMS_Index(u)) + "=" + R2SW(TimerGetElapsed(ims_clock) - ims_start[i], 1, 2)
endfunction

function IMS_Died takes nothing returns nothing
    local integer k = IMS_Index(GetTriggerUnit())
    if k > 0 then
        set ims_fate[k] = ims_fate[k] + " d" + R2SW(TimerGetElapsed(ims_clock) - ims_cut, 1, 1)
        if GetKillingUnit() != null then
            set ims_fate[k] = ims_fate[k] + "k"
        endif
    endif
endfunction

function IMS_Look takes nothing returns nothing
    local integer k = 1
    local real now = TimerGetElapsed(ims_clock)
    loop
        exitwhen k > ims_images
        if not ims_gone[k] and GetUnitTypeId(ims_img[k]) == 0 then
            set ims_gone[k] = true
            if ims_cut == 0.0 then
                set ims_log[ims_of[k]] = ims_log[ims_of[k]] + " g" + I2S(k) + "=" + R2SW(now - ims_start[ims_of[k]], 1, 1)
            else
                set ims_fate[k] = ims_fate[k] + " g" + R2SW(now - ims_cut, 1, 1)
            endif
        endif
        set k = k + 1
    endloop
endfunction

function IMS_Hero takes integer level, real facing returns nothing
    set ims_n = ims_n + 1
    set ims_x[ims_n] = 128.0 * R2I(GetStartLocationX(0) / 128.0) - 1536.0 + 768.0 * ModuloInteger(ims_n, 5)
    set ims_y[ims_n] = 128.0 * R2I(GetStartLocationY(0) / 128.0) - 128.0 - 768.0 * (ims_n / 5)
    set ims_hero[ims_n] = CreateUnit(Player(0), 'Obla', ims_x[ims_n], ims_y[ims_n], facing)
    call SetHeroLevel(ims_hero[ims_n], 6, false)
    call SelectHeroSkill(ims_hero[ims_n], 'AOmi')
    if level > 1 then
        call SelectHeroSkill(ims_hero[ims_n], 'AOmi')
    endif
    call SetUnitState(ims_hero[ims_n], UNIT_STATE_MANA, 500.0)
    call UnitRemoveAbility(ims_hero[ims_n], 'Aatk')
    set ims_name[ims_n] = "rank " + I2S(level) + " facing " + I2S(R2I(facing))
    set ims_log[ims_n] = ""
endfunction

function IMS_Wand takes string name returns nothing
    set ims_n = ims_n + 1
    set ims_x[ims_n] = 128.0 * R2I(GetStartLocationX(0) / 128.0) - 1536.0 + 768.0 * ModuloInteger(ims_n, 5)
    set ims_y[ims_n] = 128.0 * R2I(GetStartLocationY(0) / 128.0) - 128.0 - 768.0 * (ims_n / 5)
    set ims_hero[ims_n] = CreateUnit(Player(0), 'Hpal', ims_x[ims_n] - 200.0, ims_y[ims_n], 0.0)
    set ims_hero[ims_n + 20] = CreateUnit(Player(0), 'hfoo', ims_x[ims_n], ims_y[ims_n], 0.0)
    call UnitAddItemById(ims_hero[ims_n], 'will')
    set ims_name[ims_n] = name
    set ims_log[ims_n] = ""
endfunction

function IMS_Rows takes nothing returns nothing
    local integer i = 1
    local integer k
    local string s
    loop
        exitwhen i > ims_n
        set k = 1
        set s = "PROBE remove " + ims_name[i] + " |"
        loop
            exitwhen k > ims_images
            if ims_of[k] == i and ims_fate[k] == "" and not ims_gone[k] then
                set s = s + " stays"
            elseif ims_of[k] == i and ims_fate[k] != "" then
                set s = s + ims_fate[k]
            endif
            set k = k + 1
        endloop
        call Preload(s)
        set i = i + 1
    endloop
    call IMS_End()
endfunction

function IMS_Remove takes nothing returns nothing
    set ims_cut = TimerGetElapsed(ims_clock)
    call RemoveUnit(ims_hero[1])
    call RemoveUnit(ims_hero[5])
    call KillUnit(ims_hero[2])
    call RemoveUnit(ims_hero[ims_heroes + 1])
    call RemoveUnit(ims_hero[ims_heroes + 22])
    call KillUnit(ims_hero[ims_heroes + 23])
endfunction

function IMS_Spots takes nothing returns nothing
    local integer i = 1
    local integer k
    local string s
    loop
        exitwhen i > ims_n
        set s = "PROBE spots " + ims_name[i] + " | " + IMS_Off(GetUnitX(ims_hero[i]) - ims_x[i]) + "," + IMS_Off(GetUnitY(ims_hero[i]) - ims_y[i]) + " |"
        set k = 1
        loop
            exitwhen k > ims_images
            if ims_of[k] == i and not ims_gone[k] then
                set s = s + " " + IMS_Off(GetUnitX(ims_img[k]) - ims_x[i]) + "," + IMS_Off(GetUnitY(ims_img[k]) - ims_y[i])
            endif
            set k = k + 1
        endloop
        call Preload(s)
        call Preload("PROBE events " + ims_name[i] + " |" + ims_log[i])
        set i = i + 1
    endloop
endfunction

function IMS_Go takes nothing returns nothing
    local integer i = 1
    call TimerStart(ims_clock, 100.0, false, null)
    loop
        exitwhen i > ims_n
        set ims_start[i] = 0.0
        if i <= ims_heroes then
            call IssueImmediateOrder(ims_hero[i], "mirrorimage")
        else
            call UnitUseItemTarget(ims_hero[i], UnitItemInSlot(ims_hero[i], 0), ims_hero[i + 20])
        endif
        set i = i + 1
    endloop
    call TimerStart(CreateTimer(), 0.1, true, function IMS_Look)
    call TimerStart(CreateTimer(), 3.0, false, function IMS_Spots)
    call TimerStart(CreateTimer(), 5.0, false, function IMS_Remove)
    call TimerStart(CreateTimer(), 8.0, false, function IMS_Rows)
endfunction

function IMS_Run takes nothing returns nothing
    local trigger t = CreateTrigger()
    local region r = CreateRegion()
    set ims_clock = CreateTimer()
    call IMS_Hero(1, 0.0)
    call IMS_Hero(1, 45.0)
    call IMS_Hero(1, 90.0)
    call IMS_Hero(1, 180.0)
    call IMS_Hero(2, 0.0)
    call IMS_Hero(2, 45.0)
    call IMS_Hero(2, 90.0)
    call IMS_Hero(2, 270.0)
    set ims_heroes = ims_n
    call IMS_Wand("wand, its bearer")
    call IMS_Wand("wand, the footman")
    call IMS_Wand("wand, the footman killed")
    call RegionAddRect(r, bj_mapInitialPlayableArea)
    call TriggerRegisterEnterRegion(t, r, null)
    call TriggerAddAction(t, function IMS_Enter)
    set t = CreateTrigger()
    call TriggerRegisterPlayerUnitEvent(t, Player(0), EVENT_PLAYER_UNIT_SUMMON, null)
    call TriggerAddAction(t, function IMS_Summon)
    set t = CreateTrigger()
    call TriggerRegisterPlayerUnitEvent(t, Player(0), EVENT_PLAYER_UNIT_DEATH, null)
    call TriggerAddAction(t, function IMS_Died)
    call TimerStart(CreateTimer(), 0.8, false, function IMS_Go)
endfunction

function Probe_Start takes nothing returns nothing
    local group g = CreateGroup()
    local trigger t = CreateTrigger()
    call GroupEnumUnitsInRect(g, bj_mapInitialPlayableArea, null)
    call ForGroup(g, function IMS_Clear)
    call DestroyGroup(g)
    call PreloadGenClear()
    call PreloadGenStart()
    call TriggerRegisterTimerEvent(t, 0.5, false)
    call TriggerAddAction(t, function IMS_Run)
endfunction
