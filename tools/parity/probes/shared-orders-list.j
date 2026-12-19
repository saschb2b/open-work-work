//===========================================================================
// PROBE (#3128): more of shared-orders.j: which of two abilities with one order comes first when they stand in the unit
// type's own list, when a Hero learned one, and for a point order; and the events when one "stomp" is two casts.
// 'h000' is a Priest type whose list is ACsw,Aslo and 'h001' one whose list is Aslo,ACsw; 'H002' is a Mountain King type
// whose skills are AHtb,ANsb:
//   maptool -objects flat.w3x ... -new hmpr -new hmpr -new Hmkg -obj "h000.uabi=ACsw,Aslo" -obj "h001.uabi=Aslo,ACsw"
//     -obj "H002.uhab=AHtb,ANsb" -save types.w3x
//   mpqtool -mpq types.w3x cat war3map.w3u > build/shared-orders.w3u
// Run: tools/oww.py parity tools/parity/probes/shared-orders-list.j --record --import war3map.w3u=build/shared-orders.w3u
// Rows: scene | first order's answer, the spell whose EFFECT came, mana left | the same for a second order 3 s later;
// the stomp rows list every spell event with its time (H channel, C cast, E effect, F finish, N endcast).
// globals
//     unit array sl_caster
//     unit array sl_first
//     string array sl_row
//     string array sl_order
//     string array sl_cast
//     integer sl_used = 0
//     integer sl_round = 0
//     timer sl_clock = null
// endglobals
//===========================================================================
function SL_Id takes integer id returns string
    local string all = "ABCDEFGHIJKLMNOPQRSTUVWXYZ"
    local string low = "abcdefghijklmnopqrstuvwxyz"
    local string s = ""
    local integer i = 0
    local integer c
    loop
        exitwhen i == 4
        set c = id - id / 256 * 256
        set id = id / 256
        if c >= 97 then
            set s = SubString(low, c - 97, c - 96) + s
        elseif c >= 65 then
            set s = SubString(all, c - 65, c - 64) + s
        else
            set s = I2S(c - 48) + s
        endif
        set i = i + 1
    endloop
    return s
endfunction

function SL_Event takes nothing returns nothing
    local integer i = GetUnitUserData(GetTriggerUnit())
    local eventid e = GetTriggerEventId()
    local string s = "E"
    if GetTriggerUnit() != sl_caster[i] then
        return
    endif
    if sl_order[i] != "stomp" then
        if e == EVENT_PLAYER_UNIT_SPELL_EFFECT then
            set sl_cast[i] = sl_cast[i] + " " + SL_Id(GetSpellAbilityId())
        endif
        return
    endif
    if e == EVENT_PLAYER_UNIT_SPELL_CHANNEL then
        set s = "H"
    elseif e == EVENT_PLAYER_UNIT_SPELL_CAST then
        set s = "C"
    elseif e == EVENT_PLAYER_UNIT_SPELL_FINISH then
        set s = "F"
    elseif e == EVENT_PLAYER_UNIT_SPELL_ENDCAST then
        set s = "N"
    elseif e == EVENT_PLAYER_UNIT_ISSUED_ORDER then
        set sl_cast[i] = sl_cast[i] + " order"
        return
    endif
    set sl_cast[i] = sl_cast[i] + " " + s + SubString(SL_Id(GetSpellAbilityId()), 3, 4) + R2SW(TimerGetElapsed(sl_clock), 1, 2)
endfunction

// kind: 0 gives a then b by script, 1 gives a by script and learns b, 2 learns a and gets b by script, 3 gives nothing,
// 4 learns a then b
function SL_Add takes string name, integer carrier, integer kind, integer a, integer b, string order, real mana returns nothing
    local integer i = sl_used
    local real x = -4750.0 + 700.0 * I2R(i - i / 3 * 3)
    local real y = -2600.0 + 420.0 * I2R(i / 3)
    set sl_used = i + 1
    set sl_caster[i] = CreateUnit(Player(0), carrier, x, y, 0.0)
    set sl_first[i] = CreateUnit(Player(1), 'hfoo', x + 260.0, y, 180.0)
    call SetUnitUserData(sl_caster[i], i)
    call UnitAddAbility(sl_caster[i], 'Abun')
    call UnitAddAbility(sl_first[i], 'Abun')
    if kind == 0 then
        call UnitAddAbility(sl_caster[i], a)
        call UnitAddAbility(sl_caster[i], b)
    elseif kind == 1 then
        call UnitAddAbility(sl_caster[i], a)
        call SelectHeroSkill(sl_caster[i], b)
    elseif kind == 2 then
        call SelectHeroSkill(sl_caster[i], a)
        call UnitAddAbility(sl_caster[i], b)
    elseif kind == 4 then
        call SetHeroLevel(sl_caster[i], 5, false)
        call SelectHeroSkill(sl_caster[i], a)
        call SelectHeroSkill(sl_caster[i], b)
    endif
    if kind == 1 or kind == 4 then
        set name = name + " (levels " + I2S(GetUnitAbilityLevel(sl_caster[i], a)) + I2S(GetUnitAbilityLevel(sl_caster[i], b)) + ")"
    endif
    call SetUnitState(sl_caster[i], UNIT_STATE_MANA, mana)
    set sl_order[i] = order
    set sl_row[i] = name
    set sl_cast[i] = ""
endfunction

