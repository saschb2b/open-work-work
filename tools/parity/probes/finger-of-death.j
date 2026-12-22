// PROBE (#3177, #3178): Finger of Death's order, the moment and size of its damage, and who goes for the caster of an area
// spell that lays a buff alone.
// Finger rows: the target, each order tried with its answer, then the events with the seconds since the order: H channel,
// C cast, E effect, F finish, N endcast, D and an amount for damage.
// Area rows: the spell, then for the unit under it and its friend 200 away the steps toward the caster after 3 s, and the
// damage events. The two acquire nothing beyond 100 by themselves.
// Run: tools/oww.py parity finger-of-death --ensure --timeout 200
//
// globals
//     timer fgd_clock = null
//     unit array fgd_u
//     unit array fgd_t
//     unit array fgd_f
//     string array fgd_name
//     string array fgd_log
//     integer fgd_n = 0
//     integer fgd_fingers = 0
// endglobals

function FGD_Clear takes nothing returns nothing
    call RemoveUnit(GetEnumUnit())
endfunction

function FGD_B takes boolean b returns string
    if b then
        return "true"
    endif
    return "false"
endfunction

function FGD_End takes nothing returns nothing
    call Preload("PROBE done S end")
    call PreloadGenEnd("finger-of-death.txt")
endfunction

function FGD_Log takes integer i, string what returns nothing
    if i > 0 then
        set fgd_log[i] = fgd_log[i] + " " + R2SW(TimerGetElapsed(fgd_clock), 1, 2) + what
    endif
endfunction

function FGD_H takes nothing returns nothing
    call FGD_Log(GetUnitUserData(GetTriggerUnit()), "H")
endfunction
function FGD_C takes nothing returns nothing
    call FGD_Log(GetUnitUserData(GetTriggerUnit()), "C")
endfunction
function FGD_E takes nothing returns nothing
    call FGD_Log(GetUnitUserData(GetTriggerUnit()), "E")
endfunction
function FGD_F takes nothing returns nothing
    call FGD_Log(GetUnitUserData(GetTriggerUnit()), "F")
endfunction
function FGD_N takes nothing returns nothing
    call FGD_Log(GetUnitUserData(GetTriggerUnit()), "N")
endfunction
function FGD_D takes nothing returns nothing
    call FGD_Log(GetUnitUserData(GetTriggerUnit()), "D" + R2SW(GetEventDamage(), 1, 0))
endfunction

function FGD_Hear takes playerunitevent what, code run returns nothing
    local trigger t = CreateTrigger()
    call TriggerRegisterPlayerUnitEvent(t, Player(1), what, null)
    call TriggerAddAction(t, run)
endfunction

function FGD_Pair takes string name, integer caster, integer abil, integer target, integer owner, real far returns nothing
    local trigger t = CreateTrigger()
    local real x
    local real y
    set fgd_n = fgd_n + 1
    set x = GetStartLocationX(0) - 1500.0 + 900.0 * ModuloInteger(fgd_n, 4)
    set y = GetStartLocationY(0) - 200.0 - 700.0 * (fgd_n / 4)
    set fgd_u[fgd_n] = CreateUnit(Player(1), caster, x, y, 0.0)
    call UnitRemoveAbility(fgd_u[fgd_n], 'Aatk')
    call UnitAddAbility(fgd_u[fgd_n], abil)
    if IsUnitType(fgd_u[fgd_n], UNIT_TYPE_HERO) then
        call SetHeroLevel(fgd_u[fgd_n], 6, false)
        call SelectHeroSkill(fgd_u[fgd_n], abil)
    else
        call BlzSetUnitMaxMana(fgd_u[fgd_n], 1000)
    endif
    call SetUnitState(fgd_u[fgd_n], UNIT_STATE_MANA, 1000.0)
    set fgd_t[fgd_n] = CreateUnit(Player(owner), target, x + far, y, 180.0)
    call SetUnitAcquireRange(fgd_t[fgd_n], 100.0)
    call SetUnitUserData(fgd_u[fgd_n], fgd_n)
    call SetUnitUserData(fgd_t[fgd_n], fgd_n)
    call TriggerRegisterUnitEvent(t, fgd_t[fgd_n], EVENT_UNIT_DAMAGED)
    call TriggerAddAction(t, function FGD_D)
    set fgd_name[fgd_n] = name
endfunction

function FGD_Area takes string name, integer caster, integer abil, integer owner returns nothing
    call FGD_Pair(name, caster, abil, 'hfoo', owner, 450.0)
    set fgd_f[fgd_n] = CreateUnit(Player(owner), 'hfoo', GetUnitX(fgd_t[fgd_n]) + 200.0, GetUnitY(fgd_t[fgd_n]), 180.0)
    call SetUnitAcquireRange(fgd_f[fgd_n], 100.0)
endfunction

