// #2292. Log the actual range at EFFECT. Lost Temple can move either unit
// when placing it, so the requested coordinates alone do not prove range.
// globals
//     unit array ef_target
//     integer array ef_start
//     integer array ef_buff
//     integer ef_tick = 0
// endglobals

function EF_Effect takes nothing returns nothing
    local unit c = GetTriggerUnit()
    local integer i = GetUnitUserData(c)
    local real x = GetUnitX(c) - GetUnitX(ef_target[i])
    local real y = GetUnitY(c) - GetUnitY(ef_target[i])
    if GetSpellAbilityId() == 'Aens' then
        set ef_start[i] = ef_tick
        call Preload("PROBE range " + I2S(i) + " " + I2S(R2I(SquareRoot(x*x + y*y) + 0.5)))
    endif
endfunction

function EF_Order takes integer i, integer kind, real x returns nothing
    local unit c = CreateUnit(Player(0), 'orai', x, -2700.0, 0)
    call SetUnitUserData(c, i)
    set ef_target[i] = CreateUnit(Player(PLAYER_NEUTRAL_PASSIVE), kind, x + 200, -2700.0, 180)
    call SetUnitAcquireRange(c, 0)
    call SetUnitAcquireRange(ef_target[i], 0)
    call IssueTargetOrder(c, "ensnare", ef_target[i])
endfunction

function EF_Tick takes nothing returns nothing
    local integer i = 0
    local integer b
    set ef_tick = ef_tick + 1
    if ef_tick == 10 then
        call EF_Order(0, 'hfoo', -3600.0)
        call EF_Order(1, 'Hpal', -1600.0)
    elseif ef_tick > 10 then
        loop
            exitwhen i == 2
            set b = GetUnitAbilityLevel(ef_target[i], 'Beng')
            if b != ef_buff[i] then
                call Preload("PROBE target " + I2S(i) + " buff " + I2S(b) + " tick " + I2S(ef_tick - ef_start[i]))
                set ef_buff[i] = b
            endif
            set i = i + 1
        endloop
    endif
    if ef_tick == 150 then
        call Preload("PROBE done S end")
        call PreloadGenEnd("ensnare-flight.txt")
    endif
endfunction

function Probe_Start takes nothing returns nothing
    local trigger t = CreateTrigger()
    call PreloadGenClear()
    call PreloadGenStart()
    call SetPlayerTechResearched(Player(0), 'Roen', 1)
    call TriggerRegisterPlayerUnitEvent(t, Player(0), EVENT_PLAYER_UNIT_SPELL_EFFECT, null)
    call TriggerAddAction(t, function EF_Effect)
    call TimerStart(CreateTimer(), 0.1, true, function EF_Tick)
endfunction
