//===========================================================================
// PROBE (issue #2939): unit types with one field of the object editor empty or 0. Every EF_Type line makes a custom
// type of the stock unit before the dot with the one edit after it; empty-unit-fields.py reads those lines and builds
// the map's object data from them. Four lanes on Lost Temple's open ground take 16 rounds of 6 s: what the natives
// answer, a move order 90 degrees off and a turn to 180 degrees, 2 s of an attack order on a paused Ogre
// 110 away, 1 s idle with the Ogre 300 away, what 20 damage of each attack type takes, and an enemy
// Footman's attack order.
// Run: python3 tools/parity/probes/empty-unit-fields.py
// Places are rounded to 50 units, facings to 5 degrees and times to 0.1 s.
//===========================================================================
// globals
//     integer array ef_type
//     string array ef_name
//     string array ef_is
//     string array ef_row
//     integer ef_count = 0
//     integer ef_at = 0
//     integer ef_step = 0
//     unit array ef_unit
//     unit array ef_foe
//     unit array ef_man
//     integer array ef_hits
//     real array ef_first
//     boolean array ef_hurt
//     timer ef_clock = null
//     trigger ef_hit = null
// endglobals

function EF_Bool takes boolean b returns string
    if b then
        return "1"
    endif
    return "0"
endfunction

function EF_Add takes integer lane, string s returns nothing
    set ef_row[ef_at + lane] = ef_row[ef_at + lane] + s
endfunction

function EF_Type takes integer id, string name returns nothing
    set ef_type[ef_count] = id
    set ef_name[ef_count] = name
    set ef_is[ef_count] = ""
    set ef_row[ef_count] = ""
    set ef_count = ef_count + 1
endfunction

function EF_X takes integer lane returns real
    return -3700.0 + 700.0 * lane
endfunction

function EF_Place takes unit u, real x returns nothing
    call SetUnitPathing(u, false)
    call SetUnitX(u, x)
    call SetUnitY(u, -2880.0)
endfunction

function EF_Dx takes integer lane returns string
    return I2S(50 * (R2I((GetUnitX(ef_unit[lane]) - EF_X(lane)) / 50.0 + 100.5) - 100)) + "," + I2S(50 * (R2I((GetUnitY(ef_unit[lane]) + 2880.0) / 50.0 + 100.5) - 100))
endfunction

function EF_Face takes integer lane returns string
    return I2S(5 * ModuloInteger(R2I(GetUnitFacing(ef_unit[lane]) / 5.0 + 0.5), 72))
endfunction

function EF_Is takes integer lane, unittype t returns string
    return EF_Bool(IsUnitType(ef_unit[lane], t))
endfunction

function EF_Hit takes nothing returns nothing
    local integer lane = 0
    loop
        exitwhen lane > 3
        if GetTriggerUnit() == ef_foe[lane] then
            if ef_hits[lane] == 0 then
                set ef_first[lane] = TimerGetElapsed(ef_clock)
            endif
            set ef_hits[lane] = ef_hits[lane] + 1
            set ef_hurt[lane] = ef_hurt[lane] or GetEventDamage() > 0.0
        endif
        set lane = lane + 1
    endloop
endfunction

