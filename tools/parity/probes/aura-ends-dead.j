// When each aura's buff ends in 1.29.2 once its carrier is dead or paused or the unit walks away (#3123), on
// (4)LostTemple; the arrangement of aura-ends.j with rows for the carriers' life and the units' places.
//   killed  KillUnit of vulnerable carriers at 1.8 s        unhurt  KillUnit of invulnerable ones
//   paused  PauseUnit(carrier) at 1.8 s                     away    the recipients are set far away at 1.8 s
//
// globals
//     unit array aew_carrier
//     integer array aew_aura
//     integer array aew_buff
//     string array aew_word
//     unit array aew_mate
//     string array aew_place
//     string array aew_seen
//     integer aew_beat = 0
//     real array aew_x
//     real array aew_y
// endglobals

function AEW_Clear takes nothing returns nothing
    call RemoveUnit(GetEnumUnit())
endfunction

function AEW_B takes boolean b returns string
    if b then
        return "true"
    endif
    return "false"
endfunction

function AEW_End takes nothing returns nothing
    call Preload("PROBE done S end")
    call PreloadGenEnd("aura-ends-dead.txt")
endfunction

function AEW_Word takes integer i, integer abil, integer buff, string word returns nothing
    set aew_aura[i] = abil
    set aew_buff[i] = buff
    set aew_word[i] = word
endfunction

function AEW_Place takes integer p, string name, real x, real y returns nothing
    local integer i = 0
    local integer owner = 0
    set aew_place[p] = name
    set aew_x[p] = x
    set aew_y[p] = y
    loop
        exitwhen i == 10
        set owner = 0
        if i == 9 then
            set owner = 1
        endif
        set aew_carrier[p * 10 + i] = CreateUnit(Player(owner), 'hpea', x - 300.0 + 64.0 * i, y + 200.0, 270.0)
        call SetUnitInvulnerable(aew_carrier[p * 10 + i], owner == 0 and name != "killed")
        set i = i + 1
    endloop
    set aew_mate[p * 2] = CreateUnit(Player(0), 'hfoo', x - 100.0, y, 270.0)
    set aew_mate[p * 2 + 1] = CreateUnit(Player(0), 'hmpr', x + 100.0, y, 270.0)
    call UnitRemoveAbility(aew_mate[p * 2 + 1], 'Ainf')
    call SetUnitAcquireRange(aew_mate[p * 2], 0.0)
    call SetUnitAcquireRange(aew_mate[p * 2 + 1], 0.0)
    if name == "unseen" then
        call UnitAddAbility(aew_mate[p * 2], 'Apiv')
        call UnitAddAbility(aew_mate[p * 2 + 1], 'Apiv')
    elseif name == "ghosts" then
        set i = 0
        loop
            exitwhen i == 10
            call UnitAddAbility(aew_carrier[p * 10 + i], 'Apiv')
            set i = i + 1
        endloop
    endif
endfunction

function AEW_Change takes integer p returns nothing
    local integer i = 0
    local unit u
    if aew_place[p] == "away" or aew_place[p] == "back" then
        call SetUnitPosition(aew_mate[p * 2], -250.0, -1500.0)
        call SetUnitPosition(aew_mate[p * 2 + 1], -150.0, -1500.0)
        return
    endif
    if aew_place[p] == "buffs" then
        call UnitRemoveBuffs(aew_mate[p * 2], true, true)
        call UnitRemoveBuffs(aew_mate[p * 2 + 1], true, true)
        return
    endif
    loop
        exitwhen i == 10
        set u = aew_carrier[p * 10 + i]
        if aew_place[p] == "taken" then
            call UnitRemoveAbility(u, aew_aura[i])
        elseif aew_place[p] == "killed" or aew_place[p] == "unhurt" then
            call KillUnit(u)
        elseif aew_place[p] == "gone" then
            call RemoveUnit(u)
        elseif aew_place[p] == "hidden" then
            call ShowUnit(u, false)
        elseif aew_place[p] == "paused" then
            call PauseUnit(u, true)
        endif
        set i = i + 1
    endloop
endfunction

