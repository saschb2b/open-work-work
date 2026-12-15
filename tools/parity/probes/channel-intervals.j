// #1803, #1815. Separate first damage from later intervals on stationary targets.
// Change Esf2 through a war3map.w3a import to measure how Starfall scales its spread.
// globals
//     timer ci_clock
//     unit array ci_caster
// endglobals
function CI_Hit takes nothing returns nothing
    local integer k = GetUnitUserData(GetTriggerUnit())
    if GetEventDamageSource() == ci_caster[k/64] then
        call Preload("PROBE hit "+I2S(k)+" "+R2SW(TimerGetElapsed(ci_clock),1,5))
    endif
endfunction

function CI_Effect takes nothing returns nothing
    call Preload("PROBE effect "+I2S(GetUnitUserData(GetTriggerUnit()))+" "+R2SW(TimerGetElapsed(ci_clock),1,5))
endfunction

function CI_Cast takes nothing returns nothing
    call IssueImmediateOrder(ci_caster[0],"starfall")
    call IssuePointOrder(ci_caster[1],"deathanddecay",GetUnitX(ci_caster[1])+450,GetUnitY(ci_caster[1]))
endfunction

function CI_Done takes nothing returns nothing
    call Preload("PROBE done S end")
    call PreloadGenEnd("channel-intervals.txt")
endfunction

function Probe_Start takes nothing returns nothing
    local integer i = 0
    local integer k = 0
    local real x
    local unit c
    local unit u
    local trigger d = CreateTrigger()
    local trigger e = CreateTrigger()
    call FogMaskEnable(false)
    call FogEnable(false)
    call SetRandomSeed(846)
    call PreloadGenClear()
    call PreloadGenStart()
    call TriggerRegisterPlayerUnitEvent(e,Player(0),EVENT_PLAYER_UNIT_SPELL_EFFECT,null)
    call TriggerAddAction(e,function CI_Effect)
    call TriggerAddAction(d,function CI_Hit)
    loop
        exitwhen i >= 2
        set x = -2200+I2R(i)*3800
        if i == 0 then
            set c = CreateUnit(Player(0),'Emoo',x,-1600,0)
            call SetHeroLevel(c,10,false)
            call SelectHeroSkill(c,'AEsf')
        else
            set c = CreateUnit(Player(0),'Ulic',x,-1600,0)
            call SetHeroLevel(c,10,false)
            call SelectHeroSkill(c,'AUdd')
        endif
        set ci_caster[i] = c
        call SetUnitUserData(c,i)
        call UnitRemoveAbility(c,'Aatk')
        call BlzSetUnitMaxMana(c,1000)
        call SetUnitState(c,UNIT_STATE_MANA,1000)
        loop
            exitwhen k >= i*64+64
            set u = CreateUnit(Player(PLAYER_NEUTRAL_AGGRESSIVE),'hfoo',x,-1600,0)
            call UnitRemoveAbility(u,'Aatk')
            call SetUnitPathing(u,false)
            call SetUnitX(u,GetUnitX(c)+450-105+30*ModuloInteger(k,8))
            call SetUnitY(u,GetUnitY(c)-105+30*(ModuloInteger(k,64)/8))
            call BlzSetUnitMaxHP(u,10000)
            call SetWidgetLife(u,10000)
            call BlzSetUnitArmor(u,0)
            call PauseUnit(u,true)
            call SetUnitUserData(u,k)
            call TriggerRegisterUnitEvent(d,u,EVENT_UNIT_DAMAGED)
            set k = k+1
        endloop
        set i = i+1
    endloop
    set ci_clock = CreateTimer()
    call TimerStart(ci_clock,1000,false,null)
    call TimerStart(CreateTimer(),1,false,function CI_Cast)
    call TimerStart(CreateTimer(),47,false,function CI_Done)
endfunction
