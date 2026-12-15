// Track life and mana before and after each kind of activation (#1692).
// globals
//     unit array phr_units
//     string array phr_names
//     integer phr_tick = 0
//     integer phr_count = 0
// endglobals

function PHR_Add takes string name, integer id, boolean paused returns nothing
    local unit u = CreateUnit(Player(0), id, -4000.0 + 300.0 * phr_count, -3000.0, 270.0)
    if paused then
        call PauseUnit(u, true)
    endif
    set phr_units[phr_count] = u
    set phr_names[phr_count] = name
    set phr_count = phr_count + 1
    set u = null
endfunction

function PHR_Sample takes nothing returns nothing
    local integer i = 0
    local unit u
    set phr_tick = phr_tick + 1
    loop
        exitwhen i == phr_count
        set u = phr_units[i]
        if phr_tick == 2 or phr_tick == 6 or phr_tick == 10 then
            call SetUnitState(u, UNIT_STATE_LIFE, 1.0)
            call SetUnitState(u, UNIT_STATE_MANA, 1.0)
        else
            call Preload("PROBE regen " + I2S(phr_tick) + " " + phr_names[i] + " hp=" + R2S(GetUnitState(u, UNIT_STATE_LIFE)) + " mp=" + R2S(GetUnitState(u, UNIT_STATE_MANA)))
        endif
        set i = i + 1
    endloop
    if phr_tick == 2 then
        call PauseUnit(phr_units[2], true)
    elseif phr_tick == 5 then
        call PauseUnit(phr_units[3], false)
        call SetHeroLevel(phr_units[4], 2, false)
        call SetHeroStr(phr_units[5], 30, true)
        call SetHeroInt(phr_units[6], 30, true)
        call SetHeroAgi(phr_units[7], 30, true)
        call PauseUnit(phr_units[8], false)
        call PauseUnit(phr_units[8], true)
        call SetHeroStr(phr_units[11], GetHeroStr(phr_units[11], false), true)
        call SetHeroInt(phr_units[11], GetHeroInt(phr_units[11], false), true)
        call SetHeroStr(phr_units[12], 30, true)
        call SetHeroInt(phr_units[12], 30, true)
        call PauseUnit(phr_units[12], true)
    elseif phr_tick == 9 then
        call PauseUnit(phr_units[3], true)
        call PauseUnit(phr_units[5], true)
        call PauseUnit(phr_units[6], false)
    elseif phr_tick == 11 then
        call PauseUnit(phr_units[6], true)
    elseif phr_tick == 13 then
        call Preload("PROBE done S end")
        call PreloadGenEnd("paused-hero-regeneration.txt")
        call PauseTimer(GetExpiredTimer())
    endif
    set u = null
endfunction

function Probe_Start takes nothing returns nothing
    local group g = CreateGroup()
    local unit u
    call GroupEnumUnitsInRect(g, GetWorldBounds(), null)
    loop
        set u = FirstOfGroup(g)
        exitwhen u == null
        call GroupRemoveUnit(g, u)
        call RemoveUnit(u)
    endloop
    call DestroyGroup(g)
    call PreloadGenClear()
    call PreloadGenStart()
    call PHR_Add("free", 'Hamg', false)
    call PHR_Add("paused", 'Hamg', true)
    call PHR_Add("later-pause", 'Hamg', false)
    call PHR_Add("unpause", 'Hamg', true)
    call PHR_Add("level", 'Hamg', true)
    call PHR_Add("str", 'Hamg', true)
    call PHR_Add("int", 'Hamg', true)
    call PHR_Add("agi", 'Hamg', true)
    call PHR_Add("same-turn-repause", 'Hamg', true)
    call PHR_Add("paused-priest", 'hmpr', true)
    call PHR_Add("free-priest", 'hmpr', false)
    call PHR_Add("same-stats", 'Hamg', true)
    call PHR_Add("edited-then-paused", 'Hamg', false)
    call TimerStart(CreateTimer(), 0.5, true, function PHR_Sample)
endfunction