function EF_Create takes integer lane returns nothing
    local unit u = CreateUnit(Player(0), ef_type[ef_at + lane], EF_X(lane), -2880.0, 270.0)
    set ef_unit[lane] = u
    call EF_Add(lane, "|speed " + I2S(R2I(GetUnitMoveSpeed(u))) + "," + I2S(R2I(GetUnitDefaultMoveSpeed(u))))
    call EF_Add(lane, "|turn " + R2SW(GetUnitTurnSpeed(u), 1, 4) + "," + R2SW(GetUnitDefaultTurnSpeed(u), 1, 4))
    call EF_Add(lane, "|prop " + R2SW(GetUnitPropWindow(u), 1, 3) + "," + R2SW(GetUnitDefaultPropWindow(u), 1, 3))
    call EF_Add(lane, "|fly " + I2S(R2I(GetUnitFlyHeight(u))))
    call EF_Add(lane, "|acq " + I2S(R2I(GetUnitAcquireRange(u))) + "," + I2S(R2I(GetUnitDefaultAcquireRange(u))))
    call EF_Add(lane, "|life " + I2S(R2I(GetWidgetLife(u))) + "/" + I2S(R2I(GetUnitState(u, UNIT_STATE_MAX_LIFE))))
    call EF_Add(lane, "|mana " + I2S(R2I(GetUnitState(u, UNIT_STATE_MANA))) + "/" + I2S(R2I(GetUnitState(u, UNIT_STATE_MAX_MANA))))
    call EF_Add(lane, "|amov " + I2S(GetUnitAbilityLevel(u, 'Amov')) + " aatk " + I2S(GetUnitAbilityLevel(u, 'Aatk')))
    call EF_Add(lane, "|is " + EF_Is(lane, UNIT_TYPE_HERO) + EF_Is(lane, UNIT_TYPE_DEAD) + EF_Is(lane, UNIT_TYPE_STRUCTURE))
    call EF_Add(lane, EF_Is(lane, UNIT_TYPE_FLYING) + EF_Is(lane, UNIT_TYPE_GROUND) + EF_Is(lane, UNIT_TYPE_ATTACKS_FLYING))
    call EF_Add(lane, EF_Is(lane, UNIT_TYPE_ATTACKS_GROUND) + EF_Is(lane, UNIT_TYPE_MELEE_ATTACKER) + EF_Is(lane, UNIT_TYPE_RANGED_ATTACKER))
    call EF_Add(lane, "|food " + I2S(GetUnitFoodUsed(u)) + " points " + I2S(GetUnitPointValue(u)) + " level " + I2S(GetUnitLevel(u)))
    call EF_Add(lane, "|race " + I2S(GetHandleId(GetUnitRace(u))) + " name " + GetUnitName(u))
    call EF_Add(lane, "|hero " + I2S(GetHeroStr(u, false)) + "," + I2S(GetHeroAgi(u, false)) + "," + I2S(GetHeroInt(u, false)))
    set ef_is[ef_at + lane] = ef_row[ef_at + lane]
    set ef_row[ef_at + lane] = ""
    call EF_Add(lane, "|move " + EF_Bool(IssuePointOrder(u, "move", EF_X(lane) + 250.0, -2880.0)))
endfunction

function EF_Turn takes integer lane returns nothing
    call EF_Add(lane, " walked " + EF_Dx(lane) + " faced " + EF_Face(lane))
    call IssueImmediateOrder(ef_unit[lane], "stop")
    call SetUnitPosition(ef_unit[lane], EF_X(lane), -2880.0)
    call SetUnitFacing(ef_unit[lane], 180.0)
endfunction

function EF_Attack takes integer lane returns nothing
    call EF_Add(lane, " turned " + EF_Face(lane))
    set ef_foe[lane] = CreateUnit(Player(PLAYER_NEUTRAL_AGGRESSIVE), 'ogru', EF_X(lane) + 110.0, -2880.0, 180.0)
    call EF_Place(ef_foe[lane], EF_X(lane) + 110.0)
    call PauseUnit(ef_foe[lane], true)
    call TriggerRegisterUnitEvent(ef_hit, ef_foe[lane], EVENT_UNIT_DAMAGED)
    set ef_hits[lane] = 0
    set ef_first[lane] = 0.0
    set ef_hurt[lane] = false
    call EF_Add(lane, "|attack " + EF_Bool(IssueTargetOrder(ef_unit[lane], "attack", ef_foe[lane])))
endfunction

function EF_Idle takes integer lane returns nothing
    call EF_Add(lane, " order " + I2S(GetUnitCurrentOrder(ef_unit[lane])) + " hits " + I2S(ef_hits[lane]))
    call EF_Add(lane, " first " + R2SW(ef_first[lane], 1, 1) + " hurt " + EF_Bool(ef_hurt[lane]) + " at " + EF_Dx(lane) + " faced " + EF_Face(lane))
    call IssueImmediateOrder(ef_unit[lane], "stop")
    call SetUnitPosition(ef_unit[lane], EF_X(lane), -2880.0)
    call SetUnitX(ef_foe[lane], EF_X(lane) + 300.0)
    set ef_hits[lane] = 0
