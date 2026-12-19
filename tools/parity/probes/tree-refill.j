// The order in which a computer's woodcutters take the trees of their town after some are gone and others stand up
// (#2725). Each stand gets eight Peasants, then the gone and new trees and eight more Peasants a second later. A row
// names the trees by creation number, first pass | second pass.
// Run with: python3 tools/oww.py parity tree-refill --stock "Maps/(2)PlunderIsle.w3m" --import Scripts/tree-refill.ai=tools/parity/probes/tree-refill.ai
// globals
//     integer tr_n = 0
//     boolean tr_second = false
//     string tr_name = ""
//     string tr_seen = ""
//     string tr_first = ""
//     real tr_x = 0.0
//     real tr_y = 0.0
//     destructable array tr_tree
// endglobals

function TR_Tree takes integer i, real x, real y returns nothing
    set tr_tree[i] = CreateDestructable('LTlt', tr_x + x, tr_y + y, 270.0, 1.0, 0)
endfunction

function TR_Old1 takes nothing returns nothing
    call TR_Tree(1, 256.0, -448.0)
    call TR_Tree(2, 576.0, -832.0)
    call TR_Tree(3, -768.0, -640.0)
    call TR_Tree(4, 1024.0, -192.0)
    call TR_Tree(5, -768.0, -64.0)
    call TR_Tree(6, -704.0, 704.0)
    call TR_Tree(7, -128.0, -832.0)
    call TR_Tree(8, -512.0, 128.0)
endfunction

function TR_New1 takes nothing returns nothing
    set tr_name = "8 trees, 2 gone, 2 new"
    call KillDestructable(tr_tree[3])
    call KillDestructable(tr_tree[4])
    call TR_Tree(9, 640.0, -448.0)
    call TR_Tree(10, -320.0, -640.0)
endfunction

function TR_Old2 takes nothing returns nothing
    call TR_Tree(1, -640.0, -768.0)
    call TR_Tree(2, -832.0, -192.0)
    call TR_Tree(3, -704.0, 192.0)
    call TR_Tree(4, 768.0, 128.0)
    call TR_Tree(5, -768.0, -576.0)
    call TR_Tree(6, -384.0, 320.0)
    call TR_Tree(7, 64.0, 896.0)
    call TR_Tree(8, 128.0, 512.0)
endfunction

function TR_New2 takes nothing returns nothing
    set tr_name = "8 trees, 1 gone, 1 new"
    call KillDestructable(tr_tree[8])
    call TR_Tree(9, 384.0, -960.0)
endfunction

function TR_Old3 takes nothing returns nothing
    call TR_Tree(1, 384.0, -384.0)
    call TR_Tree(2, -832.0, -192.0)
    call TR_Tree(3, 128.0, -512.0)
    call TR_Tree(4, -64.0, 576.0)
    call TR_Tree(5, -704.0, -384.0)
    call TR_Tree(6, 704.0, 64.0)
    call TR_Tree(7, 512.0, -128.0)
    call TR_Tree(8, -448.0, -704.0)
endfunction

function TR_New3 takes nothing returns nothing
    set tr_name = "8 trees, 3 gone, 1 new"
    call KillDestructable(tr_tree[2])
    call KillDestructable(tr_tree[4])
    call KillDestructable(tr_tree[6])
    call TR_Tree(9, -320.0, -448.0)
endfunction

function TR_Old4 takes nothing returns nothing
    call TR_Tree(1, 128.0, -1024.0)
    call TR_Tree(2, -448.0, 640.0)
    call TR_Tree(3, 576.0, -832.0)
    call TR_Tree(4, -256.0, -768.0)
    call TR_Tree(5, -192.0, 768.0)
    call TR_Tree(6, -384.0, -576.0)
    call TR_Tree(7, 320.0, -832.0)
    call TR_Tree(8, -768.0, -192.0)
endfunction

function TR_New4 takes nothing returns nothing
    set tr_name = "8 trees, 1 gone, 3 new"
    call KillDestructable(tr_tree[8])
    call TR_Tree(9, 512.0, -448.0)
    call TR_Tree(10, 0.0, 384.0)
    call TR_Tree(11, -576.0, -576.0)
