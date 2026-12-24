// SCENE for input-probe.py (#3142): which trees 1.29.2 draws with their ...Blight texture. Seven trees stand in a row
// along y, one on each tile of 128, and two in a second row; one terrain corner between the third and the fourth tree
// of the first row is blighted. Below, a Ghoul chops a tree and a Peasant another, far from any Blight.
//   s1 the trees, the corner blighted at once
//   s2 the Blight of the corner is taken away again
//   s3 Blight round the first row, radius 300, then the trees made on it: a mushroom, a gate, a barrel, a rock column
//   s4 that Blight is taken away
// globals
//     real tb_x = 0.0
//     real tb_y = 0.0
//     destructable tb_d = null
// endglobals

function TB_Tree takes real x, real y, integer id returns nothing
    set tb_d = CreateDestructable(id, tb_x + x, tb_y + y, 270.0, 1.0, 0)
    call IP_Row("TREE " + I2S(id) + " " + I2S(R2I(GetDestructableX(tb_d))) + " " + I2S(R2I(GetDestructableY(tb_d))))
endfunction

function Scene_Stage takes nothing returns nothing
    local integer i = 0
    local unit u
    set ip_keep = true
    if ip_stage == 1 then
        loop
            exitwhen i == 7
            call TB_Tree(-448.0 + 128.0 * i, 192.0, 'LTlt')
            set i = i + 1
        endloop
        call TB_Tree(-64.0, 320.0, 'LTlt')
        call TB_Tree(64.0, 448.0, 'LTlt')
        call SetBlightPoint(Player(0), tb_x, tb_y + 256.0, true)
        call TB_Tree(-448.0, -300.0, 'LTlt')
        set u = CreateUnit(Player(0), 'ugho', tb_x - 448.0, tb_y - 420.0, 90.0)
        call IssueTargetOrder(u, "harvest", tb_d)
        call TB_Tree(320.0, -300.0, 'LTlt')
        set u = CreateUnit(Player(0), 'hpea', tb_x + 320.0, tb_y - 420.0, 90.0)
        call IssueTargetOrder(u, "harvest", tb_d)
    elseif ip_stage == 2 then
        call SetBlightPoint(Player(0), tb_x, tb_y + 256.0, false)
    elseif ip_stage == 3 then
        call SetBlight(Player(0), tb_x, tb_y - 64.0, 300.0, true)
        call TB_Tree(-256.0, -64.0, 'DTsh')
        call TB_Tree(-64.0, -64.0, 'LTbr')
        call TB_Tree(128.0, -64.0, 'LTcr')
        call TB_Tree(0.0, -192.0, 'BTtw')
    elseif ip_stage == 4 then
        call SetBlight(Player(0), tb_x, tb_y - 64.0, 300.0, false)
    endif
endfunction

function Probe_Start takes nothing returns nothing
    call IP_Clean()
    set tb_x = 128.0 * R2I(GetStartLocationX(0) / 128.0)
    set tb_y = 128.0 * R2I(GetStartLocationY(0) / 128.0)
    call SetTimeOfDay(12.0)
    call SuspendTimeOfDay(true)
    call SetCameraPosition(tb_x, tb_y)
    call IP_Begin(40.0)
endfunction
