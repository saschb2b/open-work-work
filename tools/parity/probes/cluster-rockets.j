// cluster-rockets.j: every damage event of a Cluster Rockets volley (#1991). Run with
//   python3 tools/parity/probes/hero-effects-run.py tools/parity/probes/cluster-rockets.j --retail --native --timeout 200
// Four Tinkers (hero level 10) 2000 apart, each casting Cluster Rockets at a point in front of it: area 0 level 1 at
// 250, area 1 level 2 at 250, area 2 level 3 at 250, area 3 level 1 at 700. At each point an enemy (neutral hostile)
// Footman (index 3a), another 120 to the side (3a+1) and a Scout Tower 150 behind it (3a+2), 20000 life, 0 armor,
// disarmed. Lines: "d A I DMG T" every damage event, "e EVENT T" spell events, "u A I X Y" each unit's place.
globals
    timer clock=CreateTimer()
    real t0=0
    string array lines
    integer nline=0
    unit array caster
    unit array foot
    integer array farea
    integer nfoot=0
    trigger dmgtrig=CreateTrigger()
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
function AY takes integer a returns real
    return -3000.0+2000.0*a
endfunction
function Dmg takes nothing returns nothing
    local integer i=GetUnitUserData(GetTriggerUnit())-1
    if i>=0 then
        call L("d "+I2S(farea[i])+" "+I2S(i)+" "+R2SW(GetEventDamage(),1,2)+" "+T())
    endif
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
function Done takes nothing returns nothing
    call L("done S end "+T())
    call Flush("cluster-rockets.txt")
endfunction
function Foot takes integer a,integer t,real x,real y returns nothing
    local unit u=CreateUnit(Player(PLAYER_NEUTRAL_AGGRESSIVE),t,x,y,0)
    call BlzSetUnitMaxHP(u,20000)
    call SetWidgetLife(u,20000)
    call BlzSetUnitArmor(u,0)
    call UnitRemoveAbility(u,'Aatk')
    call IssueImmediateOrder(u,"holdposition")
    set foot[nfoot]=u
    set farea[nfoot]=a
    set nfoot=nfoot+1
    call SetUnitUserData(u,nfoot)
    call TriggerRegisterUnitEvent(dmgtrig,u,EVENT_UNIT_DAMAGED)
endfunction
function PX takes integer a returns real
    if a==3 then
        return 700.0
    endif
    return 250.0
endfunction
function Fire takes nothing returns nothing
    local integer a=0
    local integer i=0
    set t0=TimerGetElapsed(clock)
    loop
        exitwhen i>=nfoot
        call L("u "+I2S(farea[i])+" "+I2S(i)+" "+R2SW(GetUnitX(foot[i]),1,1)+" "+R2SW(GetUnitY(foot[i])-AY(farea[i]),1,1))
        set i=i+1
    endloop
    loop
        exitwhen a>=4
        call L("fire "+I2S(a)+" ok="+I2S(IntegerTertiaryOp(IssuePointOrder(caster[a],"clusterrockets",PX(a),AY(a)),1,0)))
        set a=a+1
    endloop
endfunction
function main takes nothing returns nothing
    local trigger t=CreateTrigger()
    local integer a=0
    local integer l
    local unit c
    call InitBlizzard()
    call SetTimeOfDayScale(0)
    call SetFloatGameState(GAME_STATE_TIME_OF_DAY,12)
    call FogEnable(false)
    call FogMaskEnable(false)
    call TimerStart(clock,100000,false,null)
    loop
        exitwhen a>=4
        set c=CreateUnit(Player(0),'Ntin',0,AY(a),0)
        call SetHeroLevel(c,10,false)
        set l=1
        if a==1 then
            set l=2
        elseif a==2 then
            set l=3
        endif
        loop
            exitwhen l<=0
            call SelectHeroSkill(c,'ANcs')
            set l=l-1
        endloop
        call UnitRemoveAbility(c,'Aatk')
        call BlzSetUnitMaxMana(c,1000)
        call SetUnitState(c,UNIT_STATE_MANA,1000)
        set caster[a]=c
        call Foot(a,'hfoo',PX(a),AY(a))
        call Foot(a,'hfoo',PX(a),AY(a)+120)
        call Foot(a,'hwtw',PX(a)+150,AY(a)-60)
        set a=a+1
    endloop
    call TriggerAddAction(dmgtrig,function Dmg)
    call TriggerRegisterPlayerUnitEvent(t,Player(0),EVENT_PLAYER_UNIT_SPELL_CHANNEL,null)
    call TriggerRegisterPlayerUnitEvent(t,Player(0),EVENT_PLAYER_UNIT_SPELL_EFFECT,null)
    call TriggerRegisterPlayerUnitEvent(t,Player(0),EVENT_PLAYER_UNIT_SPELL_ENDCAST,null)
    call TriggerAddAction(t,function Spell)
    call TimerStart(CreateTimer(),1.0,false,function Fire)
    call TimerStart(CreateTimer(),8.0,false,function Done)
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
