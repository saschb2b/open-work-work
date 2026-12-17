// Parameterized by oww_tower_bench.py. Each lane fires once unless its cooldown is under four seconds.
globals
    trigger tbDamage = null
    integer tbTick = 0
    integer tbCount = 0
    integer tbInvalid = 0
    unit array tbTower
    unit array tbTarget
    string array tbName
    integer array tbStarts
    integer array tbHits
    real array tbFirst
    real array tbTotal
    integer array tbSpeed
    integer array tbArmor
    integer array tbBuffs
    integer array tbBoth
    string array tbStatus
    string array tbAttack
    string array tbType
    string array tbDefense
    integer array tbDummy
endglobals

function TB_Start takes nothing returns nothing
    local integer i = GetUnitUserData(GetAttacker())
    set tbStarts[i] = tbStarts[i] + 1
endfunction

function TB_Hit takes nothing returns nothing
    local integer i = GetUnitUserData(GetTriggerUnit())
    if GetEventDamageSource() != tbTower[i] then
        set tbInvalid = tbInvalid + 1
    endif
    if GetTriggerUnit() == tbTarget[5*i] then
        if tbHits[i] == 0 then
            set tbFirst[i] = GetEventDamage()
        endif
        set tbHits[i] = tbHits[i] + 1
        set tbTotal[i] = tbTotal[i] + GetEventDamage()
    endif
endfunction

function TB_Target takes integer i, integer slot, integer id, real x, real y returns nothing
    local unit u = CreateUnit(Player(1), id, x, y, 180.)
    if u == null or GetUnitTypeId(u) != id then
        set tbInvalid = tbInvalid + 1
    endif
    call SetUnitUserData(u, i)
    call TriggerRegisterUnitEvent(tbDamage, u, EVENT_UNIT_DAMAGED)
    set tbTarget[5*i+slot] = u
    set u = null
endfunction

// Extra targets behind the primary test line spill, chains, and each ring plus an outside control.
function TB_Lane takes string name, integer tower, integer dummy, real x, real y, real armor, boolean area, boolean point returns nothing
    local integer i = tbCount + 1
    set tbCount = i
    set tbName[i] = name
    set tbTower[i] = CreateUnit(Player(0), tower, x-384., y, 0.)
    if tbTower[i] == null or GetUnitTypeId(tbTower[i]) != tower then
        set tbInvalid = tbInvalid + 1
    endif
    call SetUnitUserData(tbTower[i], i)
    call TB_Target(i, 0, dummy, x, y)
    call BlzSetUnitArmor(tbTarget[5*i], armor)
    if area then
        call TB_Target(i, 1, dummy, x+64., y)
        call TB_Target(i, 2, dummy, x+160., y)
        call TB_Target(i, 3, dummy, x+256., y)
        call TB_Target(i, 4, dummy, x+384., y)
    endif
    if point then
        call IssuePointOrder(tbTower[i], "attackground", x, y)
    else
        call IssueTargetOrder(tbTower[i], "attack", tbTarget[5*i])
    endif
endfunction

function TB_Setup takes nothing returns nothing
    // BENCH_SETUP
endfunction

function TB_Cents takes real amount returns string
    // Scale only the fractional part. Multiplying 121.924995 by 100 can round up to exactly 12192.5.
    local integer whole = R2I(amount)
    local real fraction = (amount - I2R(whole))*100.
    if amount < 0. then
        return I2S(100*whole + R2I(fraction - .5))
    endif
    return I2S(100*whole + R2I(fraction + .5))
endfunction

// One defense per tick keeps the complete attack x damage table below the script operation limit.
function TB_Script takes integer i returns nothing
    local unit source = CreateUnit(Player(0), tbDummy[i], 0., 0., 0.)
    local unit target = CreateUnit(Player(1), tbDummy[i], 128., 0., 180.)
    local integer a = 0
    local integer d
    local real before
    if source == null or target == null or GetWidgetLife(target) != 4096. then
        set tbInvalid = tbInvalid + 1
    endif
    call BlzSetUnitArmor(target, 4.)
    loop
        exitwhen a > 6
        set d = 0
        loop
            exitwhen d > 26
            if d == 0 or d == 4 or d == 5 or d >= 8 then
                call SetWidgetLife(target, 4096.)
                set before = GetWidgetLife(target)
                call UnitDamageTarget(source, target, 100., true, false, ConvertAttackType(a), ConvertDamageType(d), WEAPON_TYPE_WHOKNOWS)
                call Preload("PROBE script." + tbAttack[a] + "." + tbType[d] + "." + tbDefense[i] + " " + TB_Cents(before - GetWidgetLife(target)))
            endif
            set d = d + 1
        endloop
        set a = a + 1
    endloop
    call RemoveUnit(source)
    call RemoveUnit(target)
    set source = null
    set target = null
