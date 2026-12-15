// #1788. Both victims stand in the first spike. Read BUim inside each callback.
// globals
//     timer ie_clock
//     unit array ie_lord
//     string array ie_rows
// endglobals
function IE_Hit takes nothing returns nothing
    local integer i = GetUnitUserData(GetTriggerUnit())
    // Neutral creeps can attack after the stun. Preserve each caster's sequence per victim.
    if GetEventDamageSource() == ie_lord[i / 2] then
        set ie_rows[i] = ie_rows[i] + " " + R2S(TimerGetElapsed(ie_clock)) + " " + R2S(GetEventDamage()) + " " + I2S(GetUnitAbilityLevel(GetTriggerUnit(), 'BUim'))
    endif
endfunction

function IE_Cast takes nothing returns nothing
    local integer i = 0
    loop
        exitwhen i == 3
        call IssuePointOrder(ie_lord[i], "impale", GetUnitX(ie_lord[i]) + 500., GetUnitY(ie_lord[i]))
        set i = i + 1
    endloop
endfunction

function IE_Done takes nothing returns nothing
    local integer i = 0
    loop
        exitwhen i == 6
        call Preload("PROBE " + I2S(i) + ie_rows[i])
        set i = i + 1
    endloop
    call Preload("PROBE done S end")
    call PreloadGenEnd("impale-expiry.txt")
endfunction

function Probe_Start takes nothing returns nothing
    local trigger t = CreateTrigger()
    local integer i = 0
    local integer j
    local real x
    local unit u
    call PreloadGenClear()
    call PreloadGenStart()
    call TriggerAddAction(t, function IE_Hit)
    loop
        exitwhen i == 3
        set x = -2400. + 1800. * i
        set ie_lord[i] = CreateUnit(Player(0), 'Ucrl', x, -400., 0.)
        call SetHeroLevel(ie_lord[i], 10, false)
        call UnitRemoveAbility(ie_lord[i], 'Aatk')
        call SetUnitState(ie_lord[i], UNIT_STATE_MANA, 1000.)
        set j = 0
        loop
            exitwhen j > i
            call SelectHeroSkill(ie_lord[i], 'AUim')
            set j = j + 1
        endloop
        set j = 0
        loop
            exitwhen j == 2
            set u = CreateUnit(Player(1), IntegerTertiaryOp(j == 0, 'hfoo', 'Hamg'), x + 150., -450. + j * 100., 180.)
            call UnitRemoveAbility(u, 'Aatk')
            call SetUnitUserData(u, i * 2 + j)
            set ie_rows[i * 2 + j] = ""
            call TriggerRegisterUnitEvent(t, u, EVENT_UNIT_DAMAGED)
            set j = j + 1
        endloop
        set i = i + 1
    endloop
    set ie_clock = CreateTimer()
    call TimerStart(ie_clock, 8., false, function IE_Done)
    call TimerStart(CreateTimer(), 0.5, false, function IE_Cast)
endfunction
