// #2982. What does a unit do that is hit on its way to something it was ordered to? Two errands at a time start at
// the west ends of an open lane on Lost Temple (y 3200). Once a unit has walked 250 east, an enemy Footman appears
// 150 behind it, hits it for 5 (UnitDamageTarget) and stays paused there. Rows per errand, named in Eh_Name:
//   <errand> p<owner> before <order>            its order at the hit
//   <errand> p<owner> soon <order> <way> <foot>  0.5 s later: which way it went from the hit (on, back, stay, gone)
//   <errand> p<owner> late <order> <way> <foot>  3 s after the hit, and whether it has struck the Footman
// From kind EH_WORK on the unit starts beside its work and is hit there 4 s later.
// Run python3 tools/oww.py parity hit-on-errand --ensure
// globals
// integer eh_next = 0
// integer array eh_kind
// integer array eh_tick
// integer array eh_wait
// unit array eh_unit
// unit array eh_foot
// real array eh_x
// real array eh_hitx
// constant real EH_Y = 3200.
// constant integer EH_WORK = 32
// constant integer EH_KINDS = 42
// endglobals

function Eh_Name takes integer k returns string
    local string s = "move,build,repair,lumber,mine,goldhome,board,burrow,pickup,drop,give,pawn,holybolt,blizzard,attack,ground,"
    local integer i = 0
    local integer n = 0
    local integer from = 0
    set s = s + "follow,patrol,attackmove,ziggurat,moonwell,orcburrow,militia,load,wispmove,build,repair,goldhome,lumber,ghoul,move,moonwell,"
    set s = s + "chop,ghoulchop,peonchop,wispchop,repairing,building,following,idle,chop,idleworker,"
    loop
        if SubString(s, i, i + 1) == "," then
            if n == k then
                return SubString(s, from, i)
            endif
            set n = n + 1
            set from = i + 1
        endif
        set i = i + 1
    endloop
    return "?"
endfunction

function Eh_Owner takes integer k returns player
    if (k >= 25 and k != 29 and k < EH_WORK) or k == 40 then
        return Player(1)
    endif
    return Player(0)
endfunction

function Eh_Make takes integer k, integer id, real x returns unit
    return CreateUnit(Eh_Owner(k), id, x, EH_Y, 0.)
endfunction

function Eh_Hurt takes unit u returns unit
    call SetUnitState(u, UNIT_STATE_LIFE, GetUnitState(u, UNIT_STATE_MAX_LIFE) * 0.4)
    return u
endfunction

function Eh_Builder takes integer k, real x, integer who, integer what returns unit
    local unit u = Eh_Make(k, who, x)
    if what == 'uzig' then
        call SetBlight(Eh_Owner(k), x + 1200., EH_Y + 192., 400., true)
    endif
    call IssueBuildOrderById(u, what, x + 1200., EH_Y + 192.)
    return u
endfunction

function Eh_Hero takes integer k, real x returns unit
    local unit u = Eh_Make(k, 'Hpal', x)
    call UnitAddItemById(u, 'ratf')
    return u
endfunction

function Eh_Miner takes integer k, real x, real mine, real hall returns unit
    local unit u
    local unit m = CreateUnit(Player(PLAYER_NEUTRAL_PASSIVE), 'ngol', mine, EH_Y, 0.)
    call SetResourceAmount(m, 10000)
    call Eh_Make(k, 'htow', hall)
    set u = Eh_Make(k, 'hpea', x)
    call SetUnitX(u, x)
    call IssueTargetOrder(u, "harvest", m)
    return u
endfunction

function Eh_Worker takes integer k, real x returns unit
    local unit u
    if k == 1 or k == 25 then
        return Eh_Builder(k, x, 'hpea', 'hhou')
    elseif k == 19 then
        return Eh_Builder(k, x, 'uaco', 'uzig')
    elseif k == 20 or k == 31 then
        return Eh_Builder(k, x, 'ewsp', 'emow')
    elseif k == 21 then
        return Eh_Builder(k, x, 'opeo', 'otrb')
    elseif k == 4 then
        return Eh_Miner(k, x, x + 1200., x - 600.)
    elseif k == 5 or k == 27 then
        return Eh_Miner(k, x + 100., x - 200., x + 1800.)
    endif
    if k == 29 then
        set u = Eh_Make(k, 'ugho', x)
    else
        set u = Eh_Make(k, 'hpea', x)
    endif
    if k == 2 or k == 26 then
        call IssueTargetOrder(u, "repair", Eh_Hurt(Eh_Make(k, 'hhou', x + 1200.)))
    elseif k == 22 then
        call Eh_Make(k, 'htow', x + 1300.)
        call IssueImmediateOrder(u, "militia")
    else
        call IssueTargetOrder(u, "harvest", CreateDestructable('LTlt', x + 1200., EH_Y, 0., 1., 0))
    endif
    return u
