// PROBE (#3176, #3255): from how far a spell is cast, between the centres or between the edges of caster and target. Each
// caster walks to its target from 1300 away and casts once. Rows: the case, the spell's range, the collision sizes of
// caster and target, then the distance between the centres as the spell's CHANNEL came, less the range, and the time.
// A step of a unit is up to 8 long, so a caster stands that much inside its reach.
// Point spells go to a point 1300 away.
// Run: tools/oww.py parity spell-reach --ensure --timeout 200
//
// globals
//     timer src_clock = null
//     unit array src_u
//     unit array src_t
//     string array src_name
//     string array src_order
//     real array src_range
//     real array src_far
//     real array src_tx
//     real array src_ty
//     integer array src_kind
//     integer array src_item
//     item array src_it
//     integer src_n = 0
// endglobals

function SRC_Clear takes nothing returns nothing
    call RemoveUnit(GetEnumUnit())
endfunction

function SRC_B takes boolean b returns string
    if b then
        return "true"
    endif
    return "false"
endfunction

function SRC_End takes nothing returns nothing
    call Preload("PROBE done S end")
    call PreloadGenEnd("spell-reach.txt")
endfunction

function SRC_Dist takes integer i returns real
    local real dx = GetUnitX(src_u[i]) - src_tx[i]
    local real dy = GetUnitY(src_u[i]) - src_ty[i]
    if src_t[i] != null then
        set dx = GetUnitX(src_u[i]) - GetUnitX(src_t[i])
        set dy = GetUnitY(src_u[i]) - GetUnitY(src_t[i])
    endif
    return SquareRoot(dx * dx + dy * dy)
endfunction

function SRC_Channel takes nothing returns nothing
    local integer i = GetUnitUserData(GetTriggerUnit())
    if i > 0 and src_far[i] == 0.0 then
        set src_far[i] = SRC_Dist(i)
        call Preload("PROBE " + src_name[i] + " " + R2SW(src_far[i] - src_range[i], 1, 0) + " past " + R2SW(src_range[i], 1, 0) + " at " + R2SW(TimerGetElapsed(src_clock), 1, 1))
        call RemoveUnit(src_u[i])
        if src_t[i] != null then
            call RemoveUnit(src_t[i])
        endif
    endif
endfunction

function SRC_Case takes string name, integer caster, integer abil, string order, real range, integer target, integer owner, integer kind returns nothing
    local real x
    local real y
    set src_n = src_n + 1
    set x = GetStartLocationX(0) - 1400.0 + 200.0 * src_n
    set y = GetStartLocationY(0) - 300.0
    set src_u[src_n] = CreateUnit(Player(0), caster, x, y, 270.0)
    call UnitRemoveAbility(src_u[src_n], 'Aatk')
    if kind == 2 then
        set src_it[src_n] = UnitAddItemById(src_u[src_n], abil)
    elseif IsUnitType(src_u[src_n], UNIT_TYPE_HERO) then
        call SetHeroLevel(src_u[src_n], 10, false)
        call SelectHeroSkill(src_u[src_n], abil)
    elseif abil != 0 then
        call UnitAddAbility(src_u[src_n], abil)
    endif
    if target != 0 then
        set src_t[src_n] = CreateUnit(Player(owner), target, x, y - 1300.0, 90.0)
        call UnitRemoveAbility(src_t[src_n], 'Aatk')
        call PauseUnit(src_t[src_n], true)
        call SetWidgetLife(src_t[src_n], 100.0)
    endif
    call SetUnitPathing(src_u[src_n], false)
    call SetUnitUserData(src_u[src_n], src_n)
    call SetUnitState(src_u[src_n], UNIT_STATE_MANA, 1000.0)
    set src_tx[src_n] = x
    set src_ty[src_n] = y - 1300.0
    set src_name[src_n] = name
    set src_order[src_n] = order
    set src_range[src_n] = range
    set src_kind[src_n] = kind
endfunction

function SRC_Go takes nothing returns nothing
    local integer i = 1
    local boolean said
    loop
        exitwhen i > src_n
        if src_kind[i] == 2 then
            set said = UnitUseItemTarget(src_u[i], src_it[i], src_t[i])
        elseif src_t[i] == null then
            set said = IssuePointOrder(src_u[i], src_order[i], src_tx[i], src_ty[i])
        else
            set said = IssueTargetOrder(src_u[i], src_order[i], src_t[i])
        endif
        if not said then
            call Preload("PROBE " + src_name[i] + " refused")
        endif
        set i = i + 1
    endloop
    call TimerStart(src_clock, 100.0, false, null)
endfunction

function SRC_Done takes nothing returns nothing
    call SRC_End()
endfunction

function SRC_Run takes nothing returns nothing
    local trigger t = CreateTrigger()
    call TriggerRegisterPlayerUnitEvent(t, Player(0), EVENT_PLAYER_UNIT_SPELL_CHANNEL, null)
    call TriggerAddAction(t, function SRC_Channel)
    set src_clock = CreateTimer()
    call SRC_Case("slow at a footman", 'hsor', 'ACsw', "slow", 600.0, 'hfoo', 1, 1)
    call SRC_Case("slow at a tauren", 'hsor', 'ACsw', "slow", 600.0, 'otau', 1, 1)
    call SRC_Case("storm bolt at a footman", 'Hmkg', 'AHtb', "thunderbolt", 600.0, 'hfoo', 1, 1)
    call SRC_Case("storm bolt at a kodo", 'Hmkg', 'AHtb', "thunderbolt", 600.0, 'okod', 1, 1)
    call SRC_Case("holy light at a knight", 'Hpal', 'AHhb', "holybolt", 800.0, 'hkni', 0, 1)
    call SRC_Case("devour a footman", 'okod', 0, "devour", 100.0, 'hfoo', 1, 1)
    call SRC_Case("sleep by a hero", 'Udre', 'AUsl', "sleep", 800.0, 'hfoo', 1, 1)
    call SRC_Case("heal by a priest", 'hsor', 'Anh1', "heal", 250.0, 'hfoo', 0, 1)
    call SRC_Case("mana burn", 'Edem', 'AEmb', "manaburn", 300.0, 'hsor', 1, 1)
    call SRC_Case("finger", 'hsor', 'ACfd', "fingerofdeath", 800.0, 'hfoo', 1, 1)
    call SRC_Case("blizzard at a point", 'Hamg', 'AHbz', "blizzard", 800.0, 0, 1, 1)
    call SRC_Case("silence at a point", 'hsor', 'ACsi', "silence", 700.0, 0, 1, 1)
    call SRC_Case("flame strike at a point", 'hsor', 'ACfs', "flamestrike", 800.0, 0, 1, 1)
    call SRC_Case("lightning wand at a footman", 'Hpal', 'wlsd', "", 600.0, 'hfoo', 0, 2)
    call TimerStart(CreateTimer(), 0.5, false, function SRC_Go)
    call TimerStart(CreateTimer(), 12.0, false, function SRC_Done)
endfunction

function Probe_Start takes nothing returns nothing
    local group g = CreateGroup()
    local trigger t = CreateTrigger()
    call GroupEnumUnitsInRect(g, bj_mapInitialPlayableArea, null)
    call ForGroup(g, function SRC_Clear)
    call DestroyGroup(g)
    call PreloadGenClear()
    call PreloadGenStart()
    call TriggerRegisterTimerEvent(t, 0.5, false)
    call TriggerAddAction(t, function SRC_Run)
endfunction