function SL_Order takes nothing returns nothing
    local integer i = 0
    local boolean ok
    set sl_round = sl_round + 1
    loop
        exitwhen i == sl_used
        if sl_round == 2 then
            set sl_row[i] = sl_row[i] + sl_cast[i] + " " + I2S(R2I(GetUnitState(sl_caster[i], UNIT_STATE_MANA)))
            set sl_cast[i] = ""
        endif
        if sl_order[i] == "stomp" then
            set ok = IssueImmediateOrder(sl_caster[i], sl_order[i])
        elseif sl_order[i] == "blizzard" or sl_order[i] == "silence" then
            set ok = IssuePointOrder(sl_caster[i], sl_order[i], GetUnitX(sl_first[i]), GetUnitY(sl_first[i]))
        else
            set ok = IssueTargetOrder(sl_caster[i], sl_order[i], sl_first[i])
        endif
        if ok then
            set sl_row[i] = sl_row[i] + " | yes " + I2S(GetUnitCurrentOrder(sl_caster[i]))
        else
            set sl_row[i] = sl_row[i] + " | no"
        endif
        set i = i + 1
    endloop
endfunction

function SL_End takes nothing returns nothing
    local integer i = 0
    loop
        exitwhen i == sl_used
        call Preload("PROBE " + sl_row[i] + sl_cast[i] + " " + I2S(R2I(GetUnitState(sl_caster[i], UNIT_STATE_MANA))))
        set i = i + 1
    endloop
    call Preload("PROBE done S end")
    call PreloadGenEnd("shared-orders-list.txt")
endfunction

function SL_Cooling takes nothing returns nothing
    call IssueImmediateOrder(sl_caster[10], "stomp")
endfunction

function SL_Start takes nothing returns nothing
    set sl_clock = CreateTimer()
    call TimerStart(sl_clock, 100.0, false, null)
    call SL_Add("own list ACsw,Aslo", 'h000', 3, 0, 0, "slow", 200.0)
    call SL_Add("own list Aslo,ACsw", 'h001', 3, 0, 0, "slow", 200.0)
    call SL_Add("added ACbn, learned AHbn", 'Hblm', 1, 'ACbn', 'AHbn', "banish", 300.0)
    call SL_Add("learned AHbn, added ACbn", 'Hblm', 2, 'AHbn', 'ACbn', "banish", 300.0)
    call SL_Add("point: ACbz AHbz", 'hmpr', 0, 'ACbz', 'AHbz', "blizzard", 400.0)
    call SL_Add("point: AHbz ACbz", 'hmpr', 0, 'AHbz', 'ACbz', "blizzard", 400.0)
    call SL_Add("stomp, both: Awrs Awrg", 'hmpr', 0, 'Awrs', 'Awrg', "stomp", 200.0)
    call SL_Add("stomp, both: Awrg Awrs", 'hmpr', 0, 'Awrg', 'Awrs', "stomp", 200.0)
    call SL_Add("stomp, one: Awrs", 'hmpr', 0, 'Awrs', 'Awrs', "stomp", 200.0)
    call SL_Add("stomp, mana 100: Awrg Awrs", 'hmpr', 0, 'Awrg', 'Awrs', "stomp", 100.0)
    call SL_Add("stomp, Awrs cooling, then Awrg added", 'hmpr', 0, 'Awrs', 'Awrs', "stomp", 300.0)
    call SL_Add("stomp, learned AOws, added Awrs", 'Otch', 2, 'AOws', 'Awrs', "stomp", 300.0)
    call SL_Add("skills AHtb,ANsb: learned AHtb, ANsb", 'H002', 4, 'AHtb', 'ANsb', "thunderbolt", 500.0)
    call SL_Add("skills AHtb,ANsb: learned ANsb, AHtb", 'H002', 4, 'ANsb', 'AHtb', "thunderbolt", 500.0)
    call TimerStart(CreateTimer(), 0.3, false, function SL_Cooling)
endfunction

function SL_Late takes nothing returns nothing
    call UnitAddAbility(sl_caster[10], 'Awrg')
    call TimerStart(CreateTimer(), 0.2, false, function SL_Order)
    call TimerStart(CreateTimer(), 3.2, false, function SL_Order)
    call TimerStart(CreateTimer(), 5.8, false, function SL_End)
endfunction

function Probe_Start takes nothing returns nothing
    local trigger t = CreateTrigger()
    call PreloadGenClear()
    call PreloadGenStart()
    call FogEnable(false)
    call FogMaskEnable(false)
    call SetPlayerAllianceStateBJ(Player(0), Player(1), bj_ALLIANCE_UNALLIED)
    call SetPlayerAllianceStateBJ(Player(1), Player(0), bj_ALLIANCE_UNALLIED)
    call TriggerRegisterPlayerUnitEvent(t, Player(0), EVENT_PLAYER_UNIT_ISSUED_ORDER, null)
    call TriggerRegisterPlayerUnitEvent(t, Player(0), EVENT_PLAYER_UNIT_SPELL_CHANNEL, null)
    call TriggerRegisterPlayerUnitEvent(t, Player(0), EVENT_PLAYER_UNIT_SPELL_CAST, null)
    call TriggerRegisterPlayerUnitEvent(t, Player(0), EVENT_PLAYER_UNIT_SPELL_EFFECT, null)
    call TriggerRegisterPlayerUnitEvent(t, Player(0), EVENT_PLAYER_UNIT_SPELL_FINISH, null)
    call TriggerRegisterPlayerUnitEvent(t, Player(0), EVENT_PLAYER_UNIT_SPELL_ENDCAST, null)
    call TriggerAddAction(t, function SL_Event)
    call TimerStart(CreateTimer(), 1.0, false, function SL_Start)
    call TimerStart(CreateTimer(), 3.0, false, function SL_Late)
    set t = null
endfunction