endfunction

function EF_Damage takes integer lane, attacktype a returns nothing
    local real life
    call SetWidgetLife(ef_unit[lane], GetUnitState(ef_unit[lane], UNIT_STATE_MAX_LIFE))
    set life = GetWidgetLife(ef_unit[lane])
    call UnitDamageTarget(ef_man[lane], ef_unit[lane], 20.0, true, false, a, DAMAGE_TYPE_NORMAL, WEAPON_TYPE_WHOKNOWS)
    call EF_Add(lane, " " + R2SW(life - GetWidgetLife(ef_unit[lane]), 1, 1))
endfunction

function EF_Suffer takes integer lane returns nothing
    call EF_Add(lane, "|idle order " + I2S(GetUnitCurrentOrder(ef_unit[lane])) + " hit " + EF_Bool(ef_hits[lane] > 0) + " at " + EF_Dx(lane))
    call RemoveUnit(ef_foe[lane])
    call IssueImmediateOrder(ef_unit[lane], "stop")
    call SetUnitPosition(ef_unit[lane], EF_X(lane), -2880.0)
    set ef_man[lane] = CreateUnit(Player(1), 'hfoo', EF_X(lane) - 90.0, -2880.0, 0.0)
    call EF_Add(lane, "|takes")
    call EF_Damage(lane, ATTACK_TYPE_MELEE)
    call EF_Damage(lane, ATTACK_TYPE_PIERCE)
    call EF_Damage(lane, ATTACK_TYPE_SIEGE)
    call EF_Damage(lane, ATTACK_TYPE_MAGIC)
    call EF_Damage(lane, ATTACK_TYPE_CHAOS)
    call EF_Damage(lane, ATTACK_TYPE_HERO)
    call SetWidgetLife(ef_unit[lane], GetUnitState(ef_unit[lane], UNIT_STATE_MAX_LIFE))
    call PauseUnit(ef_unit[lane], true)
    call EF_Add(lane, "|attacked " + EF_Bool(IssueTargetOrder(ef_man[lane], "attack", ef_unit[lane])))
endfunction

function EF_Clear takes integer lane returns nothing
    call EF_Add(lane, " hurt " + EF_Bool(GetWidgetLife(ef_unit[lane]) < GetUnitState(ef_unit[lane], UNIT_STATE_MAX_LIFE) - 1.0))
    call RemoveUnit(ef_unit[lane])
    call RemoveUnit(ef_man[lane])
endfunction

function EF_Finish takes nothing returns nothing
    local integer i = 0
    loop
        exitwhen i >= ef_count
        call Preload("PROBE " + ef_name[i] + " is" + ef_is[i])
        call Preload("PROBE " + ef_name[i] + " does" + ef_row[i])
        set i = i + 1
    endloop
    call Preload("PROBE done S end")
    call PreloadGenEnd("empty-unit-fields.txt")
endfunction

function EF_Step takes nothing returns nothing
    local integer lane = 0
    if ef_step == 0 and ef_at >= ef_count then
        call PauseTimer(GetExpiredTimer())
        call EF_Finish()
        return
    endif
    loop
        exitwhen lane > 3 or ef_at + lane >= ef_count
        if ef_step == 0 then
            call EF_Create(lane)
        elseif ef_step == 1 then
            call EF_Turn(lane)
        elseif ef_step == 2 then
            call EF_Attack(lane)
        elseif ef_step == 4 then
            call EF_Idle(lane)
        elseif ef_step == 5 then
            call EF_Suffer(lane)
        elseif ef_step == 6 then
            call EF_Clear(lane)
        endif
        set lane = lane + 1
    endloop
    if ef_step == 2 then
        call TimerStart(ef_clock, 100.0, false, null)
    endif
    set ef_step = ef_step + 1
    if ef_step > 6 then
        set ef_step = 0
        set ef_at = ef_at + 4
        call EF_Step()
    endif
endfunction