endfunction

function TR_Old5 takes nothing returns nothing
    call TR_Tree(1, 896.0, 192.0)
    call TR_Tree(2, -704.0, -448.0)
    call TR_Tree(3, -640.0, 320.0)
    call TR_Tree(4, 0.0, 896.0)
    call TR_Tree(5, -384.0, -960.0)
    call TR_Tree(6, -192.0, 448.0)
    call TR_Tree(7, 192.0, -704.0)
    call TR_Tree(8, 0.0, 448.0)
endfunction

function TR_New5 takes nothing returns nothing
    set tr_name = "8 trees, 4 gone, 2 new"
    call KillDestructable(tr_tree[3])
    call KillDestructable(tr_tree[4])
    call KillDestructable(tr_tree[5])
    call KillDestructable(tr_tree[8])
    call TR_Tree(9, -384.0, 384.0)
    call TR_Tree(10, 576.0, -128.0)
endfunction

function TR_Old6 takes nothing returns nothing
    call TR_Tree(1, 64.0, 896.0)
    call TR_Tree(2, -704.0, -128.0)
    call TR_Tree(3, 896.0, -256.0)
    call TR_Tree(4, -704.0, -576.0)
    call TR_Tree(5, 512.0, -256.0)
    call TR_Tree(6, -704.0, 576.0)
    call TR_Tree(7, -704.0, -384.0)
    call TR_Tree(8, -384.0, -512.0)
endfunction

function TR_New6 takes nothing returns nothing
    set tr_name = "8 trees, 0 gone, 2 new"
    call TR_Tree(9, 832.0, -448.0)
    call TR_Tree(10, 704.0, -256.0)
endfunction

function TR_Old7 takes nothing returns nothing
    call TR_Tree(1, -192.0, -960.0)
    call TR_Tree(2, 128.0, 1024.0)
    call TR_Tree(3, 0.0, 640.0)
    call TR_Tree(4, -512.0, -832.0)
    call TR_Tree(5, -512.0, -448.0)
endfunction

function TR_New7 takes nothing returns nothing
    set tr_name = "5 trees, 5 gone, 2 new"
    call KillDestructable(tr_tree[1])
    call KillDestructable(tr_tree[2])
    call KillDestructable(tr_tree[3])
    call KillDestructable(tr_tree[4])
    call KillDestructable(tr_tree[5])
    call TR_Tree(6, 768.0, -320.0)
    call TR_Tree(7, -320.0, -448.0)
endfunction

function TR_Old8 takes nothing returns nothing
    call TR_Tree(1, -832.0, -64.0)
    call TR_Tree(2, -256.0, 768.0)
    call TR_Tree(3, -512.0, 640.0)
    call TR_Tree(4, 704.0, -768.0)
    call TR_Tree(5, -576.0, -448.0)
endfunction

function TR_New8 takes nothing returns nothing
    set tr_name = "5 trees, 3 gone, 1 new"
    call KillDestructable(tr_tree[2])
    call KillDestructable(tr_tree[3])
    call KillDestructable(tr_tree[4])
    call TR_Tree(6, 448.0, -448.0)
endfunction

function TR_Old9 takes nothing returns nothing
    call TR_Tree(1, -128.0, -640.0)
    call TR_Tree(2, -384.0, -128.0)
    call TR_Tree(3, -384.0, 704.0)
    call TR_Tree(4, -256.0, 384.0)
endfunction

function TR_New9 takes nothing returns nothing
    set tr_name = "4 trees, 0 gone, 2 new"
    call TR_Tree(5, 256.0, -704.0)
    call TR_Tree(6, 128.0, 1024.0)
endfunction

