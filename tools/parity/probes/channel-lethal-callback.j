// #1803, #1815. Kill each caster during its first hit on a Footman.
// globals
//     unit array lc_caster
//     integer array lc_hits
//     integer array lc_end
//     integer array lc_finish
// endglobals
function LC_Hit takes nothing returns nothing
    local integer i = GetUnitUserData(GetTriggerUnit())
    if GetEventDamageSource() == lc_caster[i] then
        set lc_hits[i] = lc_hits[i] + 1
        if lc_hits[i] == 1 then
            call KillUnit(lc_caster[i])
        endif
    endif
endfunction
function LC_End takes nothing returns nothing
    local integer i = GetUnitUserData(GetTriggerUnit())
    if GetTriggerEventId() == EVENT_PLAYER_UNIT_SPELL_ENDCAST then
        set lc_end[i] = lc_end[i] + 1
    else
        set lc_finish[i] = lc_finish[i] + 1
    endif
endfunction
function LC_Result takes nothing returns nothing
    local integer i = 0
    loop
        exitwhen i == 2
        call Preload("PROBE " + I2S(i) + " hits " + I2S(lc_hits[i]) + " end " + I2S(lc_end[i]) + " finish " + I2S(lc_finish[i]))
        set i = i + 1
    endloop
    call Preload("PROBE done S end")
    call PreloadGenEnd("channel-lethal-callback.txt")
endfunction
function LC_Cast takes nothing returns nothing
    call IssueImmediateOrder(lc_caster[0], "starfall")
    call IssuePointOrder(lc_caster[1], "deathanddecay", GetUnitX(lc_caster[1]), GetUnitY(lc_caster[1]))
endfunction
function Probe_Start takes nothing returns nothing
    local trigger d = CreateTrigger()
    local trigger e = CreateTrigger()
    local integer i = 0
    local integer j
    local unit c
    local unit u
    call PreloadGenClear()
    call PreloadGenStart()
    call SetRandomSeed(846)
    call TriggerAddAction(d, function LC_Hit)
    call TriggerAddAction(e, function LC_End)
    call TriggerRegisterPlayerUnitEvent(e, Player(0), EVENT_PLAYER_UNIT_SPELL_ENDCAST, null)
    call TriggerRegisterPlayerUnitEvent(e, Player(0), EVENT_PLAYER_UNIT_SPELL_FINISH, null)
    loop
        exitwhen i == 2
        set c = CreateUnit(Player(0), IntegerTertiaryOp(i == 0, 'Emoo', 'Ulic'), -2200 + i * 3800, -1600, 0)
        set lc_caster[i] = c
        call SetUnitUserData(c, i)
        call UnitRemoveAbility(c, 'Aatk')
        call SetHeroLevel(c, 10, false)
        call SelectHeroSkill(c, IntegerTertiaryOp(i == 0, 'AEsf', 'AUdd'))
        call SetUnitState(c, UNIT_STATE_MANA, 1000)
        set j = 0
        loop
            exitwhen j == 2
            set u = CreateUnit(Player(PLAYER_NEUTRAL_AGGRESSIVE), 'hfoo', GetUnitX(c) - 150 + j * 300, GetUnitY(c), 0)
            call PauseUnit(u, true)
            call UnitRemoveAbility(u, 'Aatk')
            call SetUnitUserData(u, i)
            call TriggerRegisterUnitEvent(d, u, EVENT_UNIT_DAMAGED)
            set j = j + 1
        endloop
        set i = i + 1
    endloop
    call TimerStart(CreateTimer(), 1, false, function LC_Cast)
    call TimerStart(CreateTimer(), 9, false, function LC_Result)
endfunction
