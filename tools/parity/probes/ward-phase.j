// globals
//     integer wp_t = 0
//     unit array wp_d
//     unit array wp_f
// endglobals

function WP_Event takes nothing returns nothing
    call Preload("PROBE effect=" + I2S(wp_t) + " x=" + I2S(R2I(GetUnitX(GetTriggerUnit()))))
endfunction

function WP_Tick takes nothing returns nothing
    local integer i = 0
    local unit f
    local unit d
    set wp_t = wp_t + 1
    loop
        exitwhen i == 4
        set f = wp_f[i]
        set d = wp_d[i]
        if wp_t == 40 + i then
            call IssuePointOrder(d, "healingward", GetUnitX(d), GetUnitY(d) + 200.)
        endif
        if wp_t >= 70 and wp_t <= 90 then
            call Preload("PROBE t=" + I2S(wp_t) + " i=" + I2S(i) + " life=" + R2SW(GetWidgetLife(f),1,3) + " buff=" + I2S(GetUnitAbilityLevel(f,'Boar')))
        endif
        set i = i + 1
    endloop
    if wp_t == 90 then
        call DestroyTimer(GetExpiredTimer())
        call Preload("PROBE done S end")
        call PreloadGenEnd("ward-phase.txt")
    endif
endfunction

function Probe_Start takes nothing returns nothing
    local integer i = 0
    local trigger t = CreateTrigger()
    call PreloadGenClear()
    call PreloadGenStart()
    call SetPlayerTechResearched(Player(0), 'Rowd', 2)
    call TriggerRegisterPlayerUnitEvent(t, Player(0), EVENT_PLAYER_UNIT_SPELL_EFFECT, null)
    call TriggerAddAction(t, function WP_Event)
    loop
        exitwhen i == 4
        set wp_d[i] = CreateUnit(Player(0), 'odoc', -2400. + i * 1200., -2400., 90.)
        call SetUnitState(wp_d[i], UNIT_STATE_MANA, 300.)
        set wp_f[i] = CreateUnit(Player(0), 'hfoo', -2400. + i * 1200., -2050., 90.)
        call SetWidgetLife(wp_f[i], 100.)
        set i = i + 1
    endloop
    call TimerStart(CreateTimer(), 0.025, true, function WP_Tick)
endfunction
