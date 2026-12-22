// PROBE (#3342): what 1.29.2 lets happen to a Blademaster while Mirror Image hides him. input-mirror-select.j showed that
// he stays selected, takes no order of his player and reads "Invulnerable". Here a script orders him, hurts him, pauses
// him, moves him, kills him and removes him 1.5 s after the cast. The map's Mirror Image waits 4 s (DataD) instead of
// 0.5, so he is hidden from 0.3 s to about 4.5 s:
//   maptool -objects "<game>/Maps/(4)LostTemple.w3m" -data War3.mpq -data War3x.mpq -data War3xLocal.mpq
//     -obj AOmi.Omi4:1=4 -save build/holds/mirror.w3m
// Every unit is a level 3 Blademaster facing 270 with Mirror Image and Wind Walk, 300 life and 200 mana at the cast.
// Rows: the case, the seconds, the step with its answer, then the current order, hidden, paused, life, mana, how far he is
// from where he cast it, whether a range enumeration round that place finds him, and the images alive there with the
// life of one. The enemies go at 1.6 s, so nobody fights.
//   event rows: the case, the seconds and the id of each order event (o none, p point, t target)
//   none: nothing; move, smart, attackpoint: point orders; attack: a Footman; stop, hold, windwalk, mirror: no target
//   item: a Potion of Healing by UnitUseItem; damage: 100 by UnitDamageTarget; life: SetUnitState to 500
//   bolt: an enemy's Storm Bolt ordered at him, blast: UnitDamagePoint round his place
//   pause: PauseUnit(true) at 1.5 s and false at 3 s; place: SetUnitPosition 200 to the east
//   kill: KillUnit; remove: RemoveUnit at 5.5 s, once the image is there, and the images counted after it
//   killlate: KillUnit at 5.5 s, the images counted after it; "after" rows: these three up to 15.5 s
// Run: tools/oww.py parity mirror-hidden --stock "$PWD/build/holds/mirror.w3m" --ensure --timeout 200
//
// globals
//     timer mih_clock = null
//     unit array mih_u
//     string array mih_name
//     real array mih_x
//     real array mih_y
//     integer mih_n = 0
//     integer mih_step = 0
//     integer mih_images = 0
//     integer mih_life = 0
//     unit mih_foe = null
//     unit mih_king = null
//     item mih_item = null
// endglobals

function MIH_Clear takes nothing returns nothing
    call RemoveUnit(GetEnumUnit())
endfunction

function MIH_Bool takes boolean b returns string
    if b then
        return "true"
    endif
    return "false"
endfunction

function MIH_Time takes nothing returns string
    return R2SW(TimerGetElapsed(mih_clock), 1, 1)
endfunction

function MIH_Unit takes string name returns nothing
    local real x = GetStartLocationX(0) - 700.0 + 400.0 * ModuloInteger(mih_n, 5)
    local real y = GetStartLocationY(0) - 200.0 + 400.0 * (mih_n / 5)
    local unit u = CreateUnit(Player(0), 'Obla', x, y, 270.0)
    set mih_u[mih_n] = u
    set mih_name[mih_n] = name
    call SetHeroLevel(u, 3, false)
    call SelectHeroSkill(u, 'AOmi')
    call SelectHeroSkill(u, 'AOwk')
    call SetUnitAcquireRange(u, 0.0)
    call SetUnitUserData(u, mih_n + 1)
    set mih_n = mih_n + 1
endfunction

function MIH_Count takes nothing returns nothing
    if IsUnitIllusion(GetEnumUnit()) and GetWidgetLife(GetEnumUnit()) > 0.405 then
        set mih_images = mih_images + 1
        set mih_life = R2I(GetWidgetLife(GetEnumUnit()) + 0.5)
    endif
endfunction

