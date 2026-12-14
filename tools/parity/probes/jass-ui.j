//===========================================================================
// PROBE (JASS discovery): return values of the UI-object and container natives a map reads back.
//   g1 forces (ForceAddPlayer / ForceHasPlayer / ForForce order / ForceEnumPlayers / ForceEnumAllies and Enemies order,
//      ForceRemovePlayer of a non-member, duplicate adds), players (GetLocalPlayer, Player ids, race and name defaults).
//   g2 dialogs (button handles, clicked getters outside the event, DialogClear), leaderboards (item counts, player index,
//      a player added twice, remove, label and value setters), multiboards (row / column counts, items out of range),
//      quests (defaults of the flags, item completion), timer dialogs, textags.
//   g3 items: type, charges, owner and position defaults, SetItemCharges extremes, pawnable / droppable flags.
// Each risky native sits in its own ExecuteFunc thread. Values print as "tag key=value".
// Run: python3 tools/parity/probes/jass-multi.py tools/parity/probes/jass-ui.j build/jass/jass-ui
//
// globals
//     string probe_for = ""
// endglobals
//===========================================================================
function Probe_P takes string s returns nothing
    call Preload("PROBE " + s)
endfunction

function Probe_B takes boolean b returns string
    if b then
        return "T"
    endif
    return "F"
endfunction

function Probe_N takes string s returns string
    if s == null then
        return "<null>"
    endif
    return "[" + s + "]"
endfunction

function Probe_R3 takes real r returns string
    return R2SW(r, 1, 3)
endfunction

function Probe_ForCb takes nothing returns nothing
    set probe_for = probe_for + I2S(GetPlayerId(GetEnumPlayer())) + ","
endfunction

function Probe_ShowForce takes string name, force f returns nothing
    set probe_for = ""
    call ForForce(f, function Probe_ForCb)
    call Probe_P("force " + name + " for=" + probe_for)
endfunction

function Probe_FilterEven takes nothing returns boolean
    return ModuloInteger(GetPlayerId(GetFilterPlayer()), 2) == 0
endfunction

function Probe_Forces takes nothing returns nothing
    local force f = CreateForce()
    local force h = CreateForce()
    call Probe_P("forces begin")
    call Probe_ShowForce("empty", f)
    call ForceAddPlayer(f, Player(3))
    call ForceAddPlayer(f, Player(1))
    call ForceAddPlayer(f, Player(2))
    call ForceAddPlayer(f, Player(1))
    call Probe_ShowForce("add 3,1,2,1", f)
    call Probe_P("has 1=" + Probe_B(IsPlayerInForce(Player(1), f)) + " has 0=" + Probe_B(IsPlayerInForce(Player(0), f)))
    call ForceRemovePlayer(f, Player(5))
    call ForceRemovePlayer(f, Player(1))
    call Probe_ShowForce("remove 5 (not member), 1", f)
    call ForceAddPlayer(f, Player(0))
    call ForceAddPlayer(f, Player(15))
    call ForceAddPlayer(f, Player(12))
    call Probe_ShowForce("add 0, 15, 12", f)
    call ForceEnumPlayers(h, null)
    call Probe_ShowForce("enum all players null", h)
    call ForceClear(h)
    call ForceEnumPlayers(h, Filter(function Probe_FilterEven))
    call Probe_ShowForce("enum even filter", h)
    call ForceClear(h)
    call ForceEnumAllies(h, Player(0), null)
    call Probe_ShowForce("allies of 0", h)
    call ForceClear(h)
    call ForceEnumEnemies(h, Player(0), null)
    call Probe_ShowForce("enemies of 0", h)
    call ForceEnumEnemies(h, Player(0), null)
    call Probe_ShowForce("enemies of 0 again (not cleared)", h)
    call ForceClear(h)
    call ForceEnumAllies(h, Player(12), null)
    call Probe_ShowForce("allies of 12", h)
    call DestroyForce(f)
    call Probe_P("local player id=" + I2S(GetPlayerId(GetLocalPlayer())))
    call Probe_P("forces end")
endfunction

