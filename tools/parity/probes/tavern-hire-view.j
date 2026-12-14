// PROBE (issue #1699): does 1.29.2 move the local player's camera or selection when a shop sells it a unit? Player 0
// (the local player) has a Footman selected 212 south of a Tavern and a Mercenary Camp, the camera on the Tavern, and
// gold, lumber and food to spare (a Castle at its start location, two Farms and an Altar of Kings). Four sales, 4.1 s
// apart, each by IssueNeutralImmediateOrderById:
//   a  the Tavern sells a Pandaren Brewmaster; no script reacts
//   b  the Tavern sells a Naga Sea Witch, and a SELL trigger moves it to player 0's start location
//      (SetUnitPositionLoc, as Footman Frenzy's "Hero Is Sold" does)
//   c  the Mercenary Camp sells a Forest Troll Berserker (not a Hero)
//   d  the Tavern sells a Dark Ranger while player 0 has the Tavern selected, as when its button is clicked
// Before each sale the Footman alone (the Tavern alone for d) is selected and the camera is put back on the Tavern.
// The SELL trigger is registered for all bj_MAX_PLAYER_SLOTS players: the shops' owner, Neutral Passive, is 27. Logged:
//   "PROBE SOLD case unit x y", where the sold unit stands when the SELL event fires;
//   "PROBE VIEW case tick selection camx camy" every 0.1 s for 3 s from the sale (tick 0 is the sale's instant),
//   the selection as the tags of player 0's selected units, the camera target rounded to 16.
// The four types' stock opens at 135 s and 220 s, past retail's 120 s run, so the run imports a war3map.w3u that sets
// their Stock Start Delay (usst) to 0. AddUnitToStock cannot open it: a Tavern and a camp have no Sell Units (Asud).
// FILE is four original-unit rows (Npbm, Nngs, Nbrn, nftb), each one integer modification usst=0 (w3u version 2,
// no custom units).
// Run: tools/oww.py parity tools/parity/probes/tavern-hire-view.j --record --import war3map.w3u=FILE
// globals
//     unit tv_shop = null
//     unit tv_camp = null
//     unit tv_foot = null
//     string tv_case = ""
//     integer tv_tick = 0
//     integer tv_step = 0
//     string array tv_name
//     integer tv_count = 0
//     string tv_took = ""
// endglobals

function Tv_Tag takes unit u, string name returns unit
    set tv_count = tv_count + 1
    set tv_name[tv_count] = name
    call SetUnitUserData(u, tv_count)
    return u
endfunction

function Tv_Name takes unit u returns string
    if GetUnitUserData(u) == 0 then
        call Tv_Tag(u, tv_case + "." + I2S(GetUnitTypeId(u)))
    endif
    return tv_name[GetUnitUserData(u)]
endfunction

function Tv_Round takes real v returns string
    return I2S(R2I(v / 16.0 + 0.5) * 16)
endfunction

function Tv_Sold takes nothing returns nothing
    local unit u = GetSoldUnit()
    call Preload("PROBE SOLD " + tv_case + " " + Tv_Name(u) + " " + Tv_Round(GetUnitX(u)) + " " + Tv_Round(GetUnitY(u)))
    if tv_case == "b" then
        call SetUnitPositionLoc(u, GetPlayerStartLocationLoc(Player(0)))
    endif
    set u = null
endfunction

function Tv_View takes nothing returns nothing
    local group g = CreateGroup()
    local unit u
    local string sel = ""
    call GroupEnumUnitsSelected(g, Player(0), null)
    loop
        set u = FirstOfGroup(g)
        exitwhen u == null
        set sel = sel + Tv_Name(u) + ","
        call GroupRemoveUnit(g, u)
    endloop
    call DestroyGroup(g)
    call Preload("PROBE VIEW " + tv_case + " " + I2S(tv_tick) + " " + sel + " " + Tv_Round(GetCameraTargetPositionX()) + " " + Tv_Round(GetCameraTargetPositionY()))
endfunction