function MIH_Row takes integer i, string what returns nothing
    local unit u = mih_u[i]
    local group g = CreateGroup()
    local string s = "PROBE " + mih_name[i] + " " + MIH_Time() + " " + what
    local real dx = GetUnitX(u) - mih_x[i]
    local real dy = GetUnitY(u) - mih_y[i]
    set mih_images = 0
    set mih_life = 0
    call GroupEnumUnitsInRange(g, mih_x[i], mih_y[i], 190.0, null)
    set s = s + " now " + I2S(GetUnitCurrentOrder(u)) + " hidden " + MIH_Bool(IsUnitHidden(u)) + " paused " + MIH_Bool(IsUnitPaused(u))
    set s = s + " life " + I2S(R2I(GetWidgetLife(u) + 0.5)) + " mana " + I2S(R2I(GetUnitState(u, UNIT_STATE_MANA) + 0.5))
    set s = s + " off " + I2S(R2I(SquareRoot(dx * dx + dy * dy) / 10.0 + 0.5) * 10) + " found " + MIH_Bool(IsUnitInGroup(u, g))
    call ForGroup(g, function MIH_Count)
    call Preload(s + " images " + I2S(mih_images) + " with " + I2S(mih_life))
    call DestroyGroup(g)
endfunction

function MIH_Rows takes string what returns nothing
    local integer i = 0
    loop
        exitwhen i >= mih_n
        call MIH_Row(i, what)
        set i = i + 1
    endloop
endfunction

function MIH_Event takes nothing returns nothing
    local eventid e = GetTriggerEventId()
    local string s = "o"
    if GetUnitUserData(GetTriggerUnit()) == 0 then
        return
    endif
    if e == EVENT_PLAYER_UNIT_ISSUED_POINT_ORDER then
        set s = "p"
    elseif e == EVENT_PLAYER_UNIT_ISSUED_TARGET_ORDER then
        set s = "t"
    endif
    call Preload("PROBE " + mih_name[GetUnitUserData(GetTriggerUnit()) - 1] + " " + MIH_Time() + " event " + s + I2S(GetIssuedOrderId()))
endfunction

function MIH_Cast takes nothing returns nothing
    local integer i = 0
    loop
        exitwhen i >= mih_n
        set mih_x[i] = GetUnitX(mih_u[i])
        set mih_y[i] = GetUnitY(mih_u[i])
        call SetWidgetLife(mih_u[i], 300.0)
        call SetUnitState(mih_u[i], UNIT_STATE_MANA, 200.0)
        call MIH_Row(i, "cast " + MIH_Bool(IssueImmediateOrder(mih_u[i], "mirrorimage")))
        set i = i + 1
    endloop
endfunction

function MIH_Do takes integer i, boolean said returns nothing
    call MIH_Row(i, "said " + MIH_Bool(said))
endfunction

function MIH_Act takes nothing returns nothing
    local boolean said
    call MIH_Do(1, IssuePointOrder(mih_u[1], "move", mih_x[1] + 100.0, mih_y[1] - 300.0))
    call MIH_Do(2, IssuePointOrder(mih_u[2], "smart", mih_x[2] + 100.0, mih_y[2] - 300.0))
    call MIH_Do(3, IssuePointOrder(mih_u[3], "attack", mih_x[3] + 100.0, mih_y[3] - 300.0))
    call MIH_Do(4, IssueTargetOrder(mih_u[4], "attack", mih_foe))
    call MIH_Do(5, IssueImmediateOrder(mih_u[5], "stop"))
    call MIH_Do(6, IssueImmediateOrder(mih_u[6], "holdposition"))
    call MIH_Do(7, IssueImmediateOrder(mih_u[7], "windwalk"))
    call UnitResetCooldown(mih_u[8])
    call MIH_Do(8, IssueImmediateOrder(mih_u[8], "mirrorimage"))
    call MIH_Do(9, UnitUseItem(mih_u[9], mih_item))
    call MIH_Do(10, UnitDamageTarget(mih_foe, mih_u[10], 100.0, true, false, ATTACK_TYPE_CHAOS, DAMAGE_TYPE_UNIVERSAL, WEAPON_TYPE_WHOKNOWS))
    call SetWidgetLife(mih_u[11], 500.0)
    call MIH_Do(11, true)
    call MIH_Do(12, IssueTargetOrder(mih_king, "thunderbolt", mih_u[12]))
    call MIH_Do(13, UnitDamagePoint(mih_foe, 0.0, 150.0, mih_x[13], mih_y[13], 100.0, true, false, ATTACK_TYPE_CHAOS, DAMAGE_TYPE_UNIVERSAL, WEAPON_TYPE_WHOKNOWS))
    call PauseUnit(mih_u[14], true)
    call MIH_Do(14, true)
    call SetUnitPosition(mih_u[15], mih_x[15] + 200.0, mih_y[15])
    call MIH_Do(15, true)
    call KillUnit(mih_u[16])
    call MIH_Do(16, true)
