// Ethereal (Banish) damage in 1.29.2: script damage of every attack type with damage types NORMAL, MAGIC, UNKNOWN,
// UNIVERSAL and FIRE against a Banished enemy Footman and a Banished own Footman (Misc EtherealDamageBonusAlly), and
// real attacks of a Sorceress (magic) and a Footman (normal) on a Banished enemy. Banish comes from level-1 Blood
// Mages at 1 s; hits start at 3 s. Targets have 10000 life, armor 0, topped up before each script hit. Lines:
//   e <target> <attacktype> <damagetype> <life lost>      script damage, source a Player 0 Footman
//   ord <attacker> <IssueTargetOrder result>               h <t> <attacker> <damage>   a <t> <attacker>
//   buff <target> <has BHbn>
// Splice into (4)LostTemple.w3m and run on both engines.
// globals
//     unit array cet_tgt
//     string array cet_name
//     unit cet_src = null
//     unit cet_sorc = null
//     unit cet_foot = null
//     timer cet_clock = null
// endglobals

function CET_Hit takes integer i, integer atk, integer dt returns nothing
    local real before
    call SetUnitState(cet_tgt[i], UNIT_STATE_LIFE, 10000.0)
    set before = GetUnitState(cet_tgt[i], UNIT_STATE_LIFE)
    call UnitDamageTarget(cet_src, cet_tgt[i], 100.0, true, false, ConvertAttackType(atk), ConvertDamageType(dt), WEAPON_TYPE_WHOKNOWS)
    call Preload("PROBE e " + cet_name[i] + " " + I2S(atk) + " " + I2S(dt) + " " + R2S(before - GetUnitState(cet_tgt[i], UNIT_STATE_LIFE)))
endfunction

function CET_OnHit takes nothing returns nothing
    local unit s = GetEventDamageSource()
    if s == cet_sorc or s == cet_foot then
        call Preload("PROBE h " + R2S(TimerGetElapsed(cet_clock)) + " " + GetUnitName(s) + " " + R2S(GetEventDamage()))
    endif
    set s = null
endfunction

function CET_OnSwing takes nothing returns nothing
    if GetAttacker() == cet_sorc or GetAttacker() == cet_foot then
        call Preload("PROBE a " + R2S(TimerGetElapsed(cet_clock)) + " " + GetUnitName(GetAttacker()))
    endif
endfunction

function CET_End takes nothing returns nothing
    call Preload("PROBE done S end")
    call PreloadGenEnd("combat-ethereal.txt")
endfunction

function CET_Run takes nothing returns nothing
    local integer i = 0
    local integer a
    local trigger tr = CreateTrigger()
    loop
        exitwhen i > 2
        call Preload("PROBE buff " + cet_name[i] + " " + I2S(GetUnitAbilityLevel(cet_tgt[i], 'BHbn')))
        set i = i + 1
    endloop
    set i = 0
    loop
        exitwhen i > 1
        set a = 0
        loop
            exitwhen a > 6
            call CET_Hit(i, a, 4)
            call CET_Hit(i, a, 14)
            call CET_Hit(i, a, 0)
            call CET_Hit(i, a, 26)
            call CET_Hit(i, a, 8)
            set a = a + 1
        endloop
        set i = i + 1
    endloop
    set cet_clock = CreateTimer()
    call TimerStart(cet_clock, 1000.0, false, null)
    call TriggerRegisterPlayerUnitEvent(tr, Player(0), EVENT_PLAYER_UNIT_ATTACKED, null)
    call TriggerAddAction(tr, function CET_OnSwing)
    set tr = CreateTrigger()
    call TriggerRegisterUnitEvent(tr, cet_tgt[2], EVENT_UNIT_DAMAGED)
    call TriggerAddAction(tr, function CET_OnHit)
    set cet_sorc = CreateUnit(Player(0), 'hsor', -1500.0, -2700.0, 270.0)
    set cet_foot = CreateUnit(Player(0), 'hfoo', -1500.0, -3000.0, 270.0)
    call Preload("PROBE ord sorceress " + I2S(IntegerTertiaryOp(IssueTargetOrder(cet_sorc, "attack", cet_tgt[2]), 1, 0)))
    call Preload("PROBE ord footman " + I2S(IntegerTertiaryOp(IssueTargetOrder(cet_foot, "attack", cet_tgt[2]), 1, 0)))
    call TimerStart(CreateTimer(), 6.0, false, function CET_End)
endfunction

function CET_Banish takes nothing returns nothing
    local integer i = 0
    local unit m
    loop
        exitwhen i > 2
        set m = CreateUnit(Player(0), 'Hblm', GetUnitX(cet_tgt[i]), GetUnitY(cet_tgt[i]) + 300.0, 270.0)
        call SelectHeroSkill(m, 'AHbn')
        call Preload("PROBE ord banish" + I2S(i) + " " + I2S(IntegerTertiaryOp(IssueTargetOrder(m, "banish", cet_tgt[i]), 1, 0)))
        set i = i + 1
    endloop
    set m = null
    call TimerStart(CreateTimer(), 2.0, false, function CET_Run)
endfunction

function CET_Tgt takes integer i, integer owner, string name, real x returns nothing
    set cet_tgt[i] = CreateUnit(Player(owner), 'hfoo', x, -3200.0, 90.0)
    call PauseUnit(cet_tgt[i], true)
    call BlzSetUnitMaxHP(cet_tgt[i], 10000)
    call SetUnitState(cet_tgt[i], UNIT_STATE_LIFE, 10000.0)
    call BlzSetUnitArmor(cet_tgt[i], 0.0)
    set cet_name[i] = name
endfunction

function Probe_Start takes nothing returns nothing
    local group g = CreateGroup()
    local unit u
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
    set cet_src = CreateUnit(Player(0), 'hfoo', -4000.0, -3700.0, 90.0)
    call PauseUnit(cet_src, true)
    call CET_Tgt(0, 1, "enemy", -3500.0)
    call CET_Tgt(1, 0, "own", -2500.0)
    call CET_Tgt(2, 1, "attacked", -1500.0)
    call TimerStart(CreateTimer(), 1.0, false, function CET_Banish)
endfunction