function FGD_Rows takes nothing returns nothing
    local integer i = 1
    local string s
    loop
        exitwhen i > fgd_n
        set s = "PROBE " + fgd_name[i]
        if i > fgd_fingers then
            set s = s + " steps " + I2S(10 * R2I((GetUnitX(fgd_u[i]) + 450.0 - GetUnitX(fgd_t[i])) / 10.0)) + " " + I2S(10 * R2I((GetUnitX(fgd_u[i]) + 650.0 - GetUnitX(fgd_f[i])) / 10.0))
            set s = s + " orders " + I2S(GetUnitCurrentOrder(fgd_t[i])) + " " + I2S(GetUnitCurrentOrder(fgd_f[i]))
        else
            set s = s + " life " + R2SW(GetWidgetLife(fgd_t[i]), 1, 0)
        endif
        call Preload(s + " |" + fgd_log[i])
        set i = i + 1
    endloop
    call FGD_End()
endfunction

function FGD_Go takes nothing returns nothing
    local integer i = 1
    call TimerStart(fgd_clock, 100.0, false, null)
    loop
        exitwhen i > fgd_fingers
        set fgd_log[i] = " fingerofdeath " + FGD_B(IssueTargetOrder(fgd_u[i], "fingerofdeath", fgd_t[i]))
        set fgd_log[i] = fgd_log[i] + " by id " + FGD_B(IssueTargetOrderById(fgd_u[i], 852230, fgd_t[i])) + " order " + I2S(GetUnitCurrentOrder(fgd_u[i]))
        set i = i + 1
    endloop
    loop
        exitwhen i > fgd_n
        if fgd_name[i] == "howl" or fgd_name[i] == "howl of a hero" or fgd_name[i] == "howl at allies" then
            set fgd_log[i] = " " + FGD_B(IssueImmediateOrder(fgd_u[i], "howlofterror"))
        elseif fgd_name[i] == "earthquake" then
            set fgd_log[i] = " " + FGD_B(IssuePointOrder(fgd_u[i], "earthquake", GetUnitX(fgd_t[i]), GetUnitY(fgd_t[i])))
        elseif fgd_name[i] == "silence" then
            set fgd_log[i] = " " + FGD_B(IssuePointOrder(fgd_u[i], "silence", GetUnitX(fgd_t[i]), GetUnitY(fgd_t[i])))
        elseif fgd_name[i] == "dispel" then
            set fgd_log[i] = " " + FGD_B(IssuePointOrder(fgd_u[i], "dispel", GetUnitX(fgd_t[i]), GetUnitY(fgd_t[i])))
        elseif fgd_name[i] == "roar" then
            set fgd_log[i] = " " + FGD_B(IssueImmediateOrder(fgd_u[i], "roar"))
        endif
        set i = i + 1
    endloop
    call TimerStart(CreateTimer(), 3.0, false, function FGD_Rows)
endfunction

function FGD_Run takes nothing returns nothing
    set fgd_clock = CreateTimer()
    call FGD_Hear(EVENT_PLAYER_UNIT_SPELL_CHANNEL, function FGD_H)
    call FGD_Hear(EVENT_PLAYER_UNIT_SPELL_CAST, function FGD_C)
    call FGD_Hear(EVENT_PLAYER_UNIT_SPELL_EFFECT, function FGD_E)
    call FGD_Hear(EVENT_PLAYER_UNIT_SPELL_FINISH, function FGD_F)
    call FGD_Hear(EVENT_PLAYER_UNIT_SPELL_ENDCAST, function FGD_N)
    call FGD_Pair("finger at a footman", 'hsor', 'ANfd', 'hfoo', 0, 450.0)
    call FGD_Pair("finger at a knight 200 away", 'hsor', 'ACfd', 'hkni', 0, 200.0)
    call FGD_Pair("finger at a knight 700 away", 'hsor', 'ACfd', 'hkni', 0, 700.0)
    call FGD_Pair("finger at a hero", 'hsor', 'ACfd', 'Hpal', 0, 450.0)
    call FGD_Pair("finger at a tauren", 'hsor', 'Afod', 'otau', 0, 450.0)
    set fgd_fingers = fgd_n
    call FGD_Area("howl", 'hsor', 'Acht', 0)
    call FGD_Area("howl of a hero", 'Nplh', 'ANht', 0)
    call FGD_Area("earthquake", 'Ofar', 'AOeq', 0)
    call FGD_Area("silence", 'hsor', 'ACsi', 0)
    call FGD_Area("dispel", 'hsor', 'Adsm', 0)
    call FGD_Area("roar", 'hsor', 'ACro', 0)
    call TimerStart(CreateTimer(), 0.5, false, function FGD_Go)
endfunction

function Probe_Start takes nothing returns nothing
    local group g = CreateGroup()
    local trigger t = CreateTrigger()
    call GroupEnumUnitsInRect(g, bj_mapInitialPlayableArea, null)
    call ForGroup(g, function FGD_Clear)
    call DestroyGroup(g)
    call PreloadGenClear()
    call PreloadGenStart()
    call TriggerRegisterTimerEvent(t, 0.5, false)
    call TriggerAddAction(t, function FGD_Run)
endfunction
