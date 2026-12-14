// Death and decay times in 1.29.2. At 1 s every listed unit is killed by script
// damage; each is polled every 0.25 s until its handle is removed (GetUnitTypeId 0), up to 150 s. Also four Paladins
// of level 1, 3, 5 and 10 die at 1 s and 1 s later each gets its own Altar's revive order (852039): refused on both
// engines (the cause is not known; revive-food.j's setup does revive). Lines:
//   gone <t> <unit>                       its handle is removed
//   rev <hero> ok=<order result> gold=<spent> wood=<spent>
//   revdone <t> <hero> life=<life>/<max> mana=<mana>/<max>
// Splice into (4)LostTemple.w3m and run on both engines (one run takes ~150 s).
// globals
//     unit array cde_unit
//     string array cde_name
//     boolean array cde_gone
//     integer cde_n = 0
//     unit array cde_hero
//     unit array cde_altar
//     timer cde_clock = null
// endglobals

function CDE_T takes nothing returns string
    return R2S(TimerGetElapsed(cde_clock))
endfunction

function CDE_Add takes integer owner, integer id, string name returns nothing
    local unit u = CreateUnit(Player(owner), id, -4400.0 + 250.0 * ModuloInteger(cde_n, 24), -2500.0 - 400.0 * (cde_n / 24), 270.0)
    set cde_unit[cde_n] = u
    set cde_name[cde_n] = name
    set cde_n = cde_n + 1
    set u = null
endfunction

function CDE_Poll takes nothing returns nothing
    local integer i = 0
    local integer left = 0
    loop
        exitwhen i >= cde_n
        if not cde_gone[i] then
            if GetUnitTypeId(cde_unit[i]) == 0 then
                set cde_gone[i] = true
                call Preload("PROBE gone " + CDE_T() + " " + cde_name[i])
            else
                set left = left + 1
            endif
        endif
        set i = i + 1
    endloop
    if left == 0 or TimerGetElapsed(cde_clock) > 150.0 then
        call PauseTimer(GetExpiredTimer())
        call Preload("PROBE end " + CDE_T() + " left=" + I2S(left))
        call Preload("PROBE done S end")
        call PreloadGenEnd("combat-death.txt")
    endif
endfunction

function CDE_Revived takes nothing returns nothing
    local unit u = GetRevivingUnit()
    call Preload("PROBE revdone " + CDE_T() + " lvl" + I2S(GetHeroLevel(u)) + " life=" + R2S(GetUnitState(u, UNIT_STATE_LIFE)) + "/" + R2S(GetUnitState(u, UNIT_STATE_MAX_LIFE)) + " mana=" + R2S(GetUnitState(u, UNIT_STATE_MANA)) + "/" + R2S(GetUnitState(u, UNIT_STATE_MAX_MANA)))
    set u = null
endfunction

function CDE_Revive takes nothing returns nothing
    local integer k = 0
    local integer g
    local integer w
    local boolean ok
    loop
        exitwhen k >= 4
        set g = GetPlayerState(Player(0), PLAYER_STATE_RESOURCE_GOLD)
        set w = GetPlayerState(Player(0), PLAYER_STATE_RESOURCE_LUMBER)
        set ok = IssueTargetOrderById(cde_altar[k], 852039, cde_hero[k])
        call Preload("PROBE rev lvl" + I2S(GetHeroLevel(cde_hero[k])) + " ok=" + I2S(IntegerTertiaryOp(ok, 1, 0)) + " gold=" + I2S(g - GetPlayerState(Player(0), PLAYER_STATE_RESOURCE_GOLD)) + " wood=" + I2S(w - GetPlayerState(Player(0), PLAYER_STATE_RESOURCE_LUMBER)))
        set k = k + 1
    endloop
endfunction

