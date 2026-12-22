// What tools/oww_match.py asks of a game between two computers. match.txt holds a line for each side and game minute,
// and one when a player is out, and is written anew with each of them:
//   MATCH minute 12 player 0 food 48 gold 210 lumber 95 mined 7300 heroes 5 units 31 buildings 14 score 9120
//   MATCH end 1432 player 1 defeat
// It only reads, so the game goes as it would without it.
// globals
//     string array mw_rows
//     integer mw_count = 0
//     integer mw_minute = 0
//     integer mw_heroes = 0
//     integer mw_units = 0
//     integer mw_buildings = 0
//     timer mw_clock = null
// endglobals

function MW_Row takes string s returns nothing
    set mw_rows[mw_count] = "MATCH " + s
    set mw_count = mw_count + 1
endfunction

function MW_Write takes nothing returns nothing
    local integer i = 0
    call PreloadGenClear()
    call PreloadGenStart()
    loop
        exitwhen i == mw_count
        call Preload(mw_rows[i])
        set i = i + 1
    endloop
    call PreloadGenEnd("match.txt")
endfunction

function MW_Count takes nothing returns nothing
    local unit u = GetEnumUnit()
    if GetWidgetLife(u) > 0.4 then
        if IsUnitType(u, UNIT_TYPE_STRUCTURE) then
            set mw_buildings = mw_buildings + 1
        else
            set mw_units = mw_units + 1
        endif
        set mw_heroes = mw_heroes + GetHeroLevel(u)
    endif
endfunction

function MW_Player takes player p returns nothing
    local group g = CreateGroup()
    local string s = "minute " + I2S(mw_minute) + " player " + I2S(GetPlayerId(p))
    set mw_heroes = 0
    set mw_units = 0
    set mw_buildings = 0
    call GroupEnumUnitsOfPlayer(g, p, null)
    call ForGroup(g, function MW_Count)
    call DestroyGroup(g)
    set s = s + " food " + I2S(GetPlayerState(p, PLAYER_STATE_RESOURCE_FOOD_USED))
    set s = s + " gold " + I2S(GetPlayerState(p, PLAYER_STATE_RESOURCE_GOLD))
    set s = s + " lumber " + I2S(GetPlayerState(p, PLAYER_STATE_RESOURCE_LUMBER))
    set s = s + " mined " + I2S(GetPlayerState(p, PLAYER_STATE_GOLD_GATHERED))
    set s = s + " heroes " + I2S(mw_heroes) + " units " + I2S(mw_units) + " buildings " + I2S(mw_buildings)
    call MW_Row(s + " score " + I2S(GetPlayerScore(p, PLAYER_SCORE_TOTAL)))
endfunction

function MW_Minute takes nothing returns nothing
    set mw_minute = mw_minute + 1
    call MW_Player(Player(0))
    call MW_Player(Player(1))
    call MW_Write()
endfunction

function MW_End takes nothing returns nothing
    local string s = "end " + I2S(R2I(TimerGetElapsed(mw_clock))) + " player " + I2S(GetPlayerId(GetTriggerPlayer()))
    if GetTriggerEventId() == EVENT_PLAYER_DEFEAT then
        set s = s + " defeat"
    else
        set s = s + " victory"
    endif
    call MW_Row(s)
    call MW_Write()
endfunction

function Probe_Start takes nothing returns nothing
    local trigger t = CreateTrigger()
    local integer i = 0
    set mw_clock = CreateTimer()
    call TimerStart(mw_clock, 1000000.0, false, null)
    call TimerStart(CreateTimer(), 60.0, true, function MW_Minute)
    loop
        exitwhen i == 2
        call TriggerRegisterPlayerEvent(t, Player(i), EVENT_PLAYER_DEFEAT)
        call TriggerRegisterPlayerEvent(t, Player(i), EVENT_PLAYER_VICTORY)
        set i = i + 1
    endloop
    call TriggerAddAction(t, function MW_End)
endfunction