endfunction

function MIH_Tick takes nothing returns nothing
    local integer i = 0
    set mih_step = mih_step + 1
    if mih_step == 1 then
        call MIH_Cast()
    elseif mih_step == 11 then
        call MIH_Rows("look")
    elseif mih_step == 16 then
        call MIH_Act()
    elseif mih_step == 17 then
        call RemoveUnit(mih_king)
        call RemoveUnit(mih_foe)
    elseif mih_step == 21 or mih_step == 41 or mih_step == 54 or mih_step == 61 or mih_step == 81 then
        call MIH_Rows("look")
    elseif mih_step == 31 then
        call PauseUnit(mih_u[14], false)
        call MIH_Row(14, "let go")
    elseif mih_step == 56 then
        call RemoveUnit(mih_u[17])
        call KillUnit(mih_u[18])
    elseif mih_step > 56 and mih_step < 160 and (mih_step < 60 or ModuloInteger(mih_step, 5) == 0) then
        call MIH_Row(16, "after")
        call MIH_Row(17, "after")
        call MIH_Row(18, "after")
    elseif mih_step == 160 then
        call Preload("PROBE done S end")
        call PreloadGenEnd("mirror-hidden.txt")
        call PauseTimer(GetExpiredTimer())
    endif
endfunction

function MIH_Run takes nothing returns nothing
    set mih_clock = CreateTimer()
    call MIH_Unit("none")
    call MIH_Unit("move")
    call MIH_Unit("smart")
    call MIH_Unit("attackpoint")
    call MIH_Unit("attack")
    call MIH_Unit("stop")
    call MIH_Unit("hold")
    call MIH_Unit("windwalk")
    call MIH_Unit("mirror")
    call MIH_Unit("item")
    set mih_item = UnitAddItemById(mih_u[9], 'phea')
    call MIH_Unit("damage")
    call MIH_Unit("life")
    call MIH_Unit("bolt")
    call MIH_Unit("blast")
    call MIH_Unit("pause")
    call MIH_Unit("place")
    call MIH_Unit("kill")
    call MIH_Unit("remove")
    call MIH_Unit("killlate")
    set mih_foe = CreateUnit(Player(PLAYER_NEUTRAL_AGGRESSIVE), 'hfoo', GetUnitX(mih_u[4]), GetUnitY(mih_u[4]) - 300.0, 270.0)
    call PauseUnit(mih_foe, true)
    set mih_king = CreateUnit(Player(1), 'Hmkg', GetUnitX(mih_u[12]), GetUnitY(mih_u[12]) - 180.0, 90.0)
    call SelectHeroSkill(mih_king, 'AHtb')
    call SetUnitAcquireRange(mih_king, 0.0)
    call TimerStart(mih_clock, 100.0, false, null)
    call TimerStart(CreateTimer(), 0.1, true, function MIH_Tick)
endfunction

function Probe_Start takes nothing returns nothing
    local group g = CreateGroup()
    local trigger t = CreateTrigger()
    call GroupEnumUnitsInRect(g, bj_mapInitialPlayableArea, null)
    call ForGroup(g, function MIH_Clear)
    call DestroyGroup(g)
    call PreloadGenClear()
    call PreloadGenStart()
    call TriggerRegisterTimerEvent(t, 0.5, false)
    call TriggerAddAction(t, function MIH_Run)
    set t = CreateTrigger()
    call TriggerRegisterPlayerUnitEvent(t, Player(0), EVENT_PLAYER_UNIT_ISSUED_ORDER, null)
    call TriggerRegisterPlayerUnitEvent(t, Player(0), EVENT_PLAYER_UNIT_ISSUED_POINT_ORDER, null)
    call TriggerRegisterPlayerUnitEvent(t, Player(0), EVENT_PLAYER_UNIT_ISSUED_TARGET_ORDER, null)
    call TriggerAddAction(t, function MIH_Event)
endfunction