function AEW_Look takes integer p returns nothing
    local integer b = 0
    local integer m
    local string s
    loop
        exitwhen b == 10
        set m = 0
        loop
            exitwhen m == 2
            set s = I2S(IntegerTertiaryOp(GetUnitAbilityLevel(aew_mate[p * 2 + m], aew_buff[b]) > 0, 1, 0))
            if s != aew_seen[(p * 2 + m) * 10 + b] then
                set aew_seen[(p * 2 + m) * 10 + b] = s
                call Preload("PROBE " + aew_place[p] + " " + I2S(m) + " " + aew_word[b] + "=" + s + " tenths=" + I2S(aew_beat))
            endif
            set m = m + 1
        endloop
        set b = b + 1
    endloop
endfunction

function AEW_State takes integer p returns nothing
    local integer i = 0
    local string s = "PROBE state " + aew_place[p] + " tenths=" + I2S(aew_beat) + " life"
    loop
        exitwhen i == 10
        set s = s + " " + I2S(R2I(GetWidgetLife(aew_carrier[p * 10 + i])))
        set i = i + 1
    endloop
    set s = s + " first " + I2S(R2I(GetUnitX(aew_carrier[p * 10]))) + "," + I2S(R2I(GetUnitY(aew_carrier[p * 10])))
    set s = s + " mates " + I2S(R2I(GetUnitX(aew_mate[p * 2]))) + "," + I2S(R2I(GetUnitY(aew_mate[p * 2])))
    set s = s + " " + I2S(R2I(GetUnitX(aew_mate[p * 2 + 1]))) + "," + I2S(R2I(GetUnitY(aew_mate[p * 2 + 1])))
    call Preload(s)
endfunction

function AEW_Beat takes nothing returns nothing
    local integer p = 0
    local integer i
    set aew_beat = aew_beat + 1
    loop
        exitwhen p == 4
        if aew_beat == 10 then
            set i = 0
            loop
                exitwhen i == 10
                call UnitAddAbility(aew_carrier[p * 10 + i], aew_aura[i])
                set i = i + 1
            endloop
        elseif aew_beat == 18 then
            call AEW_Change(p)
        elseif aew_beat == 23 and aew_place[p] == "back" then
            call SetUnitPosition(aew_mate[p * 2], aew_x[p] - 100.0, aew_y[p])
            call SetUnitPosition(aew_mate[p * 2 + 1], aew_x[p] + 100.0, aew_y[p])
        endif
        call AEW_Look(p)
        if aew_beat == 17 or aew_beat == 25 or aew_beat == 60 or aew_beat == 85 then
            call AEW_State(p)
        endif
        set p = p + 1
    endloop
    if aew_beat == 90 then
        call AEW_End()
        call DestroyTimer(GetExpiredTimer())
    endif
endfunction

function AEW_Run takes nothing returns nothing
    local integer i = 0
    call SetTimeOfDay(12.0)
    call SuspendTimeOfDay(true)
    call AEW_Word(0, 'ACav', 'BHad', "BHad")
    call AEW_Word(1, 'ACac', 'BOac', "BOac")
    call AEW_Word(2, 'Aakb', 'Bakb', "Bakb")
    call AEW_Word(3, 'SCae', 'BOae', "BOae")
    call AEW_Word(4, 'ACua', 'BUau', "BUau")
    call AEW_Word(5, 'ACvp', 'BUav', "BUav")
    call AEW_Word(6, 'ACah', 'BEah', "BEah")
    call AEW_Word(7, 'ACba', 'BHab', "BHab")
    call AEW_Word(8, 'ACat', 'BEar', "BEar")
    call AEW_Word(9, 'Aasl', 'Basl', "Basl")
    loop
        exitwhen i == 80
        set aew_seen[i] = "0"
        set i = i + 1
    endloop
    call AEW_Place(0, "killed", -2750.0, 3000.0)
    call AEW_Place(1, "unhurt", -250.0, 3000.0)
    call AEW_Place(2, "paused", 2250.0, 3000.0)
    call AEW_Place(3, "away", 4700.0, 3000.0)
    call TimerStart(CreateTimer(), 0.1, true, function AEW_Beat)
endfunction

function Probe_Start takes nothing returns nothing
    local group g = CreateGroup()
    local trigger t = CreateTrigger()
    call GroupEnumUnitsInRect(g, bj_mapInitialPlayableArea, null)
    call ForGroup(g, function AEW_Clear)
    call DestroyGroup(g)
    call PreloadGenClear()
    call PreloadGenStart()
    call TriggerRegisterTimerEvent(t, 0.5, false)
    call TriggerAddAction(t, function AEW_Run)
endfunction
