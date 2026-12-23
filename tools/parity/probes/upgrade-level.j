// What a computer's GetUpgradeLevel and its two prices read while a research is under way, behind another in the queue,
// after it was cancelled, after its building died, for the second and third level and at the last one (#3016).
// Rows: the step, GetPlayerTechCount, then the level and the gold and lumber prices the computer's script read (777: none).
// Run with: python3 tools/oww.py parity upgrade-level --timeout 200 --import Scripts/upgrade-level.ai=tools/parity/probes/upgrade-level.ai
// globals
//     integer ul_step = 0
//     integer ul_id = 'Rhme'
//     string ul_name = ""
//     unit ul_one = null
//     unit ul_two = null
// endglobals

function UL_Remove takes nothing returns nothing
    call RemoveUnit(GetEnumUnit())
endfunction

function UL_Read takes nothing returns nothing
    local integer level = GetPlayerState(Player(11), PLAYER_STATE_RESOURCE_GOLD)
    local integer gold = GetPlayerState(Player(11), PLAYER_STATE_RESOURCE_LUMBER)
    local integer wood = GetPlayerState(Player(10), PLAYER_STATE_RESOURCE_LUMBER)
    call Preload("PROBE " + ul_name + ": " + I2S(GetPlayerTechCount(Player(1), ul_id, true)) + " reads " + I2S(level) + " costs " + I2S(gold) + "/" + I2S(wood))
endfunction

function UL_Ask takes string name, integer id returns nothing
    set ul_name = name
    set ul_id = id
    call SetPlayerState(Player(11), PLAYER_STATE_RESOURCE_GOLD, 777)
    call SetPlayerState(Player(11), PLAYER_STATE_RESOURCE_LUMBER, 777)
    call SetPlayerState(Player(10), PLAYER_STATE_RESOURCE_LUMBER, 777)
    call CommandAI(Player(1), 1, id)
endfunction

function UL_Next takes nothing returns nothing
    if ul_step > 0 then
        call UL_Read()
    endif
    set ul_step = ul_step + 1
    if ul_step == 1 then
        call UL_Ask("idle", 'Rhme')
    elseif ul_step == 2 then
        call IssueImmediateOrderById(ul_one, 'Rhme')
        call UL_Ask("first under way", 'Rhme')
    elseif ul_step == 3 then
        call IssueImmediateOrderById(ul_one, 'Rhar')
        call UL_Ask("queued behind it", 'Rhar')
    elseif ul_step == 4 then
        call IssueImmediateOrderById(ul_one, 851976)
        call IssueImmediateOrderById(ul_one, 851976)
        call UL_Ask("cancelled", 'Rhme')
    elseif ul_step == 5 then
        call UL_Ask("cancelled in the queue", 'Rhar')
    elseif ul_step == 6 then
        call SetPlayerTechResearched(Player(1), 'Rhme', 1)
        call UL_Ask("level 1 set", 'Rhme')
    elseif ul_step == 7 then
        call IssueImmediateOrderById(ul_one, 'Rhme')
        call UL_Ask("second under way", 'Rhme')
    elseif ul_step == 8 then
        call KillUnit(ul_one)
        call UL_Ask("its smith killed", 'Rhme')
    elseif ul_step == 9 then
        call SetPlayerTechResearched(Player(1), 'Rhme', 2)
        call IssueImmediateOrderById(ul_two, 'Rhme')
        call UL_Ask("third under way", 'Rhme')
    elseif ul_step == 10 then
        call RemoveUnit(ul_two)
        call UL_Ask("its smith removed", 'Rhme')
    elseif ul_step == 11 then
        call SetPlayerTechResearched(Player(1), 'Rhme', 3)
        call UL_Ask("all in", 'Rhme')
    else
        call Preload("PROBE done S end")
        call PreloadGenEnd("upgrade-level.txt")
        call PauseTimer(GetExpiredTimer())
    endif
endfunction

function UL_Start takes nothing returns nothing
    call TimerStart(CreateTimer(), 0.8, true, function UL_Next)
endfunction

function Probe_Start takes nothing returns nothing
    local group g = CreateGroup()
    call PreloadGenClear()
    call PreloadGenStart()
    call GroupEnumUnitsOfPlayer(g, Player(1), null)
    call ForGroup(g, function UL_Remove)
    call DestroyGroup(g)
    call SetPlayerState(Player(1), PLAYER_STATE_RESOURCE_GOLD, 20000)
    call SetPlayerState(Player(1), PLAYER_STATE_RESOURCE_LUMBER, 20000)
    call CreateUnit(Player(1), 'hcas', GetStartLocationX(1), GetStartLocationY(1), 270.0)
    set ul_one = CreateUnit(Player(1), 'hbla', GetStartLocationX(1) + 900.0, GetStartLocationY(1) - 500.0, 270.0)
    set ul_two = CreateUnit(Player(1), 'hbla', GetStartLocationX(1) + 900.0, GetStartLocationY(1) + 500.0, 270.0)
    call StartMeleeAI(Player(1), "Scripts\\upgrade-level.ai")
    call TimerStart(CreateTimer(), 2.0, false, function UL_Start)
endfunction
