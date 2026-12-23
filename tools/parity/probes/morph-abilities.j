// PROBE (#3267): what a unit that changes its type keeps of the abilities a script gave it. Each unit gets Defend (Adef) and
// Cleaving Attack (ACce), and Bash (ACbh) made permanent; the script takes one of its own abilities away. Then it takes its
// other form and, 4 s later, its first one again. Rows: the unit's type and the levels, "Adef ACce ACbh own" and whether the
// permanent call answered true, before, 0.3 s and 3 s after either order; Metamorphosis and Chemical Rage end by themselves.
// Run: tools/oww.py parity morph-abilities --ensure --timeout 300
//
// globals
//     unit array mab_u
//     integer array mab_own
//     string array mab_go
//     string array mab_back
//     integer mab_n = 0
//     integer mab_step = 0
//     timer mab_t = null
// endglobals

function MAB_Clear takes nothing returns nothing
    call RemoveUnit(GetEnumUnit())
endfunction

function MAB_B takes boolean b returns string
    if b then
        return "true"
    endif
    return "false"
endfunction

function MAB_End takes nothing returns nothing
    call Preload("PROBE done S end")
    call PreloadGenEnd("morph-abilities.txt")
endfunction

function MAB_Row takes string s, integer i returns nothing
    call Preload("PROBE " + s + " " + I2S(i) + " " + UnitId2String(GetUnitTypeId(mab_u[i])) + " " + I2S(GetUnitAbilityLevel(mab_u[i], 'Adef')) + " " + I2S(GetUnitAbilityLevel(mab_u[i], 'ACce')) + " " + I2S(GetUnitAbilityLevel(mab_u[i], 'ACbh')) + " own " + I2S(GetUnitAbilityLevel(mab_u[i], mab_own[i])) + " ord " + I2S(GetUnitCurrentOrder(mab_u[i])))
endfunction

function MAB_Make takes integer id, integer own, string go, string back returns nothing
    local real x = 4700.0 - 2475.0 * (mab_n / 6)
    local real y = 3000.0 + 220.0 * (mab_n - (mab_n / 6) * 6)
    set mab_u[mab_n] = CreateUnit(Player(0), id, x, y, 0.0)
    set mab_own[mab_n] = own
    set mab_go[mab_n] = go
    set mab_back[mab_n] = back
    call SetUnitState(mab_u[mab_n], UNIT_STATE_MANA, 1000.0)
    set mab_n = mab_n + 1
endfunction

function MAB_Gift takes integer i returns nothing
    call UnitAddAbility(mab_u[i], 'Adef')
    call UnitAddAbility(mab_u[i], 'ACce')
    call UnitAddAbility(mab_u[i], 'ACbh')
    call Preload("PROBE gift " + I2S(i) + " permanent " + MAB_B(UnitMakeAbilityPermanent(mab_u[i], true, 'ACbh')) + " taken " + MAB_B(UnitRemoveAbility(mab_u[i], mab_own[i])))
endfunction

function MAB_All takes string s returns nothing
    local integer i = 0
    loop
        exitwhen i == mab_n
        call MAB_Row(s, i)
        set i = i + 1
    endloop
endfunction

function MAB_Order takes boolean back returns nothing
    local integer i = 0
    local string s
    loop
        exitwhen i == mab_n
        set s = mab_go[i]
        if back then
            set s = mab_back[i]
        endif
        if s != "" then
            call Preload("PROBE " + s + " " + I2S(i) + " " + MAB_B(IssueImmediateOrder(mab_u[i], s)))
        endif
        set i = i + 1
    endloop
endfunction

