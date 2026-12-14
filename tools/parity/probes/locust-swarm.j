// locust-swarm.j: how Locust Swarm's locusts fly, bite and return (#1810). Run with
//   python3 tools/parity/probes/hero-effects-run.py tools/parity/probes/locust-swarm.j --retail --native --timeout 300
// One Crypt Lord (level 10, Locust Swarm level 1: 20 locusts, 30 s, Area 750, DataE 20 damage return threshold) at
// (0,0), its life at 60 % so its heals show, and the hero-effect kit's area of enemy (neutral hostile) units with
// 2000 life, 0 armor, disarmed, holding position: Footman (200,0), Archmage (200,130), Siege Engine (200,-150),
// magic-immune Footman (330,70), Gryphon Rider (330,-70), Scout Tower (420,260).
// Lines: "b T LOCUST TARGET DMG" every damage event (LOCUST is the source's handle id, TARGET the unit's name);
// "p T LOCUST X Y DIST ORDER" every 0.2 s for each living locust ('uloc'), DIST to the Crypt Lord;
// "h T LIFE" the Crypt Lord's life every 0.2 s; "e EVENT T" spell events.
globals
    timer clock=CreateTimer()
    real t0=0
    string array lines
    integer nline=0
    unit lord=null
    group locusts=CreateGroup()
    trigger dmgtrig=CreateTrigger()
    boolean polling=false
endglobals
function T takes nothing returns string
    return R2SW(TimerGetElapsed(clock)-t0,1,2)
endfunction
function L takes string m returns nothing
    if nline<8100 then
        set lines[nline]="PROBE "+m
        set nline=nline+1
    endif
endfunction
function Flush takes string f returns nothing
    local integer i=0
    call PreloadGenClear()
    call PreloadGenStart()
    loop
        exitwhen i>=nline
        call Preload(lines[i])
        set i=i+1
    endloop
    call PreloadGenEnd(f)
endfunction
function Dmg takes nothing returns nothing
    local unit s=GetEventDamageSource()
    if polling then
        call L("b "+T()+" "+I2S(GetHandleId(s))+" "+GetUnitName(GetTriggerUnit())+" "+R2SW(GetEventDamage(),1,2))
    endif
endfunction
function IsLocust takes nothing returns boolean
    return GetUnitTypeId(GetFilterUnit())=='uloc' and GetWidgetLife(GetFilterUnit())>0.405
endfunction
function PollOne takes nothing returns nothing
    local unit u=GetEnumUnit()
    local real dx=GetUnitX(u)-GetUnitX(lord)
    local real dy=GetUnitY(u)-GetUnitY(lord)
    call L("p "+T()+" "+I2S(GetHandleId(u))+" "+R2SW(GetUnitX(u),1,0)+" "+R2SW(GetUnitY(u),1,0)+" "+R2SW(SquareRoot(dx*dx+dy*dy),1,0)+" "+OrderId2String(GetUnitCurrentOrder(u)))
endfunction
function Poll takes nothing returns nothing
    if not polling then
        return
    endif
    call L("h "+T()+" "+R2SW(GetWidgetLife(lord),1,1))
    call GroupClear(locusts)
    call GroupEnumUnitsOfPlayer(locusts,Player(0),Condition(function IsLocust))
    call ForGroup(locusts,function PollOne)
endfunction
function Spell takes nothing returns nothing
    local eventid e=GetTriggerEventId()
    local string n="effect"
    if e==EVENT_PLAYER_UNIT_SPELL_CHANNEL then
        set n="channel"
    elseif e==EVENT_PLAYER_UNIT_SPELL_ENDCAST then
        set n="endcast"
    endif
    call L("e "+n+" "+T())
endfunction
function Put takes integer t,real x,real y returns unit
    local unit u=CreateUnit(Player(PLAYER_NEUTRAL_AGGRESSIVE),t,x,y,0)
    if t=='Hamg' then
        call SetHeroLevel(u,5,false)
    endif
    call BlzSetUnitMaxHP(u,2000)
    call SetWidgetLife(u,2000)
    call BlzSetUnitArmor(u,0)
    call UnitRemoveAbility(u,'Aatk')
    call IssueImmediateOrder(u,"holdposition")
    call TriggerRegisterUnitEvent(dmgtrig,u,EVENT_UNIT_DAMAGED)
    return u
endfunction
function Fire takes nothing returns nothing
    set t0=TimerGetElapsed(clock)
    set polling=true
    call L("fire ok="+I2S(IntegerTertiaryOp(IssueImmediateOrder(lord,"locustswarm"),1,0)))
endfunction
function Done takes nothing returns nothing
    call L("done S end "+T())
    call Flush("locust-swarm.txt")
endfunction
function main takes nothing returns nothing
    local trigger t=CreateTrigger()
    call InitBlizzard()
    call SetTimeOfDayScale(0)
    call SetFloatGameState(GAME_STATE_TIME_OF_DAY,12)
    call FogEnable(false)
    call FogMaskEnable(false)
    call TimerStart(clock,100000,false,null)
    set lord=CreateUnit(Player(0),'Ucrl',0,0,0)
    call SetHeroLevel(lord,10,false)
    call SelectHeroSkill(lord,'AUls')
    call UnitRemoveAbility(lord,'Aatk')
    call BlzSetUnitMaxMana(lord,1000)
    call SetUnitState(lord,UNIT_STATE_MANA,1000)
    call SetWidgetLife(lord,GetUnitState(lord,UNIT_STATE_MAX_LIFE)*0.6)
    call Put('hfoo',200,0)
    call Put('Hamg',200,130)
    call Put('hmtt',200,-150)
    call UnitAddAbility(Put('hfoo',330,70),'ACmi')
    call Put('hgry',330,-70)
    call Put('hwtw',420,260)
    call TriggerAddAction(dmgtrig,function Dmg)
    call TriggerRegisterPlayerUnitEvent(t,Player(0),EVENT_PLAYER_UNIT_SPELL_CHANNEL,null)
    call TriggerRegisterPlayerUnitEvent(t,Player(0),EVENT_PLAYER_UNIT_SPELL_EFFECT,null)
    call TriggerRegisterPlayerUnitEvent(t,Player(0),EVENT_PLAYER_UNIT_SPELL_ENDCAST,null)
    call TriggerAddAction(t,function Spell)
    call TimerStart(CreateTimer(),1.0,false,function Fire)
    call TimerStart(CreateTimer(),0.2,true,function Poll)
    call TimerStart(CreateTimer(),34.0,false,function Done)
endfunction
function config takes nothing returns nothing
    call SetPlayers(2)
    call SetTeams(2)
    call SetGamePlacement(MAP_PLACEMENT_TEAMS_TOGETHER)
    call DefineStartLocation(0, 0.0, -1500.0)
    call DefineStartLocation(1, 0.0, -1500.0)
    call SetPlayerStartLocation(Player(0), 0)
    call SetPlayerColor(Player(0), ConvertPlayerColor(0))
    call SetPlayerRacePreference(Player(0), RACE_PREF_HUMAN)
    call SetPlayerRaceSelectable(Player(0), true)
    call SetPlayerController(Player(0), MAP_CONTROL_USER)
    call SetPlayerTeam(Player(0), 0)
    call SetPlayerSlotAvailable(Player(0), MAP_CONTROL_USER)
    call SetPlayerTeam(Player(1), 1)
    call SetPlayerController(Player(1), MAP_CONTROL_COMPUTER)
    call InitGenericPlayerSlots()
endfunction