function Tv_Tick takes nothing returns nothing
    local boolean took = false
    if tv_tick == 0 then
        if tv_step == 0 then
            set tv_case = "a"
            set took = IssueNeutralImmediateOrderById(Player(0), tv_shop, 'Npbm')
        elseif tv_step == 1 then
            set tv_case = "b"
            set took = IssueNeutralImmediateOrderById(Player(0), tv_shop, 'Nngs')
        elseif tv_step == 2 then
            set tv_case = "c"
            set took = IssueNeutralImmediateOrderById(Player(0), tv_camp, 'nftb')
        else
            set tv_case = "d"
            set took = IssueNeutralImmediateOrderById(Player(0), tv_shop, 'Nbrn')
        endif
        set tv_took = "0"
        if took then
            set tv_took = "1"
        endif
        call Preload("PROBE ORDER " + tv_case + " " + tv_took + " gold " + I2S(GetPlayerState(Player(0), PLAYER_STATE_RESOURCE_GOLD)) + " food " + I2S(GetPlayerState(Player(0), PLAYER_STATE_RESOURCE_FOOD_USED)) + "/" + I2S(GetPlayerState(Player(0), PLAYER_STATE_RESOURCE_FOOD_CAP)))
    endif
    if tv_tick <= 30 then
        call Tv_View()
    endif
    set tv_tick = tv_tick + 1
    // The next case's selection and camera are set 1 s before its sale: a selection change lands a tick or two late.
    if tv_tick == 31 then
        call ClearSelection()
        if tv_step == 2 then
            call SelectUnit(tv_shop, true)
        else
            call SelectUnit(tv_foot, true)
        endif
        call SetCameraPosition(GetUnitX(tv_shop), GetUnitY(tv_shop))
        if tv_step == 3 then
            call PauseTimer(GetExpiredTimer())
            call Preload("PROBE done S end")
            call PreloadGenEnd("tavern-hire-view.txt")
        endif
    elseif tv_tick > 40 then
        set tv_tick = 0
        set tv_step = tv_step + 1
    endif
endfunction

function Tv_Go takes nothing returns nothing
    call TimerStart(CreateTimer(), 0.1, true, function Tv_Tick)
endfunction

function Probe_Start takes nothing returns nothing
    local trigger t = CreateTrigger()
    local integer p = 0
    call PreloadGenClear()
    call PreloadGenStart()
    call SetPlayerState(Player(0), PLAYER_STATE_RESOURCE_GOLD, 5000)
    call SetPlayerState(Player(0), PLAYER_STATE_RESOURCE_LUMBER, 5000)
    // Food comes from buildings (a set food cap is recomputed): a Castle and two Farms give 24. A Castle, not a Town
    // Hall, so that the second and third Heroes are allowed.
    call CreateUnit(Player(0), 'hcas', GetStartLocationX(GetPlayerStartLocation(Player(0))), GetStartLocationY(GetPlayerStartLocation(Player(0))), 270.0)
    call CreateUnit(Player(0), 'hhou', -5800.0, -1000.0, 270.0)
    call CreateUnit(Player(0), 'hhou', -5600.0, -1000.0, 270.0)
    set tv_shop = Tv_Tag(CreateUnit(Player(PLAYER_NEUTRAL_PASSIVE), 'ntav', 1500.0, -1000.0, 270.0), "tavern")
    set tv_camp = Tv_Tag(CreateUnit(Player(PLAYER_NEUTRAL_PASSIVE), 'nmer', 1800.0, -1000.0, 270.0), "camp")
    set tv_foot = Tv_Tag(CreateUnit(Player(0), 'hfoo', 1650.0, -1150.0, 90.0), "foot")
    // Tavern Heroes require an Altar.
    call CreateUnit(Player(0), 'halt', -5800.0, -1400.0, 270.0)
    call Preload("PROBE START " + Tv_Round(GetStartLocationX(GetPlayerStartLocation(Player(0)))) + " " + Tv_Round(GetStartLocationY(GetPlayerStartLocation(Player(0)))))
    loop
        exitwhen p >= bj_MAX_PLAYER_SLOTS
        call TriggerRegisterPlayerUnitEvent(t, Player(p), EVENT_PLAYER_UNIT_SELL, null)
        set p = p + 1
    endloop
    call TriggerAddAction(t, function Tv_Sold)
    call ClearSelection()
    call SelectUnit(tv_foot, true)
    call SetCameraPosition(1500.0, -1000.0)
    call TimerStart(CreateTimer(), 3.0, false, function Tv_Go)
endfunction