endfunction

function Eh_Bearer takes integer k, real x returns unit
    local unit u = Eh_Hero(k, x)
    if k == 8 then
        call IssueTargetOrder(u, "smart", CreateItem('rat6', x + 1200., EH_Y))
    elseif k == 9 then
        call UnitDropItemPoint(u, UnitItemInSlot(u, 0), x + 1200., EH_Y)
    elseif k == 10 then
        call UnitDropItemTarget(u, UnitItemInSlot(u, 0), Eh_Make(k, 'Hamg', x + 1200.))
    elseif k == 11 then
        call UnitDropItemTarget(u, UnitItemInSlot(u, 0), CreateUnit(Player(PLAYER_NEUTRAL_PASSIVE), 'ngme', x + 1200., EH_Y, 270.))
    else
        call SelectHeroSkill(u, 'AHhb')
        call IssueTargetOrder(u, "holybolt", Eh_Hurt(Eh_Make(k, 'hkni', x + 2000.)))
    endif
    return u
endfunction

function Eh_Work takes integer k, real x returns unit
    local unit u
    if k == 33 then
        set u = Eh_Make(k, 'ugho', x)
    elseif k == 34 then
        set u = Eh_Make(k, 'opeo', x)
    elseif k == 35 then
        set u = Eh_Make(k, 'ewsp', x)
    elseif k == 38 or k == 39 then
        set u = Eh_Make(k, 'hfoo', x)
    else
        set u = Eh_Make(k, 'hpea', x)
    endif
    if k <= 35 or k == 40 then
        call IssueTargetOrder(u, "harvest", CreateDestructable('LTlt', x + 200., EH_Y, 0., 1., 0))
    elseif k == 36 then
        call IssueTargetOrder(u, "repair", Eh_Hurt(Eh_Make(k, 'hbar', x + 300.)))
    elseif k == 37 then
        call IssueBuildOrderById(u, 'hhou', x + 200., EH_Y + 192.)
    elseif k == 38 then
        call IssueTargetOrder(u, "smart", Eh_Make(k, 'hfoo', x + 200.))
    endif
    return u
endfunction

function Eh_Start takes integer k, real x returns unit
    local unit u = null
    if k >= EH_WORK then
        return Eh_Work(k, x)
    elseif (k >= 1 and k <= 5) or (k >= 19 and k <= 22) or (k >= 25 and k != 30) then
        return Eh_Worker(k, x)
    elseif k >= 8 and k <= 12 then
        return Eh_Bearer(k, x)
    elseif k == 7 then
        set u = Eh_Make(k, 'opeo', x)
        call IssueTargetOrder(u, "smart", Eh_Make(k, 'otrb', x + 1200.))
    elseif k == 13 then
        set u = Eh_Make(k, 'Hamg', x)
        call SelectHeroSkill(u, 'AHbz')
        call IssuePointOrder(u, "blizzard", x + 2000., EH_Y)
    elseif k == 15 then
        set u = Eh_Make(k, 'hmtm', x)
        call IssuePointOrder(u, "attackground", x + 2300., EH_Y)
    elseif k == 23 then
        set u = Eh_Make(k, 'nzep', x)
        call IssueTargetOrder(u, "load", Eh_Make(k, 'hfoo', x + 1700.))
    elseif k == 24 then
        set u = Eh_Make(k, 'ewsp', x)
        call IssuePointOrder(u, "move", x + 1200., EH_Y)
    else
        set u = Eh_Make(k, 'hfoo', x)
    endif
    if k == 0 or k == 30 then
        call IssuePointOrder(u, "move", x + 1200., EH_Y)
    elseif k == 6 then
        call IssueTargetOrder(u, "smart", Eh_Make(k, 'nzep', x + 1700.))
    elseif k == 14 then
        set eh_foot[2] = CreateUnit(Player(1), 'hfoo', x + 1200., EH_Y, 180.)
        call PauseUnit(eh_foot[2], true)
        call IssueTargetOrder(u, "attack", eh_foot[2])
    elseif k == 16 then
        call IssueTargetOrder(u, "smart", Eh_Make(k, 'hfoo', x + 1200.))
    elseif k == 17 then
        call IssuePointOrder(u, "patrol", x + 1200., EH_Y)
    elseif k == 18 then
        call IssuePointOrder(u, "attack", x + 1200., EH_Y)
    endif
    return u
endfunction

function Eh_Clear takes nothing returns nothing
    local group g = CreateGroup()
    local unit u
    call GroupEnumUnitsInRect(g, GetWorldBounds(), null)
    loop
        set u = FirstOfGroup(g)
        exitwhen u == null
        call GroupRemoveUnit(g, u)
        call RemoveUnit(u)
    endloop
    call DestroyGroup(g)
