// PROBE (#3267): what a building's upgrade, Call to Arms and a second kind of morph keep of the abilities a script gave the
// unit, and which order events the change raises. Each unit gets Defend (Adef) and Cleaving Attack (ACce), and Bash (ACbh)
// made permanent; the script takes one of its own abilities away. Rows: the unit's type and the levels "Adef ACce ACbh own
// Avul" before, right after the order and 3, 6 and 12 s after it; and each order event of a unit with its type, order and
// Defend's level.
// Run: tools/oww.py parity morph-abilities2 --ensure --timeout 300
//
// globals
//     unit array mac_u
//     integer array mac_own
//     integer mac_n = 0
//     integer mac_step = 0
//     timer mac_t = null
//     trigger mac_heard = null
//     boolean mac_quiet = true
// endglobals

function MAC_Clear takes nothing returns nothing
    call RemoveUnit(GetEnumUnit())
endfunction

function MAC_B takes boolean b returns string
    if b then
        return "true"
    endif
    return "false"
endfunction

function MAC_End takes nothing returns nothing
    call Preload("PROBE done S end")
    call PreloadGenEnd("morph-abilities2.txt")
endfunction

function MAC_Row takes string s, integer i returns nothing
    call Preload("PROBE " + s + " " + I2S(i) + " " + UnitId2String(GetUnitTypeId(mac_u[i])) + " " + I2S(GetUnitAbilityLevel(mac_u[i], 'Adef')) + " " + I2S(GetUnitAbilityLevel(mac_u[i], 'ACce')) + " " + I2S(GetUnitAbilityLevel(mac_u[i], 'ACbh')) + " own " + I2S(GetUnitAbilityLevel(mac_u[i], mac_own[i])) + " Avul " + I2S(GetUnitAbilityLevel(mac_u[i], 'Avul')) + " ord " + I2S(GetUnitCurrentOrder(mac_u[i])) + " life " + I2S(R2I(GetWidgetLife(mac_u[i]))))
endfunction

function MAC_Heard takes nothing returns nothing
    local integer i = 0
    if mac_quiet then
        return
    endif
    loop
        exitwhen i == mac_n or mac_u[i] == GetTriggerUnit()
        set i = i + 1
    endloop
    call Preload("PROBE event " + I2S(GetHandleId(GetTriggerEventId())) + " " + I2S(i) + " " + UnitId2String(GetUnitTypeId(GetTriggerUnit())) + " order " + I2S(GetIssuedOrderId()) + " Adef " + I2S(GetUnitAbilityLevel(GetTriggerUnit(), 'Adef')))
endfunction

function MAC_Make takes integer id, integer own, real x, real y returns nothing
    set mac_u[mac_n] = CreateUnit(Player(0), id, x, y, 270.0)
    set mac_own[mac_n] = own
    call SetUnitState(mac_u[mac_n], UNIT_STATE_MANA, 1000.0)
    set mac_n = mac_n + 1
endfunction

function MAC_Gift takes integer i returns nothing
    call UnitAddAbility(mac_u[i], 'Adef')
    call UnitAddAbility(mac_u[i], 'ACce')
    call UnitAddAbility(mac_u[i], 'ACbh')
    call Preload("PROBE gift " + I2S(i) + " permanent " + MAC_B(UnitMakeAbilityPermanent(mac_u[i], true, 'ACbh')) + " taken " + MAC_B(UnitRemoveAbility(mac_u[i], mac_own[i])))
endfunction

function MAC_All takes string s returns nothing
    local integer i = 0
    loop
        exitwhen i == mac_n
        call MAC_Row(s, i)
        set i = i + 1
    endloop
endfunction

