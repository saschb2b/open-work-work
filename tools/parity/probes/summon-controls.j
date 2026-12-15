// globals
//     unit array sc_unit
//     integer sc_tick = 0
//     integer sc_n = 0
// endglobals

function SC_Summon takes nothing returns nothing
    local unit u = GetSummonedUnit()
    if u != null then
        set sc_unit[sc_n] = u
        call SetUnitUserData(u, sc_n)
        call Preload("PROBE spawn " + I2S(sc_n) + " " + I2S(GetUnitTypeId(u)))
        set sc_n = sc_n + 1
    endif
endfunction

function SC_Read takes unit u, string phase returns nothing
    local string h = "shown"
    if IsUnitHidden(u) then
        set h = "hidden"
    endif
    call Preload("PROBE " + phase + " " + I2S(GetUnitUserData(u)) + " " + h + " life " + R2S(GetWidgetLife(u)))
endfunction

function SC_Death takes nothing returns nothing
    call SC_Read(GetTriggerUnit(), "death")
endfunction

function SC_Spell takes integer id, integer skill, string order, real x returns nothing
    local unit u = CreateUnit(Player(0), id, x, -2700.0, 0)
    call SetHeroLevel(u, 10, false)
    call SelectHeroSkill(u, skill)
    call SetUnitState(u, UNIT_STATE_MANA, 500.0)
    call IssueImmediateOrder(u, order)
endfunction

function SC_Tick takes nothing returns nothing
    local integer i = 0
    local unit u
    set sc_tick = sc_tick + 1
    if sc_tick == 5 then
        call SC_Spell('Ofar', 'AOsf', "spiritwolf", -3600)
        call SC_Spell('Npbm', 'ANef', "elementalfury", -1600)
    endif
    loop
        exitwhen i >= sc_n
        set u = sc_unit[i]
        if sc_tick == 20 then
            call KillUnit(u)
            call SC_Read(u, "return")
        elseif sc_tick == 21 then
            call SC_Read(u, "poll")
        endif
        if u != null and GetUnitTypeId(u) == 0 then
            call Preload("PROBE invalid " + I2S(i) + " tick " + I2S(sc_tick-20))
            set sc_unit[i] = null
        endif
        set i = i + 1
    endloop
    if sc_tick == 45 then
        call Preload("PROBE done S end")
        call PreloadGenEnd("summon-controls.txt")
    endif
endfunction

function Probe_Start takes nothing returns nothing
    local trigger t = CreateTrigger()
    call PreloadGenClear()
    call PreloadGenStart()
    call TriggerRegisterPlayerUnitEvent(t, Player(0), EVENT_PLAYER_UNIT_SUMMON, null)
    call TriggerAddAction(t, function SC_Summon)
    set t = CreateTrigger()
    call TriggerRegisterPlayerUnitEvent(t, Player(0), EVENT_PLAYER_UNIT_DEATH, null)
    call TriggerAddAction(t, function SC_Death)
    call TimerStart(CreateTimer(), 0.2, true, function SC_Tick)
endfunction
