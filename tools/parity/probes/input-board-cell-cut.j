// Scene for input-probe.py (issue #2987): what cuts a multiboard cell's text: rows of "Inactive" in cells of 0.024 + 0.001 a row.
//   1 beside a cell with "I"    2 beside an empty cell    3 beside a cell with an icon    4 with an icon before the word, beside "I"
//   5 the last column of the board    6 "Inactive" and "I" as 1, the second column shown but without text    7 as 1 with a sentence
//
// globals
//     multiboard array bp_table
//     boolean bp_made = false
// endglobals
function Bp_Cell takes multiboard board, integer row, integer column, string text, boolean icon, real width returns nothing
    local multiboarditem cell = MultiboardGetItem(board, row, column)
    call MultiboardSetItemStyle(cell, text != "", icon)
    call MultiboardSetItemIcon(cell, "ReplaceableTextures\\CommandButtons\\BTNFootman.blp")
    call MultiboardSetItemValue(cell, text)
    call MultiboardSetItemWidth(cell, width)
    call MultiboardReleaseItem(cell)
    set cell = null
endfunction

function Bp_Table takes integer slot, integer columns, string text, boolean icon, string beside, boolean pic returns nothing
    local integer r = 0
    set bp_table[slot] = CreateMultiboard()
    call MultiboardSetRowCount(bp_table[slot], 12)
    call MultiboardSetColumnCount(bp_table[slot], columns)
    call MultiboardSetTitleText(bp_table[slot], "T")
    loop
        exitwhen r > 11
        call Bp_Cell(bp_table[slot], r, 0, text, icon, 0.024 + 0.001 * r)
        if columns > 1 then
            call Bp_Cell(bp_table[slot], r, 1, beside, pic, 0.05)
        endif
        set r = r + 1
    endloop
endfunction

function Bp_Make takes nothing returns nothing
    set bp_made = true
    call Bp_Table(1, 2, "Inactive", false, "I", false)
    call Bp_Table(2, 2, "Inactive", false, "", false)
    call Bp_Table(3, 2, "Inactive", false, "", true)
    call Bp_Table(4, 2, "Inactive", true, "I", false)
    call Bp_Table(5, 1, "Inactive", false, "", false)
    call Bp_Table(6, 2, "Inactive", false, " ", false)
    call Bp_Table(7, 2, "Inact ive and so on", false, "I", false)
endfunction

function Scene_Stage takes nothing returns nothing
    local integer i = 1
    if not bp_made then
        call Bp_Make()
    endif
    loop
        exitwhen i > 7
        call MultiboardDisplay(bp_table[i], false)
        set i = i + 1
    endloop
    call MultiboardDisplay(bp_table[ip_stage], true)
endfunction

function Probe_Start takes nothing returns nothing
    call SetTimeOfDay(12.0)
    call SetTimeOfDayScale(0.0)
    call IP_Begin(90.0)
endfunction
