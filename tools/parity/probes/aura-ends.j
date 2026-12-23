// When each aura's buff ends in 1.29.2 (#3123), on (4)LostTemple. Ten carriers of one aura each stand beside a Footman, a
// Priest and an enemy's Footman (for Slow Aura); all get their ability at 1.0 s. What happens at 1.8 s to each place's
// carriers (or its recipients):
//   taken   UnitRemoveAbility            killed   KillUnit               gone     RemoveUnit
//   hidden  ShowUnit(false)              away     the recipients are set 3000 away, the carriers stay
//   back    the recipients are set away at 1.8 s and back at 2.3 s      paused   PauseUnit(carrier)
//   buffs   the recipients' buffs go with UnitRemoveBuffs at 1.8 s       kept     nothing happens
//   unseen  the recipients have Permanent Invisibility from the start    ghosts   the carriers have it
// Rows: place, buff, 0 or 1, tenths of a second since the probe began.
//
// globals
//     unit array aen_carrier
//     integer array aen_aura
//     integer array aen_buff
//     string array aen_word
//     unit array aen_mate
//     string array aen_place
//     string array aen_seen
//     integer aen_beat = 0
//     real array aen_x
//     real array aen_y
// endglobals

function AEN_Clear takes nothing returns nothing
    call RemoveUnit(GetEnumUnit())
endfunction

function AEN_B takes boolean b returns string
    if b then
        return "true"
    endif
    return "false"
endfunction

function AEN_End takes nothing returns nothing
    call Preload("PROBE done S end")
    call PreloadGenEnd("aura-ends.txt")
endfunction

function AEN_Word takes integer i, integer abil, integer buff, string word returns nothing
    set aen_aura[i] = abil
    set aen_buff[i] = buff
    set aen_word[i] = word
endfunction

function AEN_Place takes integer p, string name, real x, real y returns nothing
    local integer i = 0
    local integer owner = 0
    set aen_place[p] = name
    set aen_x[p] = x
    set aen_y[p] = y
    loop
        exitwhen i == 10
        set owner = 0
        if i == 9 then
            set owner = 1
        endif
        set aen_carrier[p * 10 + i] = CreateUnit(Player(owner), 'hpea', x - 300.0 + 64.0 * i, y + 200.0, 270.0)
        call SetUnitInvulnerable(aen_carrier[p * 10 + i], owner == 0)
        set i = i + 1
    endloop
    set aen_mate[p * 2] = CreateUnit(Player(0), 'hfoo', x - 100.0, y, 270.0)
    set aen_mate[p * 2 + 1] = CreateUnit(Player(0), 'hmpr', x + 100.0, y, 270.0)
    call UnitRemoveAbility(aen_mate[p * 2 + 1], 'Ainf')
    call SetUnitAcquireRange(aen_mate[p * 2], 0.0)
    call SetUnitAcquireRange(aen_mate[p * 2 + 1], 0.0)
    if name == "unseen" then
        call UnitAddAbility(aen_mate[p * 2], 'Apiv')
        call UnitAddAbility(aen_mate[p * 2 + 1], 'Apiv')
    elseif name == "ghosts" then
        set i = 0
        loop
            exitwhen i == 10
            call UnitAddAbility(aen_carrier[p * 10 + i], 'Apiv')
            set i = i + 1
        endloop
    endif
endfunction

function AEN_Change takes integer p returns nothing
    local integer i = 0
    local unit u
    if aen_place[p] == "away" or aen_place[p] == "back" then
        call SetUnitPosition(aen_mate[p * 2], aen_x[p], aen_y[p] + 1600.0)
        call SetUnitPosition(aen_mate[p * 2 + 1], aen_x[p] + 100.0, aen_y[p] + 1600.0)
        return
    endif
    if aen_place[p] == "buffs" then
        call UnitRemoveBuffs(aen_mate[p * 2], true, true)
        call UnitRemoveBuffs(aen_mate[p * 2 + 1], true, true)
        return
    endif
    loop
        exitwhen i == 10
        set u = aen_carrier[p * 10 + i]
        if aen_place[p] == "taken" then
            call UnitRemoveAbility(u, aen_aura[i])
        elseif aen_place[p] == "killed" then
            call KillUnit(u)
        elseif aen_place[p] == "gone" then
            call RemoveUnit(u)
        elseif aen_place[p] == "hidden" then
            call ShowUnit(u, false)
        elseif aen_place[p] == "paused" then
            call PauseUnit(u, true)
        endif
        set i = i + 1
    endloop