function MAB_Next takes nothing returns nothing
    local real wait = 0.0
    set mab_step = mab_step + 1
    if mab_step == 1 then
        call MAB_All("before")
        call MAB_Order(false)
        call MAB_All("ordered")
        set wait = 0.3
    elseif mab_step == 2 then
        call MAB_All("0.3 s")
        set wait = 2.7
    elseif mab_step == 3 then
        call MAB_All("3 s")
        set wait = 1.0
    elseif mab_step == 4 then
        call MAB_Order(true)
        call MAB_All("back")
        set wait = 0.3
    elseif mab_step == 5 then
        call MAB_All("back 0.3 s")
        set wait = 2.7
    elseif mab_step == 6 then
        call MAB_All("back 3 s")
        set wait = 14.0
    elseif mab_step == 7 then
        call MAB_All("late")
        set wait = 45.0
    else
        call MAB_All("end")
        call MAB_End()
        return
    endif
    call TimerStart(mab_t, wait, false, function MAB_Next)
endfunction

function MAB_Hero takes integer i, integer skill returns nothing
    call SetHeroLevel(mab_u[i], 10, false)
    call SelectHeroSkill(mab_u[i], skill)
    call SelectHeroSkill(mab_u[i], mab_own[i])
    call SetUnitState(mab_u[i], UNIT_STATE_MANA, 1000.0)
endfunction

function MAB_Run takes nothing returns nothing
    local integer i = 0
    set mab_t = CreateTimer()
    call SetTimeOfDay(12.0)
    call SuspendTimeOfDay(true)
    call SetPlayerTechResearched(Player(0), 'Rubu', 1)
    call SetPlayerTechResearched(Player(0), 'Redc', 2)
    call SetPlayerTechResearched(Player(0), 'Redt', 2)
    call SetPlayerTechResearched(Player(0), 'Rusf', 1)
    call SetPlayerTechResearched(Player(0), 'Rowt', 2)
    call SetPlayerTechResearched(Player(0), 'Rusp', 1)
    call SetPlayerTechResearched(Player(0), 'Rnsb', 1)
    call SetPlayerState(Player(0), PLAYER_STATE_RESOURCE_GOLD, 5000)
    call SetPlayerState(Player(0), PLAYER_STATE_RESOURCE_LUMBER, 5000)
    call SetPlayerState(Player(0), PLAYER_STATE_RESOURCE_FOOD_CAP, 300)
    call MAB_Make('edoc', 'Aroa', "bearform", "unbearform")
    call MAB_Make('edot', 'Afae', "ravenform", "unravenform")
    call MAB_Make('ucry', 'Aweb', "burrow", "unburrow")
    call MAB_Make('ugar', 'Aatk', "stoneform", "unstoneform")
    call MAB_Make('uobs', 'Arpm', "avengerform", "")
    call MAB_Make('nmyr', 'ANen', "submerge", "unsubmerge")
    call MAB_Make('ospm', 'Aast', "corporealform", "uncorporealform")
    call MAB_Make('Edem', 'AEmb', "metamorphosis", "")
    call MAB_Make('Nalc', 'ANhs', "chemicalrage", "")
    call MAB_Make('Ntin', 'ANsy', "robogoblin", "unrobogoblin")
    call MAB_Make('hpea', 'Ahar', "", "")
    call MAB_Make('hwtw', 'Aatk', "", "")
    call MAB_Hero(7, 'AEme')
    call MAB_Hero(8, 'ANcr')
    call MAB_Hero(9, 'ANrg')
    loop
        exitwhen i == mab_n
        call MAB_Gift(i)
        set i = i + 1
    endloop
    call Preload("PROBE upgrade " + MAB_B(IssueImmediateOrderById(mab_u[11], 'hgtw')))
    call TimerStart(mab_t, 1.0, false, function MAB_Next)
endfunction

function Probe_Start takes nothing returns nothing
    local group g = CreateGroup()
    local trigger t = CreateTrigger()
    call GroupEnumUnitsInRect(g, bj_mapInitialPlayableArea, null)
    call ForGroup(g, function MAB_Clear)
    call DestroyGroup(g)
    call PreloadGenClear()
    call PreloadGenStart()
    call TriggerRegisterTimerEvent(t, 0.5, false)
    call TriggerAddAction(t, function MAB_Run)
endfunction