function Probe_Leaderboard takes nothing returns nothing
    local leaderboard lb = CreateLeaderboard()
    call Probe_P("lb begin")
    call Probe_P("lb count empty=" + I2S(LeaderboardGetItemCount(lb)) + " has p0=" + Probe_B(LeaderboardHasPlayerItem(lb, Player(0))) + " index p0=" + I2S(LeaderboardGetPlayerIndex(lb, Player(0))) + " label=" + Probe_N(LeaderboardGetLabelText(lb)))
    call LeaderboardAddItem(lb, "Alice", 10, Player(0))
    call LeaderboardAddItem(lb, "Bob", 20, Player(1))
    call LeaderboardAddItem(lb, "AliceAgain", 30, Player(0))
    call Probe_P("lb count=" + I2S(LeaderboardGetItemCount(lb)) + " index p0=" + I2S(LeaderboardGetPlayerIndex(lb, Player(0))) + " p1=" + I2S(LeaderboardGetPlayerIndex(lb, Player(1))) + " p2=" + I2S(LeaderboardGetPlayerIndex(lb, Player(2))) + " has p1=" + Probe_B(LeaderboardHasPlayerItem(lb, Player(1))))
    call LeaderboardSetLabel(lb, "Title")
    call Probe_P("lb label=" + Probe_N(LeaderboardGetLabelText(lb)))
    call LeaderboardSortItemsByValue(lb, false)
    call Probe_P("lb sorted desc index p0=" + I2S(LeaderboardGetPlayerIndex(lb, Player(0))) + " p1=" + I2S(LeaderboardGetPlayerIndex(lb, Player(1))))
    call LeaderboardSortItemsByValue(lb, true)
    call Probe_P("lb sorted asc index p0=" + I2S(LeaderboardGetPlayerIndex(lb, Player(0))) + " p1=" + I2S(LeaderboardGetPlayerIndex(lb, Player(1))))
    call LeaderboardSetItemValue(lb, LeaderboardGetPlayerIndex(lb, Player(1)), 5)
    call LeaderboardSortItemsByValue(lb, false)
    call Probe_P("lb after value 5 sorted desc index p0=" + I2S(LeaderboardGetPlayerIndex(lb, Player(0))) + " p1=" + I2S(LeaderboardGetPlayerIndex(lb, Player(1))))
    call LeaderboardRemovePlayerItem(lb, Player(1))
    call Probe_P("lb after remove p1 count=" + I2S(LeaderboardGetItemCount(lb)) + " has p1=" + Probe_B(LeaderboardHasPlayerItem(lb, Player(1))))
    call LeaderboardClear(lb)
    call Probe_P("lb cleared count=" + I2S(LeaderboardGetItemCount(lb)))
    call PlayerSetLeaderboard(Player(0), lb)
    call Probe_P("player leaderboard set same=" + Probe_B(PlayerGetLeaderboard(Player(0)) == lb) + " other null=" + Probe_B(PlayerGetLeaderboard(Player(1)) == null))
    call DestroyLeaderboard(lb)
    call Probe_P("lb end")
endfunction

function Probe_Dialog takes nothing returns nothing
    local dialog d = DialogCreate()
    local button b1
    local button b2
    local button b3
    call Probe_P("dialog begin")
    set b1 = DialogAddButton(d, "One", 'O')
    set b2 = DialogAddButton(d, "Two", 'T')
    set b3 = DialogAddQuitButton(d, true, "Quit", 'Q')
    call Probe_P("buttons distinct=" + Probe_B(b1 != b2 and b2 != b3) + " non null=" + Probe_B(b1 != null) + " ids consecutive=" + Probe_B(GetHandleId(b2) - GetHandleId(b1) == 1))
    call Probe_P("clicked button null=" + Probe_B(GetClickedButton() == null) + " clicked dialog null=" + Probe_B(GetClickedDialog() == null))
    call DialogSetMessage(d, "Message")
    call DialogClear(d)
    call Probe_P("after clear: old button still non null=" + Probe_B(b1 != null))
    set b1 = DialogAddButton(d, "New", 'N')
    call Probe_P("new button non null=" + Probe_B(b1 != null))
    call DialogDestroy(d)
    call Probe_P("dialog end")
