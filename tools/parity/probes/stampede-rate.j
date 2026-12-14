// stampede-rate.j: how Stampede's beasts spawn, travel and hit (#1826). Run with
//   python3 tools/parity/probes/hero-effects-run.py tools/parity/probes/stampede-rate.j --retail --native --timeout 300
// Four Beastmasters (level 10, Stampede level 1: DataA 2 beasts/s, DataB 55, DataC 60, DataD 275, DataE 0.2, Area
// 1000), each at (0,Y) casting at (250,Y), 2000 apart so no blast reaches another area. Enemy (neutral hostile)
// Footmen with 20000 life, disarmed, holding position:
//   area 0: row A of 27 at x=600, lateral -650..650 step 50 (index 0-26); row B of 14 at x=1600, lateral -650..650
//           step 100 (index 27-40). Row A shows the beasts launched (every beast in the band meets it), their lateral
//           spread and the blast's reach; row B whether a beast goes on past a unit it met.
//   area 1: one Footman at x=-500 (behind the caster), lateral 0.
//   area 2: one Footman at x=1200.
//   area 3: one Footman at x=2000.
// Areas 0-3 together give the arrival time against the distance: where a beast starts and how fast it runs.
// Lines: "u A I X Y" each unit's place at the cast, "d A I DMG T" every damage event, "e EVENT T" spell events.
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
function Foot takes integer a,real x,real y returns nothing
    local unit u=CreateUnit(Player(PLAYER_NEUTRAL_AGGRESSIVE),'hfoo',x,y,0)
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
        call L("fire "+I2S(a)+" ok="+I2S(IntegerTertiaryOp(IssuePointOrder(caster[a],"stampede",250,AY(a)),1,0)))
        set a=a+1
    endloop
endfunction
function Done takes nothing returns nothing
    call L("done S end "+T())
    call Flush("stampede-rate.txt")
endfunction
function main takes nothing returns nothing
    local trigger t=CreateTrigger()
    local integer a=0
    local integer k
    local unit c
    call InitBlizzard()
    call SetTimeOfDayScale(0)
    call SetFloatGameState(GAME_STATE_TIME_OF_DAY,12)
    call FogEnable(false)
    call FogMaskEnable(false)
    call TimerStart(clock,100000,false,null)
    loop
        exitwhen a>=4
        set c=CreateUnit(Player(0),'Nbst',0,AY(a),0)
        call SetHeroLevel(c,10,false)
        call SelectHeroSkill(c,'ANst')
        call UnitRemoveAbility(c,'Aatk')
        call BlzSetUnitMaxMana(c,1000)
        call SetUnitState(c,UNIT_STATE_MANA,1000)
        set caster[a]=c
        set a=a+1
    endloop
    set k=0
    loop
        exitwhen k>26
        call Foot(0,600,AY(0)-650+50*k)
        set k=k+1
    endloop
    set k=0
    loop
        exitwhen k>13
        call Foot(0,1600,AY(0)-650+100*k)
        set k=k+1
    endloop
    call Foot(1,-500,AY(1))
    call Foot(2,1200,AY(2))
    call Foot(3,2000,AY(3))
    call TriggerAddAction(dmgtrig,function Dmg)
    call TriggerRegisterPlayerUnitEvent(t,Player(0),EVENT_PLAYER_UNIT_SPELL_CHANNEL,null)
    call TriggerRegisterPlayerUnitEvent(t,Player(0),EVENT_PLAYER_UNIT_SPELL_EFFECT,null)
    call TriggerRegisterPlayerUnitEvent(t,Player(0),EVENT_PLAYER_UNIT_SPELL_ENDCAST,null)
    call TriggerAddAction(t,function Spell)
    call TimerStart(CreateTimer(),1.0,false,function Fire)
    call TimerStart(CreateTimer(),40.0,false,function Done)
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
