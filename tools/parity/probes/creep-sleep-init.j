// #1406. Do a melee map's camps sleep inside main(), and when do they wake once the melee setup sets 8:00? Spliced
// into a melee map (main's own CreateAllUnits makes the camps first). PROBE lines give the place, the time of day,
// how many of Neutral Hostile's units sleep and how many it has, and whether one Forest Troll Berserker made by
// CreateUnit inside main sleeps: at the end of main before the melee setup ("main"), after it when melee = 1
// ("setup"), then every 0.1 s for 3 s from a 0 s timer. See docs/games/warcraft-3/creep-sleep.md.
// globals
// integer melee = 1
// unit made = null
// integer tick = 0
// endglobals
function Count takes string at returns nothing
    local group g = CreateGroup()
    local unit u
    local integer n = 0
    local integer asleep = 0
    local integer mine = 0
    call GroupEnumUnitsOfPlayer(g, Player(PLAYER_NEUTRAL_AGGRESSIVE), null)
    loop
        set u = FirstOfGroup(g)
        exitwhen u == null
        call GroupRemoveUnit(g, u)
        set n = n + 1
        if UnitIsSleeping(u) then
            set asleep = asleep + 1
        endif
    endloop
    call DestroyGroup(g)
    if UnitIsSleeping(made) then
        set mine = 1
    endif
    call Preload("PROBE " + at + " " + R2S(GetFloatGameState(GAME_STATE_TIME_OF_DAY)) + " " + I2S(asleep) + " " + I2S(n) + " " + I2S(mine))
endfunction
function Sample takes nothing returns nothing
    call Count(I2S(tick))
    set tick = tick + 1
    if tick > 30 then
        call PauseTimer(GetExpiredTimer())
        call Preload("PROBE done 0 0 0 0")
        call PreloadGenEnd("creep-sleep-init.txt")
    endif
endfunction
function Probe_Start takes nothing returns nothing
    call PreloadGenClear()
    call PreloadGenStart()
    set made = CreateUnit(Player(PLAYER_NEUTRAL_AGGRESSIVE), 'nftb', 0., -256., 0.)
    call Count("main")
    if melee == 1 then
        call InitCustomTriggers()
        call RunInitializationTriggers()
        call Count("setup")
    endif
    call TimerStart(CreateTimer(), 0., false, function Sample)
    call TimerStart(CreateTimer(), 0.1, true, function Sample)
endfunction
