// volcano-grid4.j: the first wave of four Volcanoes at once, for rock counts, ring radii and flight times (#1833).
//   python3 tools/parity/probes/hero-effects-run.py tools/parity/probes/volcano-grid4.j --retail --native --timeout 300
// Four Firelords (hero level 10), each 800 below its point, cast Volcano at (+-1000,+-1000). Around each point a grid
// of enemy (neutral hostile) Footmen, 50 apart from -550 to 550, 20000 life, 0 armor, disarmed. Lines: "u I X Y" each
// unit's place relative to its point (index I / 529 is the volcano), "d I DMG T" every damage event above 0,
// "e A EVENT T" spell events. Logs until 6 s after the casts, before the second wave.
globals
    timer clock=CreateTimer()
    real t0=0
    string array lines
    integer nline=0
    unit array fire
    unit array foot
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
function CX takes integer a returns real
    return -1000.0+2000.0*ModuloInteger(a,2)
endfunction
function CY takes integer a returns real
    return -1000.0+2000.0*(a/2)
endfunction
function Dmg takes nothing returns nothing
    local integer i=GetUnitUserData(GetTriggerUnit())-1
    if i>=0 and GetEventDamage()>0 then
        call L("d "+I2S(i)+" "+R2SW(GetEventDamage(),1,2)+" "+T())
    endif
endfunction
function Spell takes nothing returns nothing
    local eventid e=GetTriggerEventId()
    local string n="effect"
    local integer a=0
    if e==EVENT_PLAYER_UNIT_SPELL_CHANNEL then
        set n="channel"
    endif
    loop
        exitwhen a>=3 or fire[a]==GetTriggerUnit()
        set a=a+1
    endloop
    call L("e "+I2S(a)+" "+n+" "+T())
endfunction
function Done takes nothing returns nothing
    call L("done S end "+T())
    call Flush("volcano-grid4.txt")
endfunction
function Fire takes nothing returns nothing
    local integer i=0
    local integer a=0
    set t0=TimerGetElapsed(clock)
    loop
        exitwhen i>=nfoot
        set a=i/529
        call L("u "+I2S(i)+" "+R2SW(GetUnitX(foot[i])-CX(a),1,1)+" "+R2SW(GetUnitY(foot[i])-CY(a),1,1))
        set i=i+1
    endloop
    set a=0
    loop
        exitwhen a>=4
        call L("fire "+I2S(a)+" ok="+I2S(IntegerTertiaryOp(IssuePointOrder(fire[a],"volcano",CX(a),CY(a)),1,0)))
        set a=a+1
    endloop
endfunction
function Grid takes integer a returns nothing
    local integer r=0
    local integer c
    local unit u
    loop
        exitwhen r>=23
        set c=0
        loop
            exitwhen c>=23
            set u=CreateUnit(Player(PLAYER_NEUTRAL_AGGRESSIVE),'hfoo',CX(a)-550.0+50.0*c,CY(a)-550.0+50.0*r,0)
            call BlzSetUnitMaxHP(u,20000)
            call SetWidgetLife(u,20000)
            call BlzSetUnitArmor(u,0)
            call UnitRemoveAbility(u,'Aatk')
            call IssueImmediateOrder(u,"holdposition")
            set foot[nfoot]=u
            set nfoot=nfoot+1
            call SetUnitUserData(u,nfoot)
            call TriggerRegisterUnitEvent(dmgtrig,u,EVENT_UNIT_DAMAGED)
            set c=c+1
        endloop
        set r=r+1
    endloop
endfunction
function main takes nothing returns nothing
    local trigger t=CreateTrigger()
    local integer a=0
    call InitBlizzard()
    call SetTimeOfDayScale(0)
    call SetFloatGameState(GAME_STATE_TIME_OF_DAY,12)
    call FogEnable(false)
    call FogMaskEnable(false)
    call TimerStart(clock,100000,false,null)
    loop
        exitwhen a>=4
        set fire[a]=CreateUnit(Player(0),'Nfir',CX(a),CY(a)-800,90)
        call SetHeroLevel(fire[a],10,false)
        call SelectHeroSkill(fire[a],'ANvc')
        call UnitRemoveAbility(fire[a],'Aatk')
        call BlzSetUnitMaxMana(fire[a],1000)
        call SetUnitState(fire[a],UNIT_STATE_MANA,1000)
        call Grid(a)
        set a=a+1
    endloop
    call TriggerAddAction(dmgtrig,function Dmg)
    call TriggerRegisterPlayerUnitEvent(t,Player(0),EVENT_PLAYER_UNIT_SPELL_CHANNEL,null)
    call TriggerRegisterPlayerUnitEvent(t,Player(0),EVENT_PLAYER_UNIT_SPELL_EFFECT,null)
    call TriggerAddAction(t,function Spell)
    call TimerStart(CreateTimer(),1.0,false,function Fire)
    call TimerStart(CreateTimer(),7.0,false,function Done)
endfunction
function config takes nothing returns nothing
    call SetPlayers(2)
    call SetTeams(2)
    call SetGamePlacement(MAP_PLACEMENT_TEAMS_TOGETHER)
    call DefineStartLocation(0, 0.0, -3000.0)
    call DefineStartLocation(1, 0.0, -3000.0)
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
