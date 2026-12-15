//===========================================================================
// PROBE: Dreadlord Sleep on a Footman (issue #2156). Three level-1 Dreadlords each order `sleep` on a Footman 300
// away at 0.5 s. Footman "still" is only watched; "hit-grace" takes 10 damage from its Dreadlord at 1.5 s, inside the
// 2 s DataA; "hit-late" takes 10 at 4.0 s. Every 0.05 s each Footman's BUsl, BUsp and Bust levels, IsUnitType
// SLEEPING and STUNNED, its life and its current order are read, and a row is logged when one of them changes. The
// Dreadlords' SPELL_CAST and SPELL_EFFECT are logged with the time. The map's creeps are removed.
// `python3 tools/oww.py parity tools/parity/probes/sleep-spell.j --record` splices it into (4)LostTemple.w3m.
//
// globals
//     unit array sl_u
//     unit array sl_h
//     string array sl_name
//     string array sl_last
//     integer sl_n = 0
//     integer sl_tick = 0
// endglobals
//===========================================================================
function SL_Add takes string name returns nothing
    local integer i = sl_n
    set sl_h[i] = CreateUnit(Player(0), 'Udre', -3000.0 + I2R(i) * 700.0, -2000.0, 90.0)
    set sl_u[i] = CreateUnit(Player(1), 'hfoo', -3000.0 + I2R(i) * 700.0, -1700.0, 270.0)
    call SetUnitAcquireRange(sl_h[i], 0.0)
    call SetUnitAcquireRange(sl_u[i], 0.0)
    call SelectHeroSkill(sl_h[i], 'AUsl')
    call SetUnitState(sl_h[i], UNIT_STATE_MANA, 1000.0)
    set sl_name[i] = name
    call Preload("PROBE " + name + " start x=" + I2S(R2I(GetUnitX(sl_u[i]))) + " y=" + I2S(R2I(GetUnitY(sl_u[i]))))
    set sl_last[i] = ""
    set sl_n = sl_n + 1
endfunction

function SL_B2S takes boolean b returns string
    if b then
        return "1"
    endif
    return "0"
endfunction

function SL_Time takes nothing returns string
    return R2SW(I2R(sl_tick) * 0.05, 1, 2)
endfunction

function SL_Log takes nothing returns nothing
    local integer i = 0
    local unit u
    local string s
    loop
        exitwhen i >= sl_n
        set u = sl_u[i]
        set s = "busl=" + I2S(GetUnitAbilityLevel(u, 'BUsl')) + " busp=" + I2S(GetUnitAbilityLevel(u, 'BUsp')) + " bust=" + I2S(GetUnitAbilityLevel(u, 'Bust')) + " sleeping=" + SL_B2S(IsUnitType(u, UNIT_TYPE_SLEEPING)) + " stunned=" + SL_B2S(IsUnitType(u, UNIT_TYPE_STUNNED)) + " life=" + R2SW(GetUnitState(u, UNIT_STATE_LIFE), 1, 0) + " ord=" + OrderId2String(GetUnitCurrentOrder(u))
        if s != sl_last[i] then
            call Preload("PROBE " + sl_name[i] + " t=" + SL_Time() + " " + s)
            set sl_last[i] = s
        endif
        set i = i + 1
    endloop
    set u = null
endfunction

function SL_Hit takes integer i returns nothing
    call Preload("PROBE " + sl_name[i] + " before hit y=" + I2S(R2I(GetUnitY(sl_u[i]))) + " casterY=" + I2S(R2I(GetUnitY(sl_h[i]))))
    call UnitDamageTarget(sl_h[i], sl_u[i], 10.0, true, false, ATTACK_TYPE_NORMAL, DAMAGE_TYPE_NORMAL, WEAPON_TYPE_WHOKNOWS)
    call Preload("PROBE " + sl_name[i] + " t=" + SL_Time() + " hit life=" + R2SW(GetUnitState(sl_u[i], UNIT_STATE_LIFE), 1, 0))
