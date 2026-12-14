// Melee reach on buildings: where a melee attacker stands when its first swing at a building starts, in 1.29.2, for
// Footman Frenzy's melee units (Footman 31 range 90, Tauren 48 range 100, Abomination 48 range 128, and at a Town
// Hall's corner a Grunt 32 and a Peasant 16; a Rifleman 16, range 400, for a ranged weapon) against a
// Barracks (12x12Simple, collision 144), a Town Hall (16x16Simple, 176) and a Farm (4x4SimpleSolid, 72). Each case
// creates the building (Player 1) at (-2496, -2880) and the attacker (Player 0) 600 west of it, or 430 west and 430
// south for a diagonal case, and orders the attack. It ends at the first swing start. Lines: "S <case> <centre
// distance> <attacker x> <attacker y>" at the swing start (EVENT_UNIT_ATTACKED). `python3 tools/oww.py parity
// tools/parity/probes/melee-reach-building.j --record`. See docs/games/warcraft-3/attack-reach.md.
// globals
// unit reach_att = null
// unit reach_tgt = null
// integer reach_case = -1
// integer reach_tick = 0
// integer reach_limit = 0
// boolean reach_done = false
// integer array reach_akind
// integer array reach_tkind
// boolean array reach_diag
// integer reach_cases = 0
// trigger reach_s = null
// endglobals

function Reach_Add takes integer a, integer t, boolean diag returns nothing
    set reach_akind[reach_cases] = a
    set reach_tkind[reach_cases] = t
    set reach_diag[reach_cases] = diag
    set reach_cases = reach_cases + 1
endfunction

function Reach_Swing takes nothing returns nothing
    local real dx
    local real dy
    if GetAttacker() != reach_att or reach_att == null or reach_done then
        return
    endif
    set dx = GetUnitX(reach_tgt) - GetUnitX(reach_att)
    set dy = GetUnitY(reach_tgt) - GetUnitY(reach_att)
    set reach_done = true
    call Preload("PROBE S " + I2S(reach_case) + " " + R2S(SquareRoot(dx * dx + dy * dy)) + " " + R2S(GetUnitX(reach_att)) + " " + R2S(GetUnitY(reach_att)))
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
        call PreloadGenEnd("melee-reach-building.txt")
    endif
    if reach_case >= reach_cases then
        set reach_case = reach_cases
        return
    endif
    set reach_done = false
    set reach_limit = reach_tick + 200
    set reach_tgt = CreateUnit(Player(1), reach_tkind[reach_case], -2496., -2880., 270.)
    if reach_diag[reach_case] then
        set reach_att = CreateUnit(Player(0), reach_akind[reach_case], -2926., -3310., 45.)
    else
        set reach_att = CreateUnit(Player(0), reach_akind[reach_case], -3096., -2880., 0.)
    endif
    call TriggerRegisterUnitEvent(reach_s, reach_tgt, EVENT_UNIT_ATTACKED)
    call IssueTargetOrder(reach_att, "attack", reach_tgt)
endfunction

function Reach_Tick takes nothing returns nothing
    set reach_tick = reach_tick + 1
    if reach_att != null then
        call SetWidgetLife(reach_tgt, 5000.)
    endif
    if reach_att == null or reach_done or reach_tick >= reach_limit then
        call Reach_Next()
    endif
endfunction

function Probe_Start takes nothing returns nothing
    local trigger t = CreateTrigger()
    call PreloadGenClear()
    call PreloadGenStart()
    call Reach_Add('hfoo', 'hbar', false)
    call Reach_Add('hfoo', 'hbar', true)
    call Reach_Add('hfoo', 'htow', false)
    call Reach_Add('hfoo', 'htow', true)
    call Reach_Add('hfoo', 'hhou', false)
    call Reach_Add('hfoo', 'hhou', true)
    call Reach_Add('otau', 'hbar', false)
    call Reach_Add('otau', 'hbar', true)
    call Reach_Add('otau', 'htow', false)
    call Reach_Add('otau', 'htow', true)
    call Reach_Add('otau', 'hhou', false)
    call Reach_Add('otau', 'hhou', true)
    call Reach_Add('uabo', 'hbar', false)
    call Reach_Add('uabo', 'hbar', true)
    call Reach_Add('uabo', 'hhou', false)
    call Reach_Add('uabo', 'hhou', true)
    call Reach_Add('ogru', 'htow', true)
    call Reach_Add('hpea', 'htow', true)
    call Reach_Add('hpea', 'htow', false)
    call Reach_Add('hrif', 'hbar', false)
    call Reach_Add('hrif', 'hbar', true)
    call Reach_Add('hrif', 'htow', true)
    set reach_s = CreateTrigger()
    call TriggerAddAction(reach_s, function Reach_Swing)
    call TriggerRegisterTimerEvent(t, 0.05, true)
    call TriggerAddAction(t, function Reach_Tick)
endfunction
