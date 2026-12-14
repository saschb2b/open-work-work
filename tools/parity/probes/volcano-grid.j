// volcano-grid.j: where and when each Volcano rock lands, and how far it reaches (#1833). Run with
//   python3 tools/parity/probes/hero-effects-run.py tools/parity/probes/volcano-grid.j --retail --native --timeout 300
// A Firelord (hero level 10) at (0,-800) casts Volcano at (0,0). A grid of enemy (neutral hostile) Footmen, 50 apart
// from -550 to 550 on both axes, 20000 life, 0 armor, disarmed. Lines: "u I X Y" each unit's place at the cast,
// "d I DMG T" every damage event, "s I ON T" the centre 3x3 units' BNva (the rock stun) appearing and ending,
// "e EVENT T" the Firelord's spell events. Logs damage above 0 for 45 s: every wave and the channel's end.
globals
    timer clock=CreateTimer()
    real t0=0
    string array lines
    integer nline=0
    unit fire=null
    unit array foot
    integer nfoot=0
    integer array stun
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
function Dmg takes nothing returns nothing
    local integer i=GetUnitUserData(GetTriggerUnit())-1
    if i>=0 and GetEventDamage()>0 then
        call L("d "+I2S(i)+" "+R2SW(GetEventDamage(),1,2)+" "+T())
    endif
endfunction
function Spell takes nothing returns nothing
    local eventid e=GetTriggerEventId()
    local string n="effect"
    if e==EVENT_PLAYER_UNIT_SPELL_CHANNEL then
        set n="channel"
    elseif e==EVENT_PLAYER_UNIT_SPELL_ENDCAST then
        set n="endcast"
    elseif e==EVENT_PLAYER_UNIT_SPELL_FINISH then
        set n="finish"
    endif
    call L("e "+n+" "+T())
endfunction
// The grid's centre 3x3: index of row r, column c in -1..1 around the middle unit (11,11) of 23.
function Mid takes integer r,integer c returns integer
    return (11+r)*23+11+c
endfunction
function Poll takes nothing returns nothing
    local integer r=-1
    local integer c
    local integer i
    local integer s
    loop
        exitwhen r>1
        set c=-1
        loop
            exitwhen c>1
            set i=Mid(r,c)
            set s=GetUnitAbilityLevel(foot[i],'BNva')
            if s!=stun[i] then
                set stun[i]=s
                call L("s "+I2S(i)+" "+I2S(s)+" "+T())
            endif
            set c=c+1
        endloop
        set r=r+1
    endloop
endfunction
function Done takes nothing returns nothing
    call L("done S end "+T())
    call Flush("volcano-grid.txt")
endfunction
function Fire takes nothing returns nothing
    local integer i=0
    set t0=TimerGetElapsed(clock)
    loop
        exitwhen i>=nfoot
        call L("u "+I2S(i)+" "+R2SW(GetUnitX(foot[i]),1,1)+" "+R2SW(GetUnitY(foot[i]),1,1))
        set i=i+1
    endloop
    call L("fire ok="+I2S(IntegerTertiaryOp(IssuePointOrder(fire,"volcano",0,0),1,0)))
    call TimerStart(CreateTimer(),0.05,true,function Poll)
endfunction
function main takes nothing returns nothing
    local trigger t=CreateTrigger()
    local integer r=0
    local integer c
    local unit u
    call InitBlizzard()
    call SetTimeOfDayScale(0)
    call SetFloatGameState(GAME_STATE_TIME_OF_DAY,12)
    call FogEnable(false)
    call FogMaskEnable(false)
    call TimerStart(clock,100000,false,null)
    set fire=CreateUnit(Player(0),'Nfir',0,-800,90)
    call SetHeroLevel(fire,10,false)
    call SelectHeroSkill(fire,'ANvc')
    call UnitRemoveAbility(fire,'Aatk')
    call BlzSetUnitMaxMana(fire,1000)
    call SetUnitState(fire,UNIT_STATE_MANA,1000)
    loop
        exitwhen r>=23
        set c=0
        loop
            exitwhen c>=23
            set u=CreateUnit(Player(PLAYER_NEUTRAL_AGGRESSIVE),'hfoo',-550.0+50.0*c,-550.0+50.0*r,0)
            call BlzSetUnitMaxHP(u,20000)
            call SetWidgetLife(u,20000)
            call BlzSetUnitArmor(u,0)
            call UnitRemoveAbility(u,'Aatk')
            call IssueImmediateOrder(u,"holdposition")
            set foot[nfoot]=u
            set stun[nfoot]=0
            set nfoot=nfoot+1
            call SetUnitUserData(u,nfoot)
            call TriggerRegisterUnitEvent(dmgtrig,u,EVENT_UNIT_DAMAGED)
            set c=c+1
        endloop
        set r=r+1
    endloop
    call TriggerAddAction(dmgtrig,function Dmg)
    call TriggerRegisterPlayerUnitEvent(t,Player(0),EVENT_PLAYER_UNIT_SPELL_CHANNEL,null)
    call TriggerRegisterPlayerUnitEvent(t,Player(0),EVENT_PLAYER_UNIT_SPELL_EFFECT,null)
    call TriggerRegisterPlayerUnitEvent(t,Player(0),EVENT_PLAYER_UNIT_SPELL_FINISH,null)
    call TriggerRegisterPlayerUnitEvent(t,Player(0),EVENT_PLAYER_UNIT_SPELL_ENDCAST,null)
    call TriggerAddAction(t,function Spell)
    call TimerStart(CreateTimer(),1.0,false,function Fire)
    call TimerStart(CreateTimer(),46.0,false,function Done)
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