endfunction

function SL_Tick takes nothing returns nothing
    local integer i = 0
    set sl_tick = sl_tick + 1
    if sl_tick == 10 then
        loop
            exitwhen i >= sl_n
            call IssueTargetOrder(sl_h[i], "sleep", sl_u[i])
            set i = i + 1
        endloop
    elseif sl_tick == 30 then
        call SL_Hit(1)
    elseif sl_tick == 80 then
        call SL_Hit(2)
    endif
    call SL_Log()
    if sl_tick == 200 then
        call Preload("PROBE done S end")
        call PreloadGenEnd("sleep-spell.txt")
        call PauseTimer(GetExpiredTimer())
    endif
endfunction

function SL_Cast takes nothing returns nothing
    call Preload("PROBE caster t=" + SL_Time() + " cast")
endfunction

function SL_Effect takes nothing returns nothing
    call Preload("PROBE caster t=" + SL_Time() + " effect")
endfunction

// Distinguish an issued attack-move from retaliation or a target order (#2198).
function SL_Order takes nothing returns nothing
    local unit u = GetTriggerUnit()
    call Preload("PROBE wake x=" + I2S(R2I(GetUnitX(u))) + " y=" + I2S(R2I(GetUnitY(u))) + " busl=" + I2S(GetUnitAbilityLevel(u, 'BUsl')) + " point=" + I2S(R2I(GetOrderPointX())) + "," + I2S(R2I(GetOrderPointY())))
    call Preload("PROBE order t=" + SL_Time() + " id=" + I2S(GetIssuedOrderId()) + " hitter=" + SL_B2S(GetOrderTargetUnit() == sl_h[2]) + " dx=" + I2S(R2I(GetOrderPointX() - GetUnitX(u))) + " dy=" + I2S(R2I(GetOrderPointY() - GetUnitY(u))))
endfunction

// A point order doesn't establish whom the Footman actually hits.
function SL_Answer takes nothing returns nothing
    if GetEventDamageSource() == sl_u[2] then
        call Preload("PROBE hit-late answer t=" + SL_Time() + " damage=" + R2SW(GetEventDamage(), 1, 1))
    endif
endfunction

function SL_Remove takes nothing returns nothing
    call RemoveUnit(GetEnumUnit())
endfunction

function Probe_Start takes nothing returns nothing
    local group g = CreateGroup()
    local trigger t = CreateTrigger()
    call GroupEnumUnitsOfPlayer(g, Player(PLAYER_NEUTRAL_AGGRESSIVE), null)
    call ForGroup(g, function SL_Remove)
    call DestroyGroup(g)
    set g = null
    call PreloadGenClear()
    call PreloadGenStart()
    call SL_Add("still")
    call SL_Add("hit-grace")
    call SL_Add("hit-late")
    call TriggerRegisterPlayerUnitEvent(t, Player(0), EVENT_PLAYER_UNIT_SPELL_CAST, null)
    call TriggerAddAction(t, function SL_Cast)
    set t = CreateTrigger()
    call TriggerRegisterPlayerUnitEvent(t, Player(0), EVENT_PLAYER_UNIT_SPELL_EFFECT, null)
    call TriggerAddAction(t, function SL_Effect)
    set t = CreateTrigger()
    call TriggerRegisterUnitEvent(t, sl_u[2], EVENT_UNIT_ISSUED_POINT_ORDER)
    call TriggerRegisterUnitEvent(t, sl_u[2], EVENT_UNIT_ISSUED_TARGET_ORDER)
    call TriggerAddAction(t, function SL_Order)
    set t = CreateTrigger()
    call TriggerRegisterUnitEvent(t, sl_h[2], EVENT_UNIT_DAMAGED)
    call TriggerAddAction(t, function SL_Answer)
    set t = null
    call TimerStart(CreateTimer(), 0.05, true, function SL_Tick)
endfunction
