// PROBE (issue #3074): UnitSuspendDecay, the decay event and what raises a corpse of CreateCorpse, in 1.29.2. Play it
// with the decay constants of create-corpse-misc.txt (flesh 4, bones 10, buildings 7, Heroes 6 s).
//   death, decay, revivable, summon   the events of Player 0's units, with the time since the start
//   gone   when the handle was removed (polled every 0.1 s);  life   when a dead one lives again
// Corpses of CreateCorpse at 0 s: a suspended at 0.5 and resumed at 1.5 (both flesh); b resumed at 8, never suspended;
// c resumed at 1, never suspended; d resumed at 0 in the same script, never suspended; o its control, left alone.
// Units killed at 0 s: e a Demolisher and f a Farm, suspended at 5 and resumed at 20; g a Paladin, suspended at 5 and
// resumed at 20; h a Paladin left alone; i a Footman suspended at 5 (flesh) and resumed at 20.
// Raisers: j a Necromancer ordered to raise the corpse of CreateCorpse in the same script, k one beside a suspended
// corpse at 10 s; l a Paladin that resurrects a suspended Footman's corpse at 10 s, which is killed again at 15;
// m ReviveHero on a Paladin's corpse. n is a Graveyard, whose own corpses decay too.
// Run: tools/oww.py parity suspend-decay --ensure --timeout 120 --import war3mapMisc.txt=tools/parity/probes/create-corpse-misc.txt
// globals
//     unit array sde_unit
//     string array sde_name
//     boolean array sde_dead
//     integer sde_n = 0
//     timer sde_clock = null
//     unit sde_a = null
//     unit sde_b = null
//     unit sde_c = null
//     unit sde_e = null
//     unit sde_f = null
//     unit sde_g = null
//     unit sde_i = null
//     unit sde_k = null
//     unit sde_l = null
//     unit sde_kn = null
//     unit sde_lp = null
//     real sde_x = -4400.0
//     real sde_y = -2500.0
// endglobals

function SDE_Log takes string s returns nothing
    call Preload("PROBE t=" + R2SW(TimerGetElapsed(sde_clock), 1, 1) + " " + s)
endfunction

function SDE_Name takes unit u returns string
    local integer i = 0
    loop
        exitwhen i >= sde_n
        if sde_unit[i] == u then
            return sde_name[i]
        endif
        set i = i + 1
    endloop
    return "? " + UnitId2String(GetUnitTypeId(u))
endfunction

function SDE_Add takes unit u, string name returns unit
    set sde_unit[sde_n] = u
    set sde_name[sde_n] = name
    set sde_dead[sde_n] = true
    set sde_n = sde_n + 1
    return u
endfunction

function SDE_Corpse takes integer id, string name, real x, real y returns unit
    return SDE_Add(CreateCorpse(Player(0), id, sde_x + x, sde_y + y, 270.0), name)
endfunction

function SDE_Killed takes integer id, string name, real x, real y returns unit
    local unit u = SDE_Add(CreateUnit(Player(0), id, sde_x + x, sde_y + y, 270.0), name)
    call KillUnit(u)
    return u
endfunction

function SDE_Bool takes boolean b returns string
    if b then
        return "true"
    endif
    return "false"
endfunction

function SDE_Death takes nothing returns nothing
    call SDE_Log("death " + SDE_Name(GetTriggerUnit()))
endfunction

function SDE_Decay takes nothing returns nothing
    call SDE_Log("decay " + SDE_Name(GetTriggerUnit()))
endfunction

function SDE_Revivable takes nothing returns nothing
    call SDE_Log("revivable " + SDE_Name(GetTriggerUnit()))
endfunction

function SDE_Summon takes nothing returns nothing
    call SDE_Log("summon " + UnitId2String(GetUnitTypeId(GetSummonedUnit())) + " by " + SDE_Name(GetTriggerUnit()))
    call RemoveUnit(GetSummonedUnit())
endfunction

function SDE_Event takes playerunitevent e, code c returns nothing
    local trigger t = CreateTrigger()
    call TriggerRegisterPlayerUnitEvent(t, Player(0), e, null)
    call TriggerAddAction(t, c)
endfunction

function SDE_Poll takes nothing returns nothing
    local integer i = 0
    local boolean dead
    loop
        exitwhen i >= sde_n
        if sde_unit[i] != null then
            if GetUnitTypeId(sde_unit[i]) == 0 then
                call SDE_Log("gone " + sde_name[i])
                set sde_unit[i] = null
            else
                set dead = GetUnitState(sde_unit[i], UNIT_STATE_LIFE) <= 0.0
                if sde_dead[i] and not dead then
                    call SDE_Log("life " + sde_name[i] + " " + R2SW(GetUnitState(sde_unit[i], UNIT_STATE_LIFE), 1, 1) + " food=" + I2S(GetPlayerState(Player(0), PLAYER_STATE_RESOURCE_FOOD_USED)))
                endif
                set sde_dead[i] = dead
            endif
        endif
        set i = i + 1
    endloop
endfunction

function SDE_At05 takes nothing returns nothing
    call UnitSuspendDecay(sde_a, true)
endfunction

function SDE_At1 takes nothing returns nothing
    call UnitSuspendDecay(sde_c, false)
endfunction

function SDE_At15 takes nothing returns nothing
    call UnitSuspendDecay(sde_a, false)
endfunction

function SDE_At5 takes nothing returns nothing
    call UnitSuspendDecay(sde_e, true)
    call UnitSuspendDecay(sde_f, true)
    call UnitSuspendDecay(sde_g, true)
    call UnitSuspendDecay(sde_i, true)
endfunction

function SDE_At8 takes nothing returns nothing
    call UnitSuspendDecay(sde_b, false)
endfunction