endfunction

function TB_Lost takes integer slot returns string
    if tbTarget[slot] == null then
        return " 0"
    endif
    return " " + TB_Cents(4096. - GetWidgetLife(tbTarget[slot]))
endfunction

function TB_Report takes integer i returns nothing
    local integer k = 5*i
    local string row = "PROBE " + tbName[i] + " " + I2S(tbStarts[i]) + " " + I2S(tbHits[i])
    set row = row + " " + TB_Cents(tbFirst[i]) + " " + TB_Cents(tbTotal[i]) + TB_Lost(k)
    set row = row + TB_Lost(k+1) + TB_Lost(k+2) + TB_Lost(k+3) + TB_Lost(k+4)
    set row = row + " " + I2S(tbSpeed[i]) + " " + I2S(tbArmor[i]) + " " + I2S(tbBuffs[i])
    set row = row + " " + I2S(tbBoth[i]) + tbStatus[i]
    call Preload(row + " " + I2S(R2I(GetUnitState(tbTarget[k], UNIT_STATE_MANA))))
endfunction

function TB_Step takes nothing returns nothing
    local integer i = 1
    local unit u
    set tbTick = tbTick + 1
    if tbTick == 1 then
        call TB_Setup()
    elseif tbTick <= 8 then
        call TB_Script(tbTick-2)
    elseif tbTick == 16 then
        loop
            exitwhen i > tbCount
            set u = tbTarget[5*i]
            set tbSpeed[i] = R2I(GetUnitMoveSpeed(u))
            set tbArmor[i] = R2I(BlzGetUnitArmor(u))
            set tbBuffs[i] = UnitCountBuffsEx(u, false, true, false, false, false, true, false)
            set tbBoth[i] = UnitCountBuffsEx(u, false, true, true, true, false, true, false)
            set tbStatus[i] = " " + I2S(GetUnitAbilityLevel(u,'Bfro')) + " " + I2S(GetUnitAbilityLevel(u,'Bspo'))
            set tbStatus[i] = tbStatus[i] + " " + I2S(GetUnitAbilityLevel(u,'Bpoi')) + " " + I2S(GetUnitAbilityLevel(u,'BIcb'))
            set i = i + 1
        endloop
        set u = null
    elseif tbTick == 41 then
        loop
            exitwhen i > tbCount
            call TB_Report(i)
            set i = i + 1
        endloop
        call Preload("PROBE invalid " + I2S(tbInvalid))
        call Preload("PROBE done S end")
        call PreloadGenEnd("tower-bench.txt")
        call PauseTimer(GetExpiredTimer())
    endif
endfunction

function main takes nothing returns nothing
    local trigger starts = CreateTrigger()
    call InitBlizzard()
    call PreloadGenClear()
    call PreloadGenStart()
    call FogEnable(false)
    call FogMaskEnable(false)
    call SetPlayerAlliance(Player(0), Player(1), ALLIANCE_PASSIVE, false)
    call SetPlayerAlliance(Player(1), Player(0), ALLIANCE_PASSIVE, false)
    set tbDamage = CreateTrigger()
    call TriggerAddAction(tbDamage, function TB_Hit)
    call TriggerRegisterAnyUnitEventBJ(starts, EVENT_PLAYER_UNIT_ATTACKED)
    call TriggerAddAction(starts, function TB_Start)
    call TimerStart(CreateTimer(), .1, true, function TB_Step)
endfunction

function config takes nothing returns nothing
    call SetPlayers(2)
    call SetTeams(2)
    call SetGamePlacement(MAP_PLACEMENT_TEAMS_TOGETHER)
    call DefineStartLocation(0, -1000., 0.)
    call DefineStartLocation(1, 1000., 0.)
    call SetPlayerStartLocation(Player(0), 0)
    call SetPlayerStartLocation(Player(1), 1)
    call SetPlayerController(Player(0), MAP_CONTROL_USER)
    call SetPlayerController(Player(1), MAP_CONTROL_COMPUTER)
    call SetPlayerTeam(Player(0), 0)
    call SetPlayerTeam(Player(1), 1)
    call SetPlayerSlotAvailable(Player(0), MAP_CONTROL_USER)
    call SetPlayerSlotAvailable(Player(1), MAP_CONTROL_COMPUTER)
    call InitGenericPlayerSlots()
endfunction
