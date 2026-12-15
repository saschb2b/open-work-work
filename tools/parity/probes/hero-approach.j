// Attack and Attack Move against a stationary Paladin, in the open and behind three paused allies.
// Rows give case, event, tenths of a second, attacker offset and order. See crowd-melee.md.
// globals
// unit ha
// unit ht
// unit array hb
// integer hi = -1
// integer hn = 0
// boolean hh = false
// trigger hs
// trigger hd
// endglobals

function HRow takes string k returns nothing
    call Preload("PROBE " + I2S(hi) + " " + k + " " + I2S(hn) + " " + I2S(R2I(GetUnitX(ha)-GetUnitX(ht))) + " " + I2S(R2I(GetUnitY(ha)-GetUnitY(ht))) + " " + I2S(GetUnitCurrentOrder(ha)))
endfunction

function HSwing takes nothing returns nothing
    if GetAttacker() == ha then
        call HRow("swing")
    endif
endfunction

function HHit takes nothing returns nothing
    if GetEventDamageSource() == ha and GetEventDamage() > 0 then
        call HRow("hit")
        set hh = true
    endif
endfunction

function HTick takes nothing returns nothing
    local integer i = 0
    local integer id = 'Hpal'
    local real y = -2880.
    set hn = hn + 1
    if hi >= 0 and not hh and hn < 60 then
        if ModuloInteger(hn, 5) == 0 then
            call HRow("step")
        endif
        return
    endif
    if hi >= 0 then
        call RemoveUnit(ha)
        call RemoveUnit(ht)
        loop
            exitwhen i == 3
            if hb[i] != null then
                call RemoveUnit(hb[i])
                set hb[i] = null
            endif
            set i = i+1
        endloop
    endif
    set hi = hi + 1
    if hi >= 16 then
        call PauseTimer(GetExpiredTimer())
        call Preload("PROBE done S end")
        call PreloadGenEnd("hero-approach.txt")
        return
    endif
    set hn = 0
    set hh = false
    set i = ModuloInteger(hi,4)
    if i == 1 then
        set id = 'Obla'
        set y = -3010.
    elseif i == 2 then
        set id = 'Otch'
    elseif i == 3 then
        set id = 'hfoo'
    endif
    set ht = CreateUnit(Player(1), 'Hpal', -2500., -2880., 180.)
    call IssueImmediateOrder(ht, "holdposition")
    if hi >= 8 then
        set i = 0
        loop
            exitwhen i == 3
            set hb[i] = CreateUnit(Player(0), 'hfoo', -2580., -2950.+70.*i, 0.)
            call PauseUnit(hb[i],true)
            set i = i+1
        endloop
    endif
    set ha = CreateUnit(Player(0), id, -3000., y, 0.)
    call TriggerRegisterUnitEvent(hs, ht, EVENT_UNIT_ATTACKED)
    call TriggerRegisterUnitEvent(hd, ht, EVENT_UNIT_DAMAGED)
    if ModuloInteger(hi,8) < 4 then
        call IssueTargetOrder(ha, "attack", ht)
    else
        call IssuePointOrder(ha, "attack", -2000., -2800.)
    endif
    call HRow("start")
endfunction

function Probe_Start takes nothing returns nothing
    set hs = CreateTrigger()
    set hd = CreateTrigger()
    call TriggerAddAction(hs,function HSwing)
    call TriggerAddAction(hd,function HHit)
    call PreloadGenClear()
    call PreloadGenStart()
    call TimerStart(CreateTimer(),0.1,true,function HTick)
endfunction
