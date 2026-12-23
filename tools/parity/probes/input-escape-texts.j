// SCENE for input-probe.py (#3364): what a text draws for each character a script's escapes make. Every text is a letter,
// the case and a letter: "A\nB" with the escape, "\\" and an n joined to the two characters, |n, and the others.
//   s1 messages   s2 floating texts   s3 multiboard, leaderboard and timer window   s4 a dialog   s5 a quest (key F9)
//
// globals
//     string array et_text
//     integer et_n = 0
//     texttag et_tag = null
//     multiboard et_board = null
//     leaderboard et_lead = null
//     timerdialog et_timer = null
//     dialog et_dialog = null
//     quest et_quest = null
// endglobals

function ET_Add takes string s returns nothing
    set et_text[et_n] = I2S(et_n) + "A" + s + "B"
    set et_n = et_n + 1
endfunction

function ET_Texts takes nothing returns nothing
    call ET_Add("\n")
    call ET_Add("\\" + "n")
    call ET_Add("|n")
    call ET_Add("\r")
    call ET_Add("\r\n")
    call ET_Add("\t")
    call ET_Add("\b")
    call ET_Add("\f")
    call ET_Add("\"")
    call ET_Add("\\")
endfunction

function ET_Messages takes nothing returns nothing
    local integer i = 0
    loop
        exitwhen i == et_n
        call DisplayTimedTextToPlayer(Player(0), 0.0, 0.0, 20.0, et_text[i])
        set i = i + 1
    endloop
endfunction

function ET_Tags takes nothing returns nothing
    local integer i = 0
    loop
        exitwhen i == et_n
        set et_tag = CreateTextTag()
        call SetTextTagText(et_tag, et_text[i], 0.024)
        call SetTextTagPos(et_tag, GetStartLocationX(0) - 500.0 + 500.0 * ModuloInteger(i, 3), GetStartLocationY(0) + 400.0 - 200.0 * (i / 3), 0.0)
        call SetTextTagVisibility(et_tag, true)
        call SetTextTagPermanent(et_tag, true)
        set i = i + 1
    endloop
endfunction

function ET_Boards takes nothing returns nothing
    local integer i = 0
    local multiboarditem cell
    set et_board = CreateMultiboard()
    call MultiboardSetTitleText(et_board, et_text[1])
    call MultiboardSetColumnCount(et_board, 1)
    call MultiboardSetRowCount(et_board, et_n)
    loop
        exitwhen i == et_n
        set cell = MultiboardGetItem(et_board, i, 0)
        call MultiboardSetItemStyle(cell, true, false)
        call MultiboardSetItemWidth(cell, 0.12)
        call MultiboardSetItemValue(cell, et_text[i])
        call MultiboardReleaseItem(cell)
        set i = i + 1
    endloop
    call MultiboardDisplay(et_board, true)
    set et_timer = CreateTimerDialog(ip_clock)
    call TimerDialogSetTitle(et_timer, et_text[1])
    call TimerDialogDisplay(et_timer, true)
endfunction

function ET_Dialog takes nothing returns nothing
    local integer i = 0
    set et_dialog = DialogCreate()
    call DialogSetMessage(et_dialog, et_text[1])
    loop
        exitwhen i == et_n
        call DialogAddButton(et_dialog, et_text[i], 0)
        set i = i + 1
    endloop
    call DialogDisplay(Player(0), et_dialog, true)
endfunction

function ET_Quest takes nothing returns nothing
    local integer i = 0
    local string all = ""
    loop
        exitwhen i == et_n
        set all = all + et_text[i] + "|n"
        set i = i + 1
    endloop
    set et_quest = CreateQuest()
    call QuestSetTitle(et_quest, et_text[1])
    call QuestSetDescription(et_quest, all)
    call QuestSetRequired(et_quest, true)
    call QuestSetEnabled(et_quest, true)
endfunction

function Scene_Stage takes nothing returns nothing
    if ip_stage == 1 then
        call ET_Messages()
    elseif ip_stage == 2 then
        call ET_Tags()
    elseif ip_stage == 3 then
        call ET_Boards()
    elseif ip_stage == 4 then
        call ET_Dialog()
    elseif ip_stage == 5 then
        call ET_Quest()
    endif
endfunction

function Probe_Start takes nothing returns nothing
    call IP_Clean()
    call ET_Texts()
    call SetTimeOfDay(12.0)
    call SuspendTimeOfDay(true)
    call SetCameraPosition(GetStartLocationX(0), GetStartLocationY(0))
    call IP_Begin(40.0)
endfunction