function EF_Types takes nothing returns nothing
    call EF_Type('hfoo', "hfoo")
    call EF_Type('hrif', "hrif")
    call EF_Type('hsor', "hsor")
    call EF_Type('earc', "earc")
    call EF_Type('h000', "hfoo.umvr=0")
    call EF_Type('h001', "hfoo.umvt=")
    call EF_Type('h002', "hfoo.umvt=_")
    call EF_Type('h003', "hfoo.uprw=0")
    call EF_Type('h004', "hfoo.uori=0")
    call EF_Type('h005', "hfoo.umas=0")
    call EF_Type('h006', "hfoo.umis=0")
    call EF_Type('h007', "hfoo.uacq=0")
    call EF_Type('h008', "hfoo.uhpm=0")
    call EF_Type('h009', "hfoo.usid=0")
    call EF_Type('h00A', "hfoo.udty=")
    call EF_Type('h00B', "hfoo.utar=")
    call EF_Type('h00C', "hfoo.utyp=")
    call EF_Type('h00D', "hfoo.urac=")
    call EF_Type('h00E', "hfoo.usca=0")
    call EF_Type('h00F', "hfoo.ussc=0")
    call EF_Type('h00G', "hfoo.ua1c=0")
    call EF_Type('h00H', "hfoo.udp1=0")
    call EF_Type('h00I', "hfoo.ubs1=0")
    call EF_Type('h00J', "hfoo.ua1d=0")
    call EF_Type('h00K', "hfoo.ua1s=0")
    call EF_Type('h00L', "hfoo.ua1b=0")
    call EF_Type('h00M', "hfoo.ua1r=0")
    call EF_Type('h00N', "hfoo.ua1t=")
    call EF_Type('h00O', "hfoo.ua1w=")
    call EF_Type('h00P', "hfoo.ua1g=")
    call EF_Type('h00Q', "hfoo.uaen=0")
    call EF_Type('h00R', "hfoo.urb1=0")
    call EF_Type('h00S', "hfoo.unam=")
    call EF_Type('h00T', "hfoo.ulev=0")
    call EF_Type('h00U', "hfoo.umvs=0")
    call EF_Type('h00V', "hrif.ua1c=0")
    call EF_Type('h00W', "hrif.ua1r=0")
    call EF_Type('h00X', "hrif.ua1w=")
    call EF_Type('h00Y', "hrif.ua1g=")
    call EF_Type('h00Z', "hrif.uacq=0")
    call EF_Type('h010', "hrif.umvr=0")
    call EF_Type('h011', "hrif.ua1t=")
    call EF_Type('h012', "hsor.umpm=0")
    call EF_Type('h013', "hsor.umpi=0")
    call EF_Type('h014', "hsor.umvt=")
    call EF_Type('h015', "hsor.umvr=0")
    call EF_Type('h016', "hgry.umvt=")
    call EF_Type('h017', "hgry.umvh=0")
    call EF_Type('h018', "hmtm.ua1f=0")
    call EF_Type('h019', "hmtm.ua1p=")
    call EF_Type('e000', "earc.ua1z=0")
    call EF_Type('e001', "earc.ua1m=")
    call EF_Type('H01A', "Hpal.ustr=0")
    call EF_Type('H01B', "Hpal.uagi=0")
    call EF_Type('H01C', "Hpal.uint=0")
    call EF_Type('H01D', "Hpal.upra=")
    call EF_Type('H01E', "Hpal.umvr=0")
endfunction

function EF_Remove takes nothing returns nothing
    call RemoveUnit(GetEnumUnit())
endfunction

function Probe_Start takes nothing returns nothing
    local group g = CreateGroup()
    call PreloadGenClear()
    call PreloadGenStart()
    call FogEnable(false)
    call FogMaskEnable(false)
    call GroupEnumUnitsInRange(g, 0.0, 0.0, 20000.0, null)
    call ForGroup(g, function EF_Remove)
    call DestroyGroup(g)
    call EF_Types()
    set ef_clock = CreateTimer()
    set ef_hit = CreateTrigger()
    call TriggerAddAction(ef_hit, function EF_Hit)
    call TimerStart(CreateTimer(), 1.0, true, function EF_Step)
endfunction
