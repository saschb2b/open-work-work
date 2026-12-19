// SCENE for input-probe.py on lightning-bolts.w3x of lightning-bolts.py (#3165): the bolts of spells, on black ground.
// The caster stands at -300, the target at 300 and looks at it; a third unit at 600 for what jumps on.
//   s1 Chain Lightning   s2 Healing Wave      s3 Mana Burn        s4 Finger of Death    s5 Forked Lightning
//   s6 Life Drain        s7 Siphon Mana       s8 Spirit Link      s9 Aerial Shackles    s10 a Chimaera on a Farm
//   s11 Mana Flare       s12 AddLightning beside AddLightningEx at height 0, 100 and 200 on the spot of s1's units
//   s21 to s31 the same spells from straight above
// The rows give the second of each EFFECT event and of each change of life and mana (HIT name life mana). A bolt along
// y = 500 marks the EFFECT in a recording for a tenth of a second.
//
// globals
//     lightning array ls_bolts
//     unit array ls_units
//     real array ls_life
//     real array ls_mana
//     trigger ls_effect = null
//     lightning ls_marker = null
// endglobals
function LS_MarkerOff takes nothing returns nothing
    call DestroyLightning(ls_marker)
    call DestroyTimer(GetExpiredTimer())
endfunction

function LS_Effect takes nothing returns nothing
    call IP_Row("EFFECT " + IP_Name(GetTriggerUnit()))
    set ls_marker = AddLightning("CLPB", false, -300.0, 500.0, 300.0, 500.0)
    call TimerStart(CreateTimer(), 0.1, false, function LS_MarkerOff)
endfunction

function LS_Watch takes nothing returns nothing
    local integer n = 0
    local real life
    local real mana
    loop
        exitwhen n == 4
        set life = GetUnitState(ls_units[n], UNIT_STATE_LIFE)
        set mana = GetUnitState(ls_units[n], UNIT_STATE_MANA)
        if RAbsBJ(life - ls_life[n]) > 2.0 or RAbsBJ(mana - ls_mana[n]) > 2.0 then
            call IP_Row("HIT " + IP_Name(ls_units[n]) + " " + R2S(life - ls_life[n]) + " " + R2S(mana - ls_mana[n]))
        endif
        set ls_life[n] = life
        set ls_mana[n] = mana
        set n = n + 1
    endloop
endfunction

function LS_Clear takes nothing returns nothing
    local integer n = 0
    loop
        exitwhen n == 4
        call DestroyLightning(ls_bolts[n])
        set ls_units[n] = null
        set n = n + 1
    endloop
endfunction

function LS_Cast takes integer who, integer spell, string order, player foe, integer whom, real near returns unit
    local unit u = IP_Make(Player(0), who, -near, 0.0, "caster")
    local unit t = IP_Make(foe, whom, near, 0.0, "target")
    local unit next = IP_Make(foe, whom, near + 300.0, 0.0, "next")
    local unit last = IP_Make(foe, whom, near + 300.0, 300.0, "last")
    call SetUnitFacing(u, 0.0)
    call SetUnitFacing(t, 180.0)
    call SetUnitFacing(next, 180.0)
    call SetHeroLevel(u, 10, false)
    call UnitAddAbility(u, spell)
    call SelectHeroSkill(u, spell)
    call SetUnitState(u, UNIT_STATE_MANA, 500.0)
    call SetUnitState(t, UNIT_STATE_LIFE, GetUnitState(t, UNIT_STATE_LIFE) * 0.7)
    call SetUnitState(next, UNIT_STATE_LIFE, GetUnitState(next, UNIT_STATE_LIFE) * 0.7)
    call SetUnitState(last, UNIT_STATE_LIFE, GetUnitState(last, UNIT_STATE_LIFE) * 0.7)
    call SetUnitState(t, UNIT_STATE_MANA, 200.0)
    set ls_units[0] = u
    set ls_units[1] = t
    set ls_units[2] = next
    set ls_units[3] = last
    if foe != Player(0) then
        call PauseUnit(t, true)
        call PauseUnit(next, true)
        call PauseUnit(last, true)
    endif
    call TriggerSleepAction(1.0)
    call IP_Row("CAST " + order)
    if order == "manaflareon" then
        call PauseUnit(t, false)
        call UnitAddAbility(t, 'AHwe')
        call SelectHeroSkill(t, 'AHwe')
        call IssueImmediateOrder(u, order)
        call TriggerSleepAction(1.0)
        call IP_Row("FLARE")
        call IssueImmediateOrder(t, "waterelemental")
    else
        call IssueTargetOrder(u, order, t)
    endif
    if order == "drain" or order == "magicleash" then
        call TriggerSleepAction(2.5)
        call IP_Row("STOP")
        call IssueImmediateOrder(u, "stop")
    endif
    return u