function TR_Old10 takes nothing returns nothing
    call TR_Tree(1, -768.0, -576.0)
    call TR_Tree(2, -128.0, -640.0)
    call TR_Tree(3, -704.0, 0.0)
    call TR_Tree(4, 64.0, -896.0)
    call TR_Tree(5, -512.0, 704.0)
    call TR_Tree(6, 0.0, 576.0)
    call TR_Tree(7, -832.0, -320.0)
    call TR_Tree(8, 704.0, -768.0)
    call TR_Tree(9, 640.0, 64.0)
    call TR_Tree(10, -512.0, -896.0)
    call TR_Tree(11, -384.0, 0.0)
    call TR_Tree(12, 128.0, 768.0)
endfunction

function TR_New10 takes nothing returns nothing
    set tr_name = "12 trees, 3 gone, 2 new"
    call KillDestructable(tr_tree[1])
    call KillDestructable(tr_tree[11])
    call KillDestructable(tr_tree[12])
    call TR_Tree(13, 64.0, 384.0)
    call TR_Tree(14, -960.0, 0.0)
endfunction

function TR_Old11 takes nothing returns nothing
    call TR_Tree(1, -64.0, 768.0)
    call TR_Tree(2, -640.0, 704.0)
    call TR_Tree(3, 1024.0, 192.0)
    call TR_Tree(4, 384.0, -832.0)
    call TR_Tree(5, -768.0, 0.0)
    call TR_Tree(6, 704.0, -384.0)
    call TR_Tree(7, 128.0, -896.0)
    call TR_Tree(8, -384.0, 64.0)
    call TR_Tree(9, 0.0, 448.0)
    call TR_Tree(10, -64.0, -896.0)
    call TR_Tree(11, 384.0, -320.0)
    call TR_Tree(12, -64.0, 1024.0)
endfunction

function TR_New11 takes nothing returns nothing
    set tr_name = "12 trees, 6 gone, 0 new"
    call KillDestructable(tr_tree[1])
    call KillDestructable(tr_tree[2])
    call KillDestructable(tr_tree[3])
    call KillDestructable(tr_tree[4])
    call KillDestructable(tr_tree[5])
    call KillDestructable(tr_tree[11])
endfunction

function TR_Old12 takes nothing returns nothing
    call TR_Tree(1, -960.0, 192.0)
    call TR_Tree(2, -704.0, -448.0)
    call TR_Tree(3, 128.0, -448.0)
    call TR_Tree(4, -960.0, -128.0)
    call TR_Tree(5, -896.0, -512.0)
    call TR_Tree(6, 448.0, -640.0)
    call TR_Tree(7, -64.0, 960.0)
    call TR_Tree(8, 0.0, -1024.0)
    call TR_Tree(9, 0.0, -768.0)
    call TR_Tree(10, 896.0, 128.0)
    call TR_Tree(11, 832.0, -576.0)
    call TR_Tree(12, 64.0, 512.0)
    call TR_Tree(13, -768.0, -704.0)
    call TR_Tree(14, -448.0, 0.0)
    call TR_Tree(15, -576.0, 448.0)
    call TR_Tree(16, -576.0, -256.0)
endfunction

function TR_New12 takes nothing returns nothing
    set tr_name = "16 trees, 5 gone, 2 new"
    call KillDestructable(tr_tree[4])
    call KillDestructable(tr_tree[6])
    call KillDestructable(tr_tree[7])
    call KillDestructable(tr_tree[11])
    call KillDestructable(tr_tree[13])
    call TR_Tree(17, -768.0, 576.0)
    call TR_Tree(18, 64.0, 704.0)
endfunction

function TR_Stand takes nothing returns nothing
    if tr_n == 1 then
        call TR_Old1()
    elseif tr_n == 2 then
        call TR_Old2()
    elseif tr_n == 3 then
        call TR_Old3()
    elseif tr_n == 4 then
        call TR_Old4()
    elseif tr_n == 5 then
        call TR_Old5()
    elseif tr_n == 6 then
        call TR_Old6()
    elseif tr_n == 7 then
        call TR_Old7()
    elseif tr_n == 8 then
        call TR_Old8()
    elseif tr_n == 9 then
        call TR_Old9()
    elseif tr_n == 10 then
        call TR_Old10()
    elseif tr_n == 11 then
        call TR_Old11()
    elseif tr_n == 12 then
        call TR_Old12()
    endif