endfunction

function AEN_Look takes integer p returns nothing
    local integer b = 0
    local integer m
    local string s
    loop
        exitwhen b == 10
        set m = 0
        loop
            exitwhen m == 2
            set s = I2S(IntegerTertiaryOp(GetUnitAbilityLevel(aen_mate[p * 2 + m], aen_buff[b]) > 0, 1, 0))
            if s != aen_seen[(p * 2 + m) * 10 + b] then
                set aen_seen[(p * 2 + m) * 10 + b] = s
                call Preload("PROBE " + aen_place[p] + " " + I2S(m) + " " + aen_word[b] + "=" + s + " tenths=" + I2S(aen_beat))
            endif
            set m = m + 1
        endloop
        set b = b + 1
    endloop
endfunction

function AEN_Beat takes nothing returns nothing
    local integer p = 0
    local integer i
    set aen_beat = aen_beat + 1
    loop
        exitwhen p == 11
        if aen_beat == 10 then
            set i = 0
            loop
                exitwhen i == 10
                call UnitAddAbility(aen_carrier[p * 10 + i], aen_aura[i])
                set i = i + 1
            endloop
        elseif aen_beat == 18 then
            call AEN_Change(p)
        elseif aen_beat == 23 and aen_place[p] == "back" then
            call SetUnitPosition(aen_mate[p * 2], aen_x[p] - 100.0, aen_y[p])
            call SetUnitPosition(aen_mate[p * 2 + 1], aen_x[p] + 100.0, aen_y[p])
        endif
        call AEN_Look(p)
        set p = p + 1
    endloop
    if aen_beat == 90 then
        call AEN_End()
        call DestroyTimer(GetExpiredTimer())
    endif
endfunction

function AEN_Run takes nothing returns nothing
    local integer i = 0
    call SetTimeOfDay(12.0)
    call SuspendTimeOfDay(true)
    call AEN_Word(0, 'ACav', 'BHad', "BHad")
    call AEN_Word(1, 'ACac', 'BOac', "BOac")
    call AEN_Word(2, 'Aakb', 'Bakb', "Bakb")
    call AEN_Word(3, 'SCae', 'BOae', "BOae")
    call AEN_Word(4, 'ACua', 'BUau', "BUau")
    call AEN_Word(5, 'ACvp', 'BUav', "BUav")
    call AEN_Word(6, 'ACah', 'BEah', "BEah")
    call AEN_Word(7, 'ACba', 'BHab', "BHab")
    call AEN_Word(8, 'ACat', 'BEar', "BEar")
    call AEN_Word(9, 'Aasl', 'Basl', "Basl")
    loop
        exitwhen i == 220
        set aen_seen[i] = "0"
        set i = i + 1
    endloop
    call AEN_Place(0, "taken", 4700.0, 3000.0)
    call AEN_Place(1, "killed", 4700.0, -1500.0)
    call AEN_Place(2, "gone", -2750.0, -6200.0)
    call AEN_Place(3, "hidden", -250.0, -6200.0)
    call AEN_Place(4, "away", 2250.0, -6200.0)
    call AEN_Place(5, "back", 4700.0, -6200.0)
    call AEN_Place(6, "paused", 2250.0, 3000.0)
    call AEN_Place(7, "buffs", 2250.0, -1500.0)
    call AEN_Place(8, "kept", -2750.0, 3000.0)
    call AEN_Place(9, "unseen", -250.0, 3000.0)
    call AEN_Place(10, "ghosts", -250.0, -1500.0)
    call TimerStart(CreateTimer(), 0.1, true, function AEN_Beat)
endfunction

function Probe_Start takes nothing returns nothing
    local group g = CreateGroup()
    local trigger t = CreateTrigger()
    call GroupEnumUnitsInRect(g, bj_mapInitialPlayableArea, null)
    call ForGroup(g, function AEN_Clear)
    call DestroyGroup(g)
    call PreloadGenClear()
    call PreloadGenStart()
    call TriggerRegisterTimerEvent(t, 0.5, false)
    call TriggerAddAction(t, function AEN_Run)
endfunction