endfunction

function LS_Heights takes nothing returns nothing
    local integer n = 0
    loop
        exitwhen n == 3
        set ls_bolts[n] = AddLightningEx("CLPB", false, -300.0, 100.0 * n, 100.0 * n, 300.0, 100.0 * n, 100.0 * n)
        set n = n + 1
    endloop
    set ls_bolts[3] = AddLightning("AFOD", false, -300.0, 0.0, 300.0, 0.0)
    call IP_Make(Player(0), 'hfoo', -300.0, 0.0, "from")
    call IP_Make(Player(0), 'hfoo', 300.0, 0.0, "to")
endfunction

function Scene_Stage takes nothing returns nothing
    local player foe = Player(PLAYER_NEUTRAL_AGGRESSIVE)
    local integer s = ip_stage
    call LS_Clear()
    call SetCameraField(CAMERA_FIELD_ANGLE_OF_ATTACK, 340.0, 0.0)
    if s > 20 then
        set s = s - 20
        call SetCameraField(CAMERA_FIELD_ANGLE_OF_ATTACK, 270.0, 0.0)
    endif
    call SetCameraField(CAMERA_FIELD_TARGET_DISTANCE, 1400.0, 0.0)
    call SetCameraPosition(0.0, 0.0)
    if s == 1 then
        call LS_Cast('Ofar', 'AOcl', "chainlightning", foe, 'hkni', 300.0)
    elseif s == 2 then
        call LS_Cast('Oshd', 'AOhw', "healingwave", Player(0), 'hkni', 300.0)
    elseif s == 3 then
        call LS_Cast('Edem', 'AEmb', "manaburn", foe, 'Hamg', 140.0)
    elseif s == 4 then
        call LS_Cast('Npbm', 'ANfd', "fingerofdeath", foe, 'hkni', 300.0)
    elseif s == 5 then
        call LS_Cast('Nngs', 'ANfl', "forkedlightning", foe, 'hkni', 300.0)
    elseif s == 6 then
        call LS_Cast('Nbrn', 'ANdr', "drain", foe, 'hkni', 220.0)
    elseif s == 7 then
        call LS_Cast('Hblm', 'AHdr', "drain", foe, 'Hamg', 220.0)
    elseif s == 8 then
        call LS_Cast('ospw', 'Aspl', "spiritlink", Player(0), 'hkni', 300.0)
    elseif s == 9 then
        call LS_Cast('hdhw', 'Amls', "magicleash", foe, 'hgry', 220.0)
    elseif s == 10 then
        call SetPlayerTechResearched(Player(0), 'Recb', 1)
        call LS_Cast('echm', 'Alit', "attack", foe, 'hhou', 200.0)
    elseif s == 11 then
        call LS_Cast('efdr', 'Amfl', "manaflareon", foe, 'Hamg', 200.0)
    else
        call LS_Heights()
    endif
endfunction

function Probe_Start takes nothing returns nothing
    call IP_Clean()
    set ls_effect = CreateTrigger()
    call TriggerRegisterPlayerUnitEvent(ls_effect, Player(0), EVENT_PLAYER_UNIT_SPELL_EFFECT, null)
    call TriggerAddAction(ls_effect, function LS_Effect)
    call TimerStart(CreateTimer(), 0.01, true, function LS_Watch)
    call SuspendTimeOfDay(true)
    call SetTimeOfDay(12.0)
    call FogEnable(false)
    call FogMaskEnable(false)
    call IP_Begin(300.0)
endfunction