endfunction

function Eh_KillTree takes nothing returns nothing
    call RemoveDestructable(GetEnumDestructable())
endfunction

function Eh_Log takes integer c, string when, boolean way returns nothing
    local unit u = eh_unit[c]
    local string s = Eh_Name(eh_kind[c]) + " p" + I2S(GetPlayerId(Eh_Owner(eh_kind[c]))) + " " + when + " " + I2S(GetUnitCurrentOrder(u))
    if way then
        if IsUnitHidden(u) or GetUnitTypeId(u) == 0 then
            set s = s + " gone"
        elseif GetUnitX(u) > eh_hitx[c] + 40. then
            set s = s + " on"
        elseif GetUnitX(u) < eh_hitx[c] - 40. then
            set s = s + " back"
        else
            set s = s + " stay"
        endif
        if GetUnitState(eh_foot[c], UNIT_STATE_LIFE) < GetUnitState(eh_foot[c], UNIT_STATE_MAX_LIFE) - 0.5 then
            set s = s + " struck"
        else
            set s = s + " whole"
        endif
    endif
    call Preload("PROBE " + s)
endfunction

function Eh_Hit takes integer c returns nothing
    local player p = Player(1)
    if Eh_Owner(eh_kind[c]) == p then
        set p = Player(0)
    endif
    set eh_hitx[c] = GetUnitX(eh_unit[c])
    set eh_foot[c] = CreateUnit(p, 'hfoo', eh_hitx[c] - 150., EH_Y, 0.)
    call PauseUnit(eh_foot[c], true)
    call Eh_Log(c, "before", false)
    call UnitDamageTarget(eh_foot[c], eh_unit[c], 5., true, false, ATTACK_TYPE_NORMAL, DAMAGE_TYPE_NORMAL, WEAPON_TYPE_WHOKNOWS)
    set eh_tick[c] = 1
endfunction

// Every 0.1 s: wait for 250 walked, hit, then read twice. Both columns end before the next pair starts.
function Eh_Tick takes nothing returns nothing
    local integer c = 0
    loop
        exitwhen c > 1
        if eh_unit[c] != null then
            if eh_tick[c] == 0 then
                set eh_wait[c] = eh_wait[c] + 1
                if eh_kind[c] >= EH_WORK then
                    if eh_wait[c] == 40 then
                        call Eh_Hit(c)
                    endif
                elseif GetUnitX(eh_unit[c]) > eh_x[c] + 250. and not IsUnitHidden(eh_unit[c]) then
                    call Eh_Hit(c)
                endif
            else
                set eh_tick[c] = eh_tick[c] + 1
                if eh_tick[c] == 6 then
                    call Eh_Log(c, "soon", true)
                elseif eh_tick[c] == 31 then
                    call Eh_Log(c, "late", true)
                endif
            endif
        endif
        set c = c + 1
    endloop
endfunction

function Eh_Pair takes nothing returns nothing
    local integer c = 0
    loop
        exitwhen c > 1
        if eh_unit[c] != null and eh_tick[c] < 31 then
            call Preload("PROBE " + Eh_Name(eh_kind[c]) + " unfinished " + I2S(eh_tick[c]))
        endif
        set eh_unit[c] = null
        set c = c + 1
    endloop
    call Eh_Clear()
    call EnumDestructablesInRect(GetWorldBounds(), null, function Eh_KillTree)
    if eh_next >= EH_KINDS then
        call PauseTimer(GetExpiredTimer())
        call Preload("PROBE done S end")
        call PreloadGenEnd("hit-on-errand.txt")
        return
    endif
    set c = 0
    loop
        exitwhen c > 1
        set eh_kind[c] = eh_next
        set eh_tick[c] = 0
        set eh_wait[c] = 0
        set eh_x[c] = -1900. + 4000. * c
        set eh_unit[c] = Eh_Start(eh_next, eh_x[c])
        set eh_next = eh_next + 1
        set c = c + 1
    endloop
endfunction

function Probe_Start takes nothing returns nothing
    local integer p = 0
    call Eh_Clear()
    call PreloadGenClear()
    call PreloadGenStart()
    call FogEnable(false)
    call FogMaskEnable(false)
    call SetTimeOfDay(12.)
    call SuspendTimeOfDay(true)
    loop
        exitwhen p > 1
        call SetPlayerState(Player(p), PLAYER_STATE_RESOURCE_GOLD, 20000)
        call SetPlayerState(Player(p), PLAYER_STATE_RESOURCE_LUMBER, 20000)
        set p = p + 1
    endloop
    call TimerStart(CreateTimer(), 0.1, true, function Eh_Tick)
    call TimerStart(CreateTimer(), 9., true, function Eh_Pair)
endfunction