function SDE_At10 takes nothing returns nothing
    call SDE_Log("raise suspended " + SDE_Bool(IssueImmediateOrder(sde_kn, "raisedead")))
    call SDE_Log("resurrect suspended " + SDE_Bool(IssueImmediateOrder(sde_lp, "resurrection")))
endfunction

function SDE_At15s takes nothing returns nothing
    call KillUnit(sde_l)
endfunction

function SDE_At20 takes nothing returns nothing
    call SDE_Log("resume")
    call UnitSuspendDecay(sde_e, false)
    call UnitSuspendDecay(sde_f, false)
    call UnitSuspendDecay(sde_g, false)
    call UnitSuspendDecay(sde_i, false)
endfunction

function SDE_End takes nothing returns nothing
    local integer i = 0
    loop
        exitwhen i >= sde_n
        if sde_unit[i] != null then
            call SDE_Log("left " + sde_name[i])
        endif
        set i = i + 1
    endloop
    call Preload("PROBE done S end")
    call PreloadGenEnd("suspend-decay.txt")
endfunction

function SDE_Necro takes string name, real x, real y returns unit
    local unit u = SDE_Add(CreateUnit(Player(0), 'unec', sde_x + x, sde_y + y, 270.0), name)
    call IssueImmediateOrder(u, "raisedeadoff")
    call SetUnitState(u, UNIT_STATE_MANA, 200.0)
    return u
endfunction

function SDE_Begin takes nothing returns nothing
    local unit u
    call TimerStart(sde_clock, 1000.0, false, null)
    call TimerStart(CreateTimer(), 0.1, true, function SDE_Poll)
    set sde_a = SDE_Corpse('hfoo', "a", 0.0, 0.0)
    set sde_b = SDE_Corpse('hfoo', "b", 150.0, 0.0)
    set sde_c = SDE_Corpse('hfoo', "c", 300.0, 0.0)
    call UnitSuspendDecay(SDE_Corpse('hfoo', "d", 450.0, 0.0), false)
    call SDE_Corpse('hfoo', "o", 600.0, 0.0)
    set sde_e = SDE_Killed('ocat', "e", 0.0, -300.0)
    set sde_f = SDE_Killed('hhou', "f", 300.0, -300.0)
    set sde_g = SDE_Killed('Hpal', "g", 600.0, -300.0)
    call SDE_Killed('Hpal', "h", 750.0, -300.0)
    set sde_i = SDE_Killed('hfoo', "i", 900.0, -300.0)
    set u = SDE_Necro("j", 2800.0, 0.0)
    call SDE_Corpse('hkni', "jc", 2900.0, 0.0)
    call SDE_Log("raise at once " + SDE_Bool(IssueImmediateOrder(u, "raisedead")))
    set sde_kn = SDE_Necro("k", 2800.0, -1600.0)
    set sde_k = SDE_Corpse('hkni', "kc", 2900.0, -1600.0)
    call UnitSuspendDecay(sde_k, true)
    set sde_lp = SDE_Add(CreateUnit(Player(0), 'Hpal', 5000.0, -2500.0, 270.0), "l")
    call SetHeroLevel(sde_lp, 6, false)
    call SelectHeroSkill(sde_lp, 'AHre')
    call SetUnitState(sde_lp, UNIT_STATE_MANA, 1000.0)
    set sde_l = SDE_Add(CreateCorpse(Player(0), 'hfoo', 5100.0, -2500.0, 270.0), "lc")
    call UnitSuspendDecay(sde_l, true)
    set u = SDE_Corpse('Hpal', "m", 1200.0, -300.0)
    call SDE_Log("revive corpse " + SDE_Bool(ReviveHero(u, sde_x + 1200.0, sde_y - 300.0, false)) + " level " + I2S(GetHeroLevel(u)))
    call SDE_Add(CreateUnit(Player(0), 'ugrv', sde_x + 1600.0, sde_y - 900.0, 270.0), "n")
    call TimerStart(CreateTimer(), 0.5, false, function SDE_At05)
    call TimerStart(CreateTimer(), 1.0, false, function SDE_At1)
    call TimerStart(CreateTimer(), 1.5, false, function SDE_At15)
    call TimerStart(CreateTimer(), 5.0, false, function SDE_At5)
    call TimerStart(CreateTimer(), 8.0, false, function SDE_At8)
    call TimerStart(CreateTimer(), 10.0, false, function SDE_At10)
    call TimerStart(CreateTimer(), 15.0, false, function SDE_At15s)
    call TimerStart(CreateTimer(), 20.0, false, function SDE_At20)
    call TimerStart(CreateTimer(), 42.0, false, function SDE_End)
    set u = null
endfunction

function SDE_RemoveOne takes nothing returns nothing
    call RemoveUnit(GetEnumUnit())
endfunction

function Probe_Start takes nothing returns nothing
    local group g = CreateGroup()
    call PreloadGenClear()
    call PreloadGenStart()
    set sde_clock = CreateTimer()
    call GroupEnumUnitsInRect(g, GetWorldBounds(), null)
    call ForGroup(g, function SDE_RemoveOne)
    call DestroyGroup(g)
    call SDE_Event(EVENT_PLAYER_UNIT_DEATH, function SDE_Death)
    call SDE_Event(EVENT_PLAYER_UNIT_DECAY, function SDE_Decay)
    call SDE_Event(EVENT_PLAYER_HERO_REVIVABLE, function SDE_Revivable)
    call SDE_Event(EVENT_PLAYER_UNIT_SUMMON, function SDE_Summon)
    call SetPlayerState(Player(0), PLAYER_STATE_RESOURCE_FOOD_CAP, 90)
    call TimerStart(CreateTimer(), 1.0, false, function SDE_Begin)
endfunction