endfunction

function TR_Change takes nothing returns nothing
    if tr_n == 1 then
        call TR_New1()
    elseif tr_n == 2 then
        call TR_New2()
    elseif tr_n == 3 then
        call TR_New3()
    elseif tr_n == 4 then
        call TR_New4()
    elseif tr_n == 5 then
        call TR_New5()
    elseif tr_n == 6 then
        call TR_New6()
    elseif tr_n == 7 then
        call TR_New7()
    elseif tr_n == 8 then
        call TR_New8()
    elseif tr_n == 9 then
        call TR_New9()
    elseif tr_n == 10 then
        call TR_New10()
    elseif tr_n == 11 then
        call TR_New11()
    elseif tr_n == 12 then
        call TR_New12()
    endif
endfunction

function TR_Order takes nothing returns nothing
    local destructable d = GetOrderTargetDestructable()
    local integer i = 1
    if d == null then
        return
    endif
    loop
        exitwhen i > 12
        if tr_tree[i] == d then
            set tr_seen = tr_seen + " " + I2S(i)
            return
        endif
        set i = i + 1
    endloop
    set tr_seen = tr_seen + " ?"
endfunction

function TR_Clear takes player p returns nothing
    local group g = CreateGroup()
    local unit u
    call GroupEnumUnitsOfPlayer(g, p, null)
    loop
        set u = FirstOfGroup(g)
        exitwhen u == null
        call GroupRemoveUnit(g, u)
        if GetUnitTypeId(u) != 'htow' then
            call RemoveUnit(u)
        endif
    endloop
    call DestroyGroup(g)
endfunction

function TR_Step takes nothing returns nothing
    local integer i = 1
    call TR_Clear(Player(1))
    if tr_second then
        call Preload("PROBE " + I2S(tr_n) + " " + tr_name + ":" + tr_first + " |" + tr_seen)
    else
        set tr_first = tr_seen
    endif
    set tr_seen = ""
    if tr_second or tr_n == 0 then
        set tr_second = false
        set tr_n = tr_n + 1
        loop
            exitwhen i > 40
            if tr_tree[i] != null then
                call RemoveDestructable(tr_tree[i])
                set tr_tree[i] = null
            endif
            set i = i + 1
        endloop
        if tr_n > 12 then
            call Preload("PROBE done S end")
            call PreloadGenEnd("tree-refill.txt")
            call PauseTimer(GetExpiredTimer())
            return
        endif
        call TR_Stand()
    else
        set tr_second = true
        call TR_Change()
    endif
    set i = 0
    loop
        exitwhen i >= 8
        call CreateUnit(Player(1), 'hpea', tr_x - 280.0 + 80.0 * i, tr_y - 330.0, 270.0)
        set i = i + 1
    endloop
endfunction

function TR_Begin takes nothing returns nothing
    call TimerStart(CreateTimer(), 1.0, true, function TR_Step)
endfunction

function TR_Remove takes nothing returns nothing
    call RemoveDestructable(GetEnumDestructable())
endfunction

function Probe_Start takes nothing returns nothing
    local trigger t = CreateTrigger()
    call PreloadGenClear()
    call PreloadGenStart()
    set tr_x = GetStartLocationX(1)
    set tr_y = GetStartLocationY(1)
    call TR_Clear(Player(PLAYER_NEUTRAL_AGGRESSIVE))
    call TR_Clear(Player(1))
    call EnumDestructablesInRect(Rect(tr_x - 1600.0, tr_y - 1600.0, tr_x + 1600.0, tr_y + 1600.0), null, function TR_Remove)
    call TriggerRegisterPlayerUnitEvent(t, Player(1), EVENT_PLAYER_UNIT_ISSUED_TARGET_ORDER, null)
    call TriggerAddAction(t, function TR_Order)
    call StartMeleeAI(Player(1), "Scripts\\tree-refill.ai")
    call TimerStart(CreateTimer(), 0.5, false, function TR_Begin)
endfunction
