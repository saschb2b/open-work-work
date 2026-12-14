// Melee reach: how far apart a melee attacker and its target stand when a swing starts and when its hit lands, in
// 1.29.2, for Footman Frenzy's melee units (Footman 31, Grunt 32, Knight 32 with RngBuff 300, Tauren 48, Abomination
// 48 with range 128, Tauren Chieftain 32 with range 128, Paladin 32) against a Peasant (16), a Footman (31) and a
// Tauren (48). Each case creates the target (Player 1) at (-2500, -2880) and the attacker (Player 0) 400 west of it
// and orders the attack. A "still" case keeps the target paused and ends 0.1 s after the first hit. A "flee" case
// unpauses the target at the first swing start, sets its move speed and orders it 3000 east, then logs every 0.05 s
// for 4 s. Lines: "S <case> <centre distance> <target facing>" at a swing start (EVENT_UNIT_ATTACKED),
// "H <case> <distance>" at a hit (EVENT_UNIT_DAMAGED), "T <case> <ticks left> <distance> <attacker order> <target x>
// <target facing>" in a flee case. Life is topped up, nobody dies.
// `python3 tools/oww.py parity tools/parity/probes/melee-reach.j --record`. See docs/games/warcraft-3/attack-reach.md.
// globals
// unit reach_att = null
// unit reach_tgt = null
// integer reach_case = -1
// integer reach_tick = 0
// integer reach_end = 0
// integer reach_limit = 0
// boolean reach_fled = false
// integer array reach_akind
// integer array reach_tkind
// real array reach_speed
// integer reach_cases = 0
// trigger reach_s = null
// trigger reach_h = null
// endglobals

function Reach_Dist takes nothing returns real
    local real dx = GetUnitX(reach_tgt) - GetUnitX(reach_att)
    local real dy = GetUnitY(reach_tgt) - GetUnitY(reach_att)
    return SquareRoot(dx * dx + dy * dy)
endfunction

function Reach_Add takes integer a, integer t, real speed returns nothing
    set reach_akind[reach_cases] = a
    set reach_tkind[reach_cases] = t
    set reach_speed[reach_cases] = speed
    set reach_cases = reach_cases + 1
endfunction

function Reach_Swing takes nothing returns nothing
    if GetAttacker() != reach_att or reach_att == null then
        return
    endif
    call Preload("PROBE S " + I2S(reach_case) + " " + R2S(Reach_Dist()) + " " + I2S(R2I(GetUnitFacing(reach_tgt))))
    if reach_speed[reach_case] > 0. and not reach_fled then
        set reach_fled = true
        set reach_end = reach_tick + 80
        call PauseUnit(reach_tgt, false)
        call SetUnitMoveSpeed(reach_tgt, reach_speed[reach_case])
        call IssuePointOrder(reach_tgt, "move", GetUnitX(reach_tgt) + 3000., GetUnitY(reach_tgt))
    endif
endfunction

function Reach_Hit takes nothing returns nothing
    if GetEventDamageSource() != reach_att or reach_att == null then
        return
    endif
    call Preload("PROBE H " + I2S(reach_case) + " " + R2S(Reach_Dist()))
    if reach_speed[reach_case] <= 0. and reach_end == 0 then
        set reach_end = reach_tick + 2
    endif
endfunction

function Reach_Next takes nothing returns nothing
    if reach_att != null then
        call RemoveUnit(reach_att)
        call RemoveUnit(reach_tgt)
        set reach_att = null
    endif
    set reach_case = reach_case + 1
    if reach_case == reach_cases then
        call Preload("PROBE done S end")
        call PreloadGenEnd("melee-reach.txt")
    endif
    if reach_case >= reach_cases then
        set reach_case = reach_cases
        return
    endif
    set reach_fled = false
    set reach_end = 0
    set reach_limit = reach_tick + 200
    set reach_tgt = CreateUnit(Player(1), reach_tkind[reach_case], -2500., -2880., 180.)
    call PauseUnit(reach_tgt, true)
    set reach_att = CreateUnit(Player(0), reach_akind[reach_case], -2900., -2880., 0.)
    call TriggerRegisterUnitEvent(reach_s, reach_tgt, EVENT_UNIT_ATTACKED)
    call TriggerRegisterUnitEvent(reach_h, reach_tgt, EVENT_UNIT_DAMAGED)
    call IssueTargetOrder(reach_att, "attack", reach_tgt)
endfunction

function Reach_Tick takes nothing returns nothing
    set reach_tick = reach_tick + 1
    if reach_att != null then
        call SetWidgetLife(reach_tgt, 5000.)
        call SetWidgetLife(reach_att, 5000.)
        if reach_fled then
            call Preload("PROBE T " + I2S(reach_case) + " " + I2S(reach_end - reach_tick) + " " + R2S(Reach_Dist()) + " " + I2S(GetUnitCurrentOrder(reach_att)) + " " + I2S(R2I(GetUnitX(reach_tgt))) + " " + I2S(R2I(GetUnitFacing(reach_tgt))))
        endif
    endif
    if reach_att == null or (reach_end > 0 and reach_tick >= reach_end) or reach_tick >= reach_limit then
        call Reach_Next()
    endif
endfunction

function Probe_Start takes nothing returns nothing
    local trigger s = CreateTrigger()
    local trigger h = CreateTrigger()
    local trigger t = CreateTrigger()
    call PreloadGenClear()
    call PreloadGenStart()
    call Reach_Add('hfoo', 'hpea', 0.)
    call Reach_Add('hfoo', 'hfoo', 0.)
    call Reach_Add('hfoo', 'otau', 0.)
    call Reach_Add('ogru', 'hpea', 0.)
    call Reach_Add('ogru', 'otau', 0.)
    call Reach_Add('hkni', 'hpea', 0.)
    call Reach_Add('hkni', 'otau', 0.)
    call Reach_Add('otau', 'hpea', 0.)
    call Reach_Add('otau', 'hfoo', 0.)
    call Reach_Add('otau', 'otau', 0.)
    call Reach_Add('uabo', 'hpea', 0.)
    call Reach_Add('uabo', 'otau', 0.)
    call Reach_Add('Otch', 'hpea', 0.)
    call Reach_Add('Otch', 'otau', 0.)
    call Reach_Add('Hpal', 'hfoo', 0.)
    call Reach_Add('hfoo', 'hpea', 190.)
    call Reach_Add('hfoo', 'hpea', 350.)
    call Reach_Add('hfoo', 'hpea', 522.)
    call Reach_Add('hfoo', 'hfoo', 270.)
    call Reach_Add('otau', 'hfoo', 270.)
    call Reach_Add('hkni', 'hpea', 400.)
    call TriggerAddAction(s, function Reach_Swing)
    call TriggerAddAction(h, function Reach_Hit)
    set reach_s = s
    set reach_h = h
    call TriggerRegisterTimerEvent(t, 0.05, true)
    call TriggerAddAction(t, function Reach_Tick)
endfunction
