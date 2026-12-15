// globals
//     integer cd_n = 0
//     unit array cd_u
//     unit cd_c
// endglobals

function CD_Effect takes nothing returns nothing
    call Preload("PROBE effect=" + I2S(cd_n))
endfunction

function CD_Damage takes nothing returns nothing
    call Preload("PROBE damage=" + I2S(cd_n) + " target=" + I2S(GetUnitTypeId(GetTriggerUnit())))
endfunction

function CD_Tick takes nothing returns nothing
    set cd_n = cd_n + 1
    if cd_n == 10 then
        call IssueTargetOrder(cd_c, "chainlightning", cd_u[0])
    endif
    if cd_n == 130 then
        call Preload("PROBE done S end")
        call PreloadGenEnd("chain-delay.txt")
        call DestroyTimer(GetExpiredTimer())
    endif
endfunction

function Probe_Start takes nothing returns nothing
    local trigger t = CreateTrigger()
    local trigger d = CreateTrigger()
    local integer i = 0
    call PreloadGenClear()
    call PreloadGenStart()
    call FogEnable(false)
    call FogMaskEnable(false)
    set cd_c = CreateUnit(Player(0), 'Ofar', -2400., -2400., 0.)
    call UnitRemoveAbility(cd_c, 'Aatk')
    call SelectHeroSkill(cd_c, 'AOcl')
    call SetUnitState(cd_c, UNIT_STATE_MANA, 500.)
    call SetUnitAcquireRange(cd_c, 0.)
    set cd_u[0] = CreateUnit(Player(PLAYER_NEUTRAL_AGGRESSIVE), 'hfoo', -2200., -2400., 0.)
    set cd_u[1] = CreateUnit(Player(PLAYER_NEUTRAL_AGGRESSIVE), 'Hamg', -2200., -2270., 0.)
    set cd_u[2] = CreateUnit(Player(PLAYER_NEUTRAL_AGGRESSIVE), 'hgry', -2070., -2470., 0.)
    loop
        exitwhen i == 3
        call UnitRemoveAbility(cd_u[i], 'Aatk')
        call IssueImmediateOrder(cd_u[i], "holdposition")
        call TriggerRegisterUnitEvent(d, cd_u[i], EVENT_UNIT_DAMAGED)
        set i = i + 1
    endloop
    call TriggerAddAction(d, function CD_Damage)
    call TriggerRegisterPlayerUnitEvent(t, Player(0), EVENT_PLAYER_UNIT_SPELL_EFFECT, null)
    call TriggerAddAction(t, function CD_Effect)
    call TimerStart(CreateTimer(), 0.01, true, function CD_Tick)
endfunction
