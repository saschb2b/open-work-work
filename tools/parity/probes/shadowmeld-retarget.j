// #2347. Jump to the same suspended hour from each side of dawn and dusk.
// Read a new Archer immediately, after 100 ms and after 100 ms at normal speed.
// globals
//     integer sr_step = 0
//     real array sr_delta
// endglobals

function SR_Read takes nothing returns nothing
    local unit u = CreateUnit(Player(0), 'earc', -1400.0, -2000.0, 0.0)
    local string hidden = "0"
    if IsUnitInvisible(u, Player(1)) then
        set hidden = "1"
    endif
    call Preload("PROBE step=" + I2S(sr_step) + " hour=" + R2SW(GetFloatGameState(GAME_STATE_TIME_OF_DAY), 1, 6) + " hidden=" + hidden)
    call RemoveUnit(u)
    set u = null
endfunction

function SR_Tick takes nothing returns nothing
    local integer phase = ModuloInteger(sr_step, 4)
    local integer n = sr_step / 4
    local real boundary = 18.0
    if n >= 12 then
        set boundary = 6.0
    endif
    if phase == 0 then
        call SuspendTimeOfDay(true)
        if ModuloInteger(n, 12) < 6 then
            call SetTimeOfDay(boundary - 0.05)
        else
            call SetTimeOfDay(boundary + 0.05)
        endif
    elseif phase == 1 then
        call SetTimeOfDay(boundary + sr_delta[ModuloInteger(n, 6)])
    endif
    call SR_Read()
    if phase == 2 then
        call SuspendTimeOfDay(false)
    endif
    set sr_step = sr_step + 1
    if sr_step == 96 then
        call DestroyTimer(GetExpiredTimer())
        call Preload("PROBE done S end")
        call PreloadGenEnd("shadowmeld-retarget.txt")
    endif
endfunction

function Probe_Start takes nothing returns nothing
    call PreloadGenClear()
    call PreloadGenStart()
    call FogModifierStart(CreateFogModifierRect(Player(1), FOG_OF_WAR_VISIBLE, GetWorldBounds(), true, false))
    call CreateUnit(Player(0), 'hfoo', -2600.0, -2000.0, 0.0)
    set sr_delta[0] = 0.0
    set sr_delta[1] = 0.00125
    set sr_delta[2] = 0.00375
    set sr_delta[3] = 0.005
    set sr_delta[4] = 0.00625
    set sr_delta[5] = 0.01
    call TimerStart(CreateTimer(), 0.1, true, function SR_Tick)
endfunction