endfunction

function Probe_Multiboard takes nothing returns nothing
    local multiboard mb = CreateMultiboard()
    local multiboarditem it
    call Probe_P("mb begin")
    call Probe_P("mb defaults rows=" + I2S(MultiboardGetRowCount(mb)) + " cols=" + I2S(MultiboardGetColumnCount(mb)) + " title=" + Probe_N(MultiboardGetTitleText(mb)))
    call MultiboardSetRowCount(mb, 3)
    call MultiboardSetColumnCount(mb, 2)
    call Probe_P("mb 3x2 rows=" + I2S(MultiboardGetRowCount(mb)) + " cols=" + I2S(MultiboardGetColumnCount(mb)))
    call MultiboardSetTitleText(mb, "Title")
    call Probe_P("mb title=" + Probe_N(MultiboardGetTitleText(mb)))
    set it = MultiboardGetItem(mb, 0, 0)
    call Probe_P("mb item 0,0 non null=" + Probe_B(it != null))
    set it = MultiboardGetItem(mb, 2, 1)
    call Probe_P("mb item 2,1 non null=" + Probe_B(it != null))
    call MultiboardSetRowCount(mb, 1)
    call Probe_P("mb shrunk rows=" + I2S(MultiboardGetRowCount(mb)))
    call MultiboardSetRowCount(mb, 0)
    call Probe_P("mb rows 0=" + I2S(MultiboardGetRowCount(mb)))
    call MultiboardSetRowCount(mb, -2)
    call Probe_P("mb rows -2=" + I2S(MultiboardGetRowCount(mb)))
    call MultiboardSetRowCount(mb, 100)
    call Probe_P("mb rows 100=" + I2S(MultiboardGetRowCount(mb)))
    call MultiboardSetColumnCount(mb, 50)
    call Probe_P("mb cols 50=" + I2S(MultiboardGetColumnCount(mb)))
    call DestroyMultiboard(mb)
    call Probe_P("mb end")
endfunction

function Probe_MbOob takes nothing returns nothing
    local multiboard mb = CreateMultiboard()
    call Probe_P("mboob begin")
    call MultiboardSetRowCount(mb, 3)
    call MultiboardSetColumnCount(mb, 2)
    call Probe_P("mboob item 5,5 null=" + Probe_B(MultiboardGetItem(mb, 5, 5) == null))
    call Probe_P("mboob item -1,0 null=" + Probe_B(MultiboardGetItem(mb, -1, 0) == null))
endfunction

function Probe_Quest takes nothing returns nothing
    local quest q = CreateQuest()
    local questitem qi
    call Probe_P("quest begin")
    call Probe_P("quest defaults completed=" + Probe_B(IsQuestCompleted(q)) + " failed=" + Probe_B(IsQuestFailed(q)) + " discovered=" + Probe_B(IsQuestDiscovered(q)) + " enabled=" + Probe_B(IsQuestEnabled(q)) + " required=" + Probe_B(IsQuestRequired(q)))
    call QuestSetCompleted(q, true)
    call QuestSetFailed(q, true)
    call Probe_P("quest completed+failed=" + Probe_B(IsQuestCompleted(q)) + "," + Probe_B(IsQuestFailed(q)))
    call QuestSetDiscovered(q, true)
    call QuestSetEnabled(q, false)
    call QuestSetRequired(q, false)
    call Probe_P("quest discovered=" + Probe_B(IsQuestDiscovered(q)) + " enabled=" + Probe_B(IsQuestEnabled(q)) + " required=" + Probe_B(IsQuestRequired(q)))
    set qi = QuestCreateItem(q)
    call Probe_P("questitem completed default=" + Probe_B(IsQuestItemCompleted(qi)))
    call QuestItemSetCompleted(qi, true)
    call Probe_P("questitem completed=" + Probe_B(IsQuestItemCompleted(qi)))
    call DestroyQuest(q)
    call Probe_P("quest end")
endfunction