function CDE_Kill takes nothing returns nothing
    local integer i = 0
    call TimerStart(cde_clock, 1000.0, false, null)
    loop
        exitwhen i >= cde_n
        call UnitDamageTarget(cde_unit[i], cde_unit[i], 1000000.0, true, false, ATTACK_TYPE_CHAOS, DAMAGE_TYPE_UNIVERSAL, WEAPON_TYPE_WHOKNOWS)
        set i = i + 1
    endloop
    set i = 0
    loop
        exitwhen i >= 4
        call KillUnit(cde_hero[i])
        set i = i + 1
    endloop
    call TimerStart(CreateTimer(), 0.25, true, function CDE_Poll)
    call TimerStart(CreateTimer(), 1.0, false, function CDE_Revive)
endfunction

function Probe_Start takes nothing returns nothing
    local group g = CreateGroup()
    local unit u
    local integer k = 0
    local trigger tr = CreateTrigger()
    call GroupEnumUnitsInRect(g, GetWorldBounds(), null)
    loop
        set u = FirstOfGroup(g)
        exitwhen u == null
        call GroupRemoveUnit(g, u)
        call RemoveUnit(u)
    endloop
    call DestroyGroup(g)
    set u = null
    call PreloadGenClear()
    call PreloadGenStart()
    set cde_clock = CreateTimer()
    call SetPlayerState(Player(0), PLAYER_STATE_RESOURCE_GOLD, 100000)
    call SetPlayerState(Player(0), PLAYER_STATE_RESOURCE_LUMBER, 100000)
    call SetPlayerState(Player(0), PLAYER_STATE_RESOURCE_FOOD_CAP, 100)
    call TriggerRegisterPlayerUnitEvent(tr, Player(0), EVENT_PLAYER_HERO_REVIVE_FINISH, null)
    call TriggerAddAction(tr, function CDE_Revived)
    call CDE_Add(0, 'hfoo', "footman")
    call CDE_Add(0, 'hpea', "peasant")
    call CDE_Add(0, 'hkni', "knight")
    call CDE_Add(0, 'hgyr', "flyingmachine")
    call CDE_Add(0, 'hmtm', "mortar")
    call CDE_Add(0, 'hgry', "gryphon")
    call CDE_Add(0, 'ugho', "ghoul")
    call CDE_Add(0, 'uabo', "abomination")
    call CDE_Add(0, 'ucry', "cryptfiend")
    call CDE_Add(0, 'ufro', "frostwyrm")
    call CDE_Add(0, 'uske', "skeleton")
    call CDE_Add(0, 'earc', "archer")
    call CDE_Add(0, 'edry', "dryad")
    call CDE_Add(0, 'ewsp', "wisp")
    call CDE_Add(0, 'ogru', "grunt")
    call CDE_Add(0, 'okod', "kodo")
    call CDE_Add(0, 'ocat', "demolisher")
    call CDE_Add(0, 'hhou', "farm")
    call CDE_Add(0, 'hwtw', "scouttower")
    call CDE_Add(0, 'otrb', "burrow")
    call CDE_Add(0, 'unpl', "necropolis")
    call CDE_Add(0, 'emow', "moonwell")
    call CDE_Add(PLAYER_NEUTRAL_AGGRESSIVE, 'nkob', "kobold")
    call CDE_Add(PLAYER_NEUTRAL_AGGRESSIVE, 'nogm', "ogremagi")
    call CDE_Add(PLAYER_NEUTRAL_PASSIVE, 'nshe', "sheep")
    call CDE_Add(0, 'hspt', "spellbreaker")
    loop
        exitwhen k >= 4
        set cde_altar[k] = CreateUnit(Player(0), 'halt', -4000.0 + 700.0 * k, -3600.0, 270.0)
        set cde_hero[k] = CreateUnit(Player(0), 'Hpal', -4000.0 + 700.0 * k, -3300.0, 270.0)
        set k = k + 1
    endloop
    call SetHeroLevel(cde_hero[1], 3, false)
    call SetHeroLevel(cde_hero[2], 5, false)
    call SetHeroLevel(cde_hero[3], 10, false)
    call TimerStart(CreateTimer(), 1.0, false, function CDE_Kill)
endfunction
