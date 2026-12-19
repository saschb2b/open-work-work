// #2939: what gives a unit without Amov its Move back, and what a unit without Move takes. Lost Temple's creeps are
// removed first. Lanes 700 apart: a Demon Hunter (Metamorphosis), b Druid of the Claw (Bear Form), c Ancient of War
// (Uproot), each without Amov from 1.0 s; d an Ancient of War with it; e a Guard Tower, f a Serpent Ward. "PROBE move"
// rows: the level of Amov, GetUnitMoveSpeed and the answer of a move order, before the form, 6 s after its order and
// after the order that takes it back. "PROBE orders": stop, holdposition, the attack-move and smart at itself.
// globals
//     unit array mm_u
//     integer mm_tick = 0
// endglobals

function MM_Bool takes boolean b returns string
    if b then
        return "1"
    endif
    return "0"
endfunction

function MM_X takes integer n returns real
    return -3700.0 + 700.0 * ModuloInteger(n, 3)
endfunction

function MM_Y takes integer n returns real
    return -3300.0 + 700.0 * (n / 3)
endfunction

function MM_Move takes integer n, string at returns nothing
    local unit u = mm_u[n]
    local string s = "PROBE move " + SubString("abcdef", n, n + 1) + " " + at + " amov " + I2S(GetUnitAbilityLevel(u, 'Amov')) + " aatk " + I2S(GetUnitAbilityLevel(u, 'Aatk')) + " speed " + I2S(R2I(GetUnitMoveSpeed(u)))
    set s = s + " move " + MM_Bool(IssuePointOrder(u, "move", MM_X(n) + 60.0, MM_Y(n)))
    call Preload(s + " order " + I2S(GetUnitCurrentOrder(u)))
endfunction

function MM_All takes string at returns nothing
    local integer n = 0
    loop
        exitwhen n > 5
        call MM_Move(n, at)
        set n = n + 1
    endloop
endfunction

function MM_Orders takes integer n returns nothing
    local unit u = mm_u[n]
    local string s = "PROBE orders " + SubString("abcdef", n, n + 1) + " stop " + MM_Bool(IssueImmediateOrder(u, "stop"))
    set s = s + " hold " + MM_Bool(IssueImmediateOrder(u, "holdposition")) + " order " + I2S(GetUnitCurrentOrder(u))
    set s = s + " self " + MM_Bool(IssueTargetOrder(u, "smart", u)) + " moveself " + MM_Bool(IssueTargetOrder(u, "move", u))
    call IssueImmediateOrder(u, "stop")
    call Preload(s)
endfunction

function MM_Forms takes string hero, string bear, string root returns nothing
    call Preload("PROBE forms " + MM_Bool(IssueImmediateOrder(mm_u[0], hero)) + MM_Bool(IssueImmediateOrder(mm_u[1], bear)) + MM_Bool(IssueImmediateOrder(mm_u[2], root)) + MM_Bool(IssueImmediateOrder(mm_u[3], root)))
endfunction

function MM_Tick takes nothing returns nothing
    local integer n = 0
    set mm_tick = mm_tick + 1
    if mm_tick == 1 then
        call MM_All("stock")
        loop
            exitwhen n > 5
            call MM_Orders(n)
            set n = n + 1
        endloop
        call UnitRemoveAbility(mm_u[0], 'Amov')
        call UnitRemoveAbility(mm_u[1], 'Amov')
        call UnitRemoveAbility(mm_u[2], 'Amov')
        call MM_All("removed")
        call MM_Forms("metamorphosis", "bearform", "unroot")
    elseif mm_tick == 7 then
        call MM_All("formed")
        call Preload("PROBE type " + GetUnitName(mm_u[0]) + "," + GetUnitName(mm_u[1]) + "," + GetUnitName(mm_u[2]))
    elseif mm_tick == 8 then
        call MM_Forms("stop", "unbearform", "root")
    elseif mm_tick == 16 then
        call MM_All("back")
    elseif mm_tick == 22 then
        call MM_All("end")
        call Preload("PROBE type " + GetUnitName(mm_u[0]) + "," + GetUnitName(mm_u[1]) + "," + GetUnitName(mm_u[2]))
        call Preload("PROBE done S end")
        call PreloadGenEnd("remove-move-morph.txt")
        call PauseTimer(GetExpiredTimer())
    endif
endfunction

function MM_Remove takes nothing returns nothing
    call RemoveUnit(GetEnumUnit())
endfunction

function Probe_Start takes nothing returns nothing
    local group g = CreateGroup()
    call PreloadGenClear()
    call PreloadGenStart()
    call FogEnable(false)
    call FogMaskEnable(false)
    call GroupEnumUnitsInRange(g, 0.0, 0.0, 20000.0, null)
    call ForGroup(g, function MM_Remove)
    call DestroyGroup(g)
    call SetPlayerTechResearched(Player(0), 'Redc', 2)
    set mm_u[0] = CreateUnit(Player(0), 'Edem', MM_X(0), MM_Y(0), 0.0)
    call SetHeroLevel(mm_u[0], 6, false)
    call SelectHeroSkill(mm_u[0], 'AEme')
    set mm_u[1] = CreateUnit(Player(0), 'edoc', MM_X(1), MM_Y(1), 0.0)
    set mm_u[2] = CreateUnit(Player(0), 'eaom', MM_X(2), MM_Y(2), 270.0)
    set mm_u[3] = CreateUnit(Player(0), 'eaom', MM_X(3), MM_Y(3), 270.0)
    set mm_u[4] = CreateUnit(Player(0), 'hgtw', MM_X(4), MM_Y(4), 270.0)
    set mm_u[5] = CreateUnit(Player(0), 'osp2', MM_X(5), MM_Y(5), 270.0)
    call SetUnitState(mm_u[0], UNIT_STATE_MANA, 400.0)
    call SetUnitState(mm_u[1], UNIT_STATE_MANA, 200.0)
    call TimerStart(CreateTimer(), 1.0, true, function MM_Tick)
endfunction