function Probe_Items takes nothing returns nothing
    local item it = CreateItem('ratc', 100.0, 200.0)
    local item pot = CreateItem('phea', 300.0, 400.0)
    call Probe_P("items begin")
    call Probe_P("ratc type=" + I2S(GetHandleId(GetItemType(it))) + " charges=" + I2S(GetItemCharges(it)) + " level=" + I2S(GetItemLevel(it)) + " x=" + Probe_R3(GetItemX(it)) + " y=" + Probe_R3(GetItemY(it)) + " owner null=" + Probe_B(GetItemPlayer(it) == null) + " visible=" + Probe_B(IsItemVisible(it)) + " pawnable=" + Probe_B(IsItemPawnable(it)) + " powerup=" + Probe_B(IsItemPowerup(it)) + " invulnerable=" + Probe_B(IsItemInvulnerable(it)))
    call Probe_P("phea type=" + I2S(GetHandleId(GetItemType(pot))) + " charges=" + I2S(GetItemCharges(pot)) + " typeid=" + I2S(GetItemTypeId(pot)))
    call SetItemCharges(pot, -5)
    call Probe_P("charges -5=" + I2S(GetItemCharges(pot)))
    call SetItemCharges(pot, 100)
    call Probe_P("charges 100=" + I2S(GetItemCharges(pot)))
    call SetItemCharges(pot, 0)
    call Probe_P("charges 0=" + I2S(GetItemCharges(pot)) + " still exists=" + Probe_B(GetItemTypeId(pot) == 'phea'))
    call SetItemPlayer(it, Player(3), true)
    call Probe_P("set item player 3 -> " + I2S(GetPlayerId(GetItemPlayer(it))))
    call SetItemPosition(it, 500.0, 600.0)
    call Probe_P("set position x=" + Probe_R3(GetItemX(it)) + " y=" + Probe_R3(GetItemY(it)))
    call SetItemVisible(it, false)
    call Probe_P("hidden visible=" + Probe_B(IsItemVisible(it)))
    call SetItemInvulnerable(it, true)
    call Probe_P("invulnerable set=" + Probe_B(IsItemInvulnerable(it)))
    call SetItemDroppable(it, false)
    call SetItemPawnable(it, false)
    call Probe_P("pawnable=" + Probe_B(IsItemPawnable(it)))
    call RemoveItem(it)
    call Probe_P("removed type id=" + I2S(GetItemTypeId(it)) + " x=" + Probe_R3(GetItemX(it)))
    call Probe_P("items end")
endfunction

function Probe_F1 takes nothing returns nothing
    call Probe_P("g1 done S end")
    call PreloadGenEnd("jass-ui-g1.txt")
    call PreloadGenClear()
    call PreloadGenStart()
endfunction

function Probe_F2 takes nothing returns nothing
    call Probe_P("g2 done S end")
    call PreloadGenEnd("jass-ui-g2.txt")
    call PreloadGenClear()
    call PreloadGenStart()
endfunction

function Probe_F3 takes nothing returns nothing
    call Probe_P("g3 done S end")
    call PreloadGenEnd("jass-ui-g3.txt")
    call PreloadGenClear()
    call PreloadGenStart()
endfunction

function Probe_End takes nothing returns nothing
    call Probe_P("done S end")
    call PreloadGenEnd("jass-ui.txt")
endfunction

function Probe_Run takes nothing returns nothing
    call ExecuteFunc("Probe_Forces")
    call Probe_F1()
    call ExecuteFunc("Probe_Leaderboard")
    call ExecuteFunc("Probe_Dialog")
    call ExecuteFunc("Probe_Multiboard")
    call ExecuteFunc("Probe_Quest")
    call Probe_F2()
    call ExecuteFunc("Probe_Items")
    call Probe_F3()
    call ExecuteFunc("Probe_MbOob")
    call TimerStart(CreateTimer(), 0.5, false, function Probe_End)
endfunction

function Probe_Start takes nothing returns nothing
    call PreloadGenClear()
    call PreloadGenStart()
    call TimerStart(CreateTimer(), 0.5, false, function Probe_Run)
endfunction
