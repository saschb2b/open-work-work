// #2169. Three researched Mortars aim at Medium, Unarmored and Heavy targets.
// Count shell events but omit their random rolls. The Priest at 270 only takes shards.
// globals
//     unit array sr_targets
//     integer array sr_hits
//     real array sr_amount
//     integer sr_n = 0
//     trigger sr_damage = null
// endglobals
function SR_Damage takes nothing returns nothing
    local integer i = 0
    loop
        exitwhen i == sr_n
        if GetTriggerUnit() == sr_targets[i] then
            set sr_hits[i] = sr_hits[i] + 1
            if sr_hits[i] > 1 or i == 13 then
                set sr_amount[i] = GetEventDamage()
            endif
        endif
        set i = i + 1
    endloop
endfunction

function SR_Group takes integer id, real x returns nothing
    local unit a = CreateUnit(Player(0), 'hmtm', x - 450.0, -400.0, 0.0)
    local integer i = 0
    local unit u
    loop
        exitwhen i == 7
        set u = CreateUnit(Player(1), id, x, -400.0, 180.0)
        call PauseUnit(u, true)
        call SetUnitX(u, x)
        call SetUnitY(u, -400.0 + 50.0 * i)
        if i == 6 then
            call SetUnitY(u, -130.0)
        endif
        call BlzSetUnitArmor(u, 0.0)
        set sr_targets[sr_n] = u
        set sr_n = sr_n + 1
        call TriggerRegisterUnitEvent(sr_damage, u, EVENT_UNIT_DAMAGED)
        set i = i + 1
    endloop
    call IssueTargetOrder(a, "attack", sr_targets[sr_n - 7])
endfunction

function SR_End takes nothing returns nothing
    local integer i = 0
    loop
        exitwhen i == sr_n
        call Preload("PROBE " + GetUnitName(sr_targets[i]) + " " + I2S(R2I(GetUnitY(sr_targets[i]) + 400.0)) + " hits " + I2S(sr_hits[i]) + " shards " + R2S(sr_amount[i]))
        set i = i + 1
    endloop
    call Preload("PROBE done S end")
    call PreloadGenEnd("shard-rings.txt")
endfunction

function SR_Remove takes nothing returns nothing
    call RemoveUnit(GetEnumUnit())
endfunction

function Probe_Start takes nothing returns nothing
    local group g = CreateGroup()
    call GroupEnumUnitsOfPlayer(g, Player(PLAYER_NEUTRAL_AGGRESSIVE), null)
    call ForGroup(g, function SR_Remove)
    call DestroyGroup(g)
    call PreloadGenClear()
    call PreloadGenStart()
    set sr_damage = CreateTrigger()
    call TriggerAddAction(sr_damage, function SR_Damage)
    call SetPlayerTechResearched(Player(0), 'Rhfs', 1)
    call SR_Group('hrif', -2400.0)
    call SR_Group('hmpr', -900.0)
    call SR_Group('hfoo', 600.0)
    call TimerStart(CreateTimer(), 3.0, false, function SR_End)
endfunction
