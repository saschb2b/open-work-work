// stampede-reach.j: where Stampede's beasts stop and how far to the side they start (#1826), after stampede-rate.j
// showed them starting about Area behind the caster. Run with
//   python3 tools/parity/probes/hero-effects-run.py tools/parity/probes/stampede-reach.j --retail --native --timeout 300
// Same four Beastmasters as stampede-rate.j (Stampede level 1, Area 1000, cast at 250 ahead). Single enemy Footmen,
// each far enough from the others that no blast (275) reaches two:
//   ahead on the cast line: area 0 at x=900, area 1 at x=1000, area 2 at x=1100, area 3 at x=800;
//   beside the caster at x=0: area 0 at lateral 850, area 1 at -850, area 2 at 1100, area 3 at -1100.
// Index 2a is the one ahead, 2a+1 the one beside. Lines as in stampede-rate.j.
// On 1.29.2 (2026-12-14) areas 0 and 3, near the map's edge, had Footmen pushed off their places (see the "u" lines):
// read areas 1 and 2. Retail: x=1000 hit 8 times, first 4.55; lateral -850 hit 4 times; x=1100 and lateral 1100 never.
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
    return -3900.0+2600.0*a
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
    call Flush("stampede-reach.txt")
endfunction
function main takes nothing returns nothing
    local trigger t=CreateTrigger()
    local integer a=0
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
    call Foot(0,900,AY(0))
    call Foot(0,0,AY(0)+850)
    call Foot(1,1000,AY(1))
    call Foot(1,0,AY(1)-850)
    call Foot(2,1100,AY(2))
    call Foot(2,0,AY(2)+1100)
    call Foot(3,800,AY(3))
    call Foot(3,0,AY(3)-1100)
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