function MAC_Next takes nothing returns nothing
    local real wait = 0.0
    set mac_step = mac_step + 1
    if mac_step == 1 then
        call SetUnitInvulnerable(mac_u[4], true)
        call SetUnitInvulnerable(mac_u[5], true)
        call UnitMakeAbilityPermanent(mac_u[5], true, 'Avul')
        call MAC_All("before")
        set mac_quiet = false
        call Preload("PROBE keep " + MAC_B(IssueImmediateOrderById(mac_u[0], 'hkee')))
        call Preload("PROBE guard tower " + MAC_B(IssueImmediateOrderById(mac_u[1], 'hgtw')))
        call Preload("PROBE ziggurat " + MAC_B(IssueImmediateOrderById(mac_u[2], 'uzg1')))
        call Preload("PROBE militia " + MAC_B(IssueImmediateOrder(mac_u[3], "militia")))
        call Preload("PROBE bearform " + MAC_B(IssueImmediateOrder(mac_u[4], "bearform")))
        call Preload("PROBE bearform " + MAC_B(IssueImmediateOrder(mac_u[5], "bearform")))
        call Preload("PROBE berserk " + MAC_B(IssueImmediateOrder(mac_u[6], "ravenform")))
        call MAC_All("ordered")
        set wait = 1.0
    elseif mac_step == 2 then
        call UnitSetUpgradeProgress(mac_u[0], 98)
        call UnitSetUpgradeProgress(mac_u[1], 95)
        call UnitSetUpgradeProgress(mac_u[2], 95)
        set wait = 2.0
    elseif mac_step == 3 then
        call MAC_All("3 s")
        call UnitDamageTarget(mac_u[6], mac_u[4], 50.0, true, false, ATTACK_TYPE_CHAOS, DAMAGE_TYPE_UNIVERSAL, null)
        call UnitDamageTarget(mac_u[6], mac_u[5], 50.0, true, false, ATTACK_TYPE_CHAOS, DAMAGE_TYPE_UNIVERSAL, null)
        set wait = 3.0
    elseif mac_step == 4 then
        call MAC_All("6 s")
        call Preload("PROBE unravenform " + MAC_B(IssueImmediateOrder(mac_u[6], "unravenform")))
        set wait = 6.0
    elseif mac_step == 5 then
        call MAC_All("12 s")
        call MAC_End()
        return
    endif
    call TimerStart(mac_t, wait, false, function MAC_Next)
endfunction

function MAC_Run takes nothing returns nothing
    local integer i = 0
    set mac_t = CreateTimer()
    call SetTimeOfDay(12.0)
    call SuspendTimeOfDay(true)
    call SetPlayerTechResearched(Player(0), 'Redc', 2)
    call SetPlayerTechResearched(Player(0), 'Redt', 2)
    call SetPlayerState(Player(0), PLAYER_STATE_RESOURCE_GOLD, 5000)
    call SetPlayerState(Player(0), PLAYER_STATE_RESOURCE_LUMBER, 5000)
    call SetPlayerState(Player(0), PLAYER_STATE_RESOURCE_FOOD_CAP, 300)
    call CreateUnit(Player(0), 'hlum', 2240.0, 3520.0, 270.0)
    call CreateUnit(Player(0), 'ugrv', -256.0, 3520.0, 270.0)
    call MAC_Make('htow', 'Abds', 4736.0, 3008.0)
    call MAC_Make('hwtw', 'Abds', 2240.0, 3008.0)
    call MAC_Make('uzig', 'Abds', -256.0, 3008.0)
    call MAC_Make('hpea', 'Ahar', 4736.0, 2700.0)
    call MAC_Make('edoc', 'Aroa', -2752.0, 3008.0)
    call MAC_Make('edoc', 'Aroa', -2752.0, 3308.0)
    call MAC_Make('edot', 'Afae', 4736.0, -1500.0)
    loop
        exitwhen i == mac_n
        call MAC_Gift(i)
        set i = i + 1
    endloop
    set mac_heard = CreateTrigger()
    call TriggerRegisterPlayerUnitEvent(mac_heard, Player(0), EVENT_PLAYER_UNIT_ISSUED_ORDER, null)
    call TriggerRegisterPlayerUnitEvent(mac_heard, Player(0), EVENT_PLAYER_UNIT_ISSUED_TARGET_ORDER, null)
    call TriggerRegisterPlayerUnitEvent(mac_heard, Player(0), EVENT_PLAYER_UNIT_SPELL_FINISH, null)
    call TriggerRegisterPlayerUnitEvent(mac_heard, Player(0), EVENT_PLAYER_UNIT_SPELL_ENDCAST, null)
    call TriggerRegisterPlayerUnitEvent(mac_heard, Player(0), EVENT_PLAYER_UNIT_UPGRADE_FINISH, null)
    call TriggerAddAction(mac_heard, function MAC_Heard)
    call TimerStart(mac_t, 1.0, false, function MAC_Next)
endfunction

function Probe_Start takes nothing returns nothing
    local group g = CreateGroup()
    local trigger t = CreateTrigger()
    call GroupEnumUnitsInRect(g, bj_mapInitialPlayableArea, null)
    call ForGroup(g, function MAC_Clear)
    call DestroyGroup(g)
    call PreloadGenClear()
    call PreloadGenStart()
    call TriggerRegisterTimerEvent(t, 0.5, false)
    call TriggerAddAction(t, function MAC_Run)
endfunction
