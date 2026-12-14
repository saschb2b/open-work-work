//===========================================================================
// PROBE: what 1.29.2's Control Magic does to a summon's life (#2271). On (4)LostTemple, five player-0 Spell Breakers
// (1000 mana, acquire range 0, Control Magic researched) each 200 west of a player-1 Water Elemental. Scene 0 marks its Elemental summoned
// (UnitAddType), 1 gives it a 70 s timed life, 2 a 30 s one, 3 a 70 s one and casts at 20 s instead of 1 s, 4 a
// 100 s one. At 1 s (scene 3: 20 s) each Breaker gets "controlmagic" on its Elemental. Logged in ticks of 0.1 s after
// the scene's effect (r=, -1 before it): each change of the Elemental's Bcmg and BTLF levels and of its owner, and its
// death; r=0 also has the Elemental's life and the Breaker's mana spent.
// `python3 tools/oww.py parity tools/parity/probes/control-magic-life.j --record` splices it into (4)LostTemple.w3m.
//
// globals
//     integer cm_tick = 0
//     unit array cm_c
//     unit array cm_t
//     integer array cm_eff
//     integer array cm_cast
//     integer array cm_lb
//     integer array cm_lt
//     integer array cm_own
//     boolean array cm_dead
// endglobals
//===========================================================================
function CM_Log takes integer i, string s returns nothing
    local integer rel = -1
    if cm_eff[i] >= 0 then
        set rel = cm_tick - cm_eff[i]
    endif
    call Preload("PROBE s" + I2S(i) + " r=" + I2S(rel) + " " + s)
endfunction

function CM_Add takes integer i, real life, integer cast returns nothing
    local real x = -2750.0 + I2R(i) * 1100.0
    local real y = -2200.0
    set cm_c[i] = CreateUnit(Player(0), 'hspt', x, y, 0.0)
    call SetUnitAcquireRange(cm_c[i], 0.0)
    call BlzSetUnitMaxMana(cm_c[i], 1000)
    call SetUnitState(cm_c[i], UNIT_STATE_MANA, 1000.0)
    set cm_t[i] = CreateUnit(Player(1), 'hwat', x + 200.0, y, 180.0)
    call SetUnitAcquireRange(cm_t[i], 0.0)
    if life > 0.0 then
        call UnitApplyTimedLife(cm_t[i], 'BTLF', life)
    else
        call UnitAddType(cm_t[i], UNIT_TYPE_SUMMONED)
    endif
    set cm_eff[i] = -1
    set cm_cast[i] = cast
    set cm_lb[i] = 0
    set cm_lt[i] = GetUnitAbilityLevel(cm_t[i], 'BTLF')
    set cm_own[i] = 1
    set cm_dead[i] = false
    if IsUnitType(cm_t[i], UNIT_TYPE_SUMMONED) then
        call CM_Log(i, "btlf=" + I2S(cm_lt[i]) + " summoned=1")
    else
        call CM_Log(i, "btlf=" + I2S(cm_lt[i]) + " summoned=0")
    endif
endfunction

function CM_Effect takes nothing returns nothing
    local integer i = 0
    loop
        exitwhen i >= 5
        if cm_c[i] == GetTriggerUnit() and cm_eff[i] < 0 then
            set cm_eff[i] = cm_tick
            call CM_Log(i, "effect life=" + I2S(R2I(GetWidgetLife(cm_t[i]) + 0.5)))
        endif
        set i = i + 1
    endloop
endfunction

function CM_Tick takes nothing returns nothing
    local integer i = 0
    local integer v
    set cm_tick = cm_tick + 1
    loop
        exitwhen i >= 5
        if cm_tick == cm_cast[i] then
            if IssueTargetOrder(cm_c[i], "controlmagic", cm_t[i]) then
                call CM_Log(i, "order ok")
            else
                call CM_Log(i, "order refused")
            endif
        endif
        if cm_eff[i] >= 0 and cm_tick - cm_eff[i] == 5 then
            call CM_Log(i, "mana=" + I2S(R2I(1000.0 - GetUnitState(cm_c[i], UNIT_STATE_MANA) + 0.5)))
        endif
        set v = GetUnitAbilityLevel(cm_t[i], 'Bcmg')
        if v != cm_lb[i] then
            call CM_Log(i, "bcmg=" + I2S(v))
            set cm_lb[i] = v
        endif
        set v = GetUnitAbilityLevel(cm_t[i], 'BTLF')
        if v != cm_lt[i] then
            call CM_Log(i, "btlf=" + I2S(v))
            set cm_lt[i] = v
        endif
        set v = GetPlayerId(GetOwningPlayer(cm_t[i]))
        if not cm_dead[i] and v != cm_own[i] then
            call CM_Log(i, "owner=" + I2S(v))
            set cm_own[i] = v
        endif
        if not cm_dead[i] and GetWidgetLife(cm_t[i]) < 0.405 then
            set cm_dead[i] = true
            call CM_Log(i, "died")
        endif
        set i = i + 1
    endloop
    if cm_tick >= 1100 then
        call Preload("PROBE done S end")
        call PreloadGenEnd("control-magic-life.txt")
        call PauseTimer(GetExpiredTimer())
    endif
endfunction

function CM_Remove takes nothing returns nothing
    call RemoveUnit(GetEnumUnit())
endfunction

function Probe_Start takes nothing returns nothing
    local trigger t = CreateTrigger()
    local group g = CreateGroup()
    call GroupEnumUnitsOfPlayer(g, Player(PLAYER_NEUTRAL_AGGRESSIVE), null)
    call ForGroup(g, function CM_Remove)
    call DestroyGroup(g)
    set g = null
    call PreloadGenClear()
    call PreloadGenStart()
    call SetPlayerTechResearched(Player(0), 'Rhss', 1)
    call CM_Add(0, 0.0, 10)
    call CM_Add(1, 70.0, 10)
    call CM_Add(2, 30.0, 10)
    call CM_Add(3, 70.0, 200)
    call CM_Add(4, 100.0, 10)
    call TriggerRegisterPlayerUnitEvent(t, Player(0), EVENT_PLAYER_UNIT_SPELL_EFFECT, null)
    call TriggerAddAction(t, function CM_Effect)
    call TimerStart(CreateTimer(), 0.1, true, function CM_Tick)
endfunction
