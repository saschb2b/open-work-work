// SCENE for input-probe.py (#3306): the gold in the info panel of a Gold Mine, an Entangled one and a Haunted one. Chat
// line sN makes one mine of 5000 gold and selects it; 3 s later the script sets its gold to 4321. The script file takes a
// picture before and one after.
// Rows: gold and GetResourceAmount of the selected unit, once it is selected and whenever that changes.
//   s1  the player's Entangled Gold Mine without a Wisp
//   s2  the player's Haunted Gold Mine without an Acolyte
//   s3  the same with two Acolytes at work
//   s4  an enemy's Entangled Gold Mine without a Wisp
//   s5  the same with two Wisps
//   s6  an enemy's Haunted Gold Mine
//   s7  an ally's Entangled Gold Mine with two Wisps
//   s8  a plain Gold Mine
// globals
//     unit mg_mine = null
//     unit mg_shown = null
//     integer mg_gold = -1
//     player mg_owner = null
//     real mg_x = 0.0
//     real mg_y = 0.0
// endglobals

function MG_Add takes unit u, string name returns unit
    set ip_made[ip_mades] = IP_Tag(u, name)
    set ip_mades = ip_mades + 1
    return u
endfunction

function MG_FindMine takes nothing returns nothing
    if GetUnitTypeId(GetEnumUnit()) == 'egol' then
        set mg_shown = MG_Add(GetEnumUnit(), "mine")
    endif
endfunction

function MG_Entangled takes boolean wisps returns nothing
    local group g = CreateGroup()
    local unit a = MG_Add(CreateUnit(mg_owner, 'ewsp', mg_x + 400.0, mg_y, 0.0), "a")
    local unit b = MG_Add(CreateUnit(mg_owner, 'ewsp', mg_x + 400.0, mg_y + 100.0, 0.0), "b")
    set mg_mine = MG_Add(CreateUnit(Player(PLAYER_NEUTRAL_PASSIVE), 'ngol', mg_x, mg_y, 270.0), "under")
    call SetResourceAmount(mg_mine, 5000)
    call IssueTargetOrder(MG_Add(CreateUnit(mg_owner, 'etol', mg_x, mg_y + 640.0, 270.0), "tree"), "entangleinstant", mg_mine)
    call TriggerSleepAction(6.0)
    call GroupEnumUnitsInRange(g, mg_x, mg_y, 1000.0, null)
    call ForGroup(g, function MG_FindMine)
    call DestroyGroup(g)
    if wisps then
        call IssueTargetOrder(a, "harvest", mg_shown)
        call TriggerSleepAction(2.0)
        call IssueTargetOrder(b, "harvest", mg_shown)
        call TriggerSleepAction(2.0)
    endif
    set g = null
    set a = null
    set b = null
endfunction

function MG_Haunted takes boolean acolytes returns nothing
    set mg_mine = MG_Add(CreateBlightedGoldmine(mg_owner, mg_x, mg_y, 270.0), "mine")
    set mg_shown = mg_mine
    call SetResourceAmount(mg_mine, 5000)
    if acolytes then
        call IssueTargetOrder(MG_Add(CreateUnit(mg_owner, 'uaco', mg_x + 350.0, mg_y, 180.0), "a"), "harvest", mg_mine)
        call IssueTargetOrder(MG_Add(CreateUnit(mg_owner, 'uaco', mg_x + 350.0, mg_y + 100.0, 180.0), "b"), "harvest", mg_mine)
    endif
    call TriggerSleepAction(6.0)
endfunction

function MG_Look takes nothing returns nothing
    local integer gold
    if ip_keep or mg_shown == null then
        return
    endif
    set gold = GetResourceAmount(mg_shown)
    if gold != mg_gold then
        set mg_gold = gold
        call IP_Row("gold " + I2S(gold))
    endif
endfunction

function Scene_Stage takes nothing returns nothing
    local integer n = ip_stage
    set ip_keep = true
    set mg_shown = null
    call IP_Clean()
    set mg_owner = Player(0)
    if n >= 4 and n <= 7 then
        set mg_owner = Player(1)
    endif
    call SetPlayerAlliance(Player(1), Player(0), ALLIANCE_PASSIVE, n == 7)
    call SetPlayerAlliance(Player(0), Player(1), ALLIANCE_PASSIVE, n == 7)
    if n == 1 or n == 4 or n == 5 or n == 7 then
        call MG_Entangled(n == 5 or n == 7)
    elseif n == 8 then
        set mg_mine = MG_Add(CreateUnit(Player(PLAYER_NEUTRAL_PASSIVE), 'ngol', mg_x, mg_y, 270.0), "mine")
        set mg_shown = mg_mine
        call SetResourceAmount(mg_mine, 5000)
        call TriggerSleepAction(6.0)
    else
        call MG_Haunted(n == 3)
    endif
    call ClearSelection()
    call SelectUnit(mg_shown, true)
    set mg_gold = -1
    set ip_keep = false
    call MG_Look()
    call TriggerSleepAction(3.0)
    call SetResourceAmount(mg_mine, 4321)
endfunction

function Probe_Start takes nothing returns nothing
    call IP_Clean()
    set mg_x = I2R(R2I(GetStartLocationX(0) / 128.0)) * 128.0
    set mg_y = I2R(R2I(GetStartLocationY(0) / 128.0)) * 128.0
    call SetTimeOfDay(12.0)
    call SuspendTimeOfDay(true)
    call FogEnable(false)
    call FogMaskEnable(false)
    call SetCameraPosition(mg_x, mg_y)
    call TimerStart(CreateTimer(), 0.05, true, function MG_Look)
    call IP_Begin(150.0)
endfunction
