// Hero-effect follow-ups (trace hx_follow.txt): the Dreadlord's Inferno ordered by "inferno", by 852232, by
// "dreadlordinferno" and 852224, at hero level 6 and as an immediate order ("try" lines); Silence and Howl of Terror
// on armed, disarmed, manaless and mana units ("tgt" lines with BNsi/BNht 3 s after); a Lava Spawn hitting a
// disarmed Footman for 66 s, with every SUMMON event and the living Lava Spawns every 5 s ("summon", "lava").
// A whole war3map.j: python3 tools/parity/probes/hero-effects-run.py tools/parity/probes/hero-effects-follow.j --retail --native
globals
    string array lines
    integer nline=0
    timer clock=CreateTimer()
    unit array su
    integer nsu=0
    string array sn
    unit lord=null
    integer nsum=0
    integer nhit=0
endglobals
function L takes string m returns nothing
    set lines[nline]="PROBE 0 "+m
    set nline=nline+1
endfunction
function Flush takes nothing returns nothing
    local integer i=0
    call PreloadGenClear()
    call PreloadGenStart()
    loop
        exitwhen i>=nline
        call Preload(lines[i])
        set i=i+1
    endloop
    call PreloadGenEnd("hx_follow.txt")
endfunction

function Mk takes real x, integer lvl returns unit
    local unit c=CreateUnit(Player(0),'Udre',x,0,0)
    call SetHeroLevel(c,lvl,false)
    call SelectHeroSkill(c,'AUin')
    call BlzSetUnitMaxMana(c,1000)
    call SetUnitState(c,UNIT_STATE_MANA,1000)
    return c
endfunction
function Try takes integer n, unit c, boolean ok, string what returns nothing
    call L("try "+I2S(n)+" "+what+" ok="+I2S(IntegerTertiaryOp(ok,1,0))+" cur="+OrderId2String(GetUnitCurrentOrder(c))+" id="+I2S(GetUnitCurrentOrder(c)))
endfunction
function Hero takes integer id, integer abil, real x, real y, integer lvl returns unit
    local unit c=CreateUnit(Player(0),id,x,y,0)
    local integer i=0
    call SetHeroLevel(c,10,false)
    loop
        exitwhen i>=lvl
        call SelectHeroSkill(c,abil)
        set i=i+1
    endloop
    call BlzSetUnitMaxMana(c,1000)
    call SetUnitState(c,UNIT_STATE_MANA,1000)
    call UnitRemoveAbility(c,'Aatk')
    return c
endfunction
function Tgt takes integer id, real x, real y, boolean armed, string name returns unit
    local unit u=CreateUnit(Player(PLAYER_NEUTRAL_AGGRESSIVE),id,x,y,180)
    call BlzSetUnitMaxHP(u,2000)
    call SetWidgetLife(u,2000)
    if not armed then
        call UnitRemoveAbility(u,'Aatk')
    endif
    call IssueImmediateOrder(u,"holdposition")
    set su[nsu]=u
    set sn[nsu]=name
    set nsu=nsu+1
    return u
endfunction
function Report takes nothing returns nothing
    local integer i=0
    loop
        exitwhen i>=nsu
        call L("tgt "+sn[i]+" BNsi="+I2S(GetUnitAbilityLevel(su[i],'BNsi'))+" BNht="+I2S(GetUnitAbilityLevel(su[i],'BNht'))+" mana="+I2S(R2I(GetUnitState(su[i],UNIT_STATE_MAX_MANA)))+" hp="+I2S(R2I(GetWidgetLife(su[i]))))
        set i=i+1
    endloop
endfunction
function LavaCount takes nothing returns nothing
    local group g=CreateGroup()
    local unit u
    local integer n=0
    local string s=""
    call GroupEnumUnitsOfPlayer(g,Player(0),null)
    loop
        set u=FirstOfGroup(g)
        exitwhen u==null
        call GroupRemoveUnit(g,u)
        if GetUnitTypeId(u)=='nlv1' and GetWidgetLife(u)>0.405 then
            set n=n+1
            set s=s+" "+I2S(R2I(GetWidgetLife(u)))
        endif
    endloop
    call DestroyGroup(g)
    call L("lava t="+R2SW(TimerGetElapsed(clock),1,1)+" alive="+I2S(n)+" summons="+I2S(nsum)+" hits="+I2S(nhit)+" hp:"+s)
endfunction
function OnSum takes nothing returns nothing
    set nsum=nsum+1
    call L("summon t="+R2SW(TimerGetElapsed(clock),1,2)+" "+GetUnitName(GetSummonedUnit())+" by="+GetUnitName(GetSummoningUnit()))
endfunction
function OnHit takes nothing returns nothing
    if GetUnitTypeId(GetEventDamageSource())=='nlv1' then
        set nhit=nhit+1
    endif
endfunction
function Done takes nothing returns nothing
    call L("inferno id="+I2S(OrderId("inferno"))+" dl="+I2S(OrderId("dreadlordinferno")))
    call L("done S end")
    call Flush()
endfunction
function Go takes nothing returns nothing
    local unit c
    local unit h
    local trigger t
    set c=Mk(-2400,10)
    call Try(0,c,IssuePointOrder(c,"inferno",-2400+250,0),"str-inferno-near")
    set c=Mk(-1800,10)
    call Try(1,c,IssuePointOrderById(c,852232,-1800+250,0),"id852232-near")
    set c=Mk(-1200,10)
    call Try(2,c,IssuePointOrder(c,"dreadlordinferno",-1200+250,0),"str-dreadlordinferno")
    set c=Mk(-600,10)
    call Try(3,c,IssuePointOrderById(c,852224,-600+250,0),"id852224")
    set c=Mk(0,10)
    call Try(4,c,IssuePointOrder(c,"inferno",0,600),"str-inferno-600")
    set c=Mk(600,6)
    call Try(5,c,IssuePointOrder(c,"inferno",600+250,0),"str-inferno-hl6")
    set c=Mk(1200,10)
    call Try(6,c,IssueImmediateOrder(c,"inferno"),"immediate")
    // Silence on armed and unarmed, manaless and mana units
    set h=Hero('Nbrn','ANsi',-2000,1500,1)
    call Tgt('hfoo',-1750,1500,true,"si-foot-armed")
    call Tgt('hfoo',-1750,1560,false,"si-foot-unarmed")
    call Tgt('hmpr',-1750,1440,true,"si-priest")
    call Tgt('hrif',-1700,1500,true,"si-rifle")
    call Tgt('hpea',-1700,1440,true,"si-peasant")
    call Try(10,h,IssuePointOrder(h,"silence",-1730,1500),"silence")
    // Howl of Terror on the same mix
    set h=Hero('Nplh','ANht',0,1500,1)
    call Tgt('hfoo',200,1500,true,"ht-foot-armed")
    call Tgt('hfoo',200,1560,false,"ht-foot-unarmed")
    call Tgt('hmpr',200,1440,true,"ht-priest")
    call Tgt('hrif',250,1500,true,"ht-rifle")
    call Try(11,h,IssueImmediateOrder(h,"howlofterror"),"howl")
    // Lava Spawn splitting against a disarmed Footman
    set lord=Hero('Nfir','ANlm',2000,-1500,1)
    call Tgt('hfoo',2200,-1500,false,"lava-foot")
    set t=CreateTrigger()
    call TriggerRegisterPlayerUnitEvent(t,Player(0),EVENT_PLAYER_UNIT_SUMMON,null)
    call TriggerAddAction(t,function OnSum)
    set t=CreateTrigger()
    call TriggerRegisterUnitEvent(t,su[nsu-1],EVENT_UNIT_DAMAGED)
    call TriggerAddAction(t,function OnHit)
    call Try(12,lord,IssueImmediateOrder(lord,"lavamonster"),"lavaspawn")
    call TimerStart(CreateTimer(),3,false,function Report)
    call TimerStart(CreateTimer(),5,true,function LavaCount)
    call TimerStart(CreateTimer(),66,false,function Done)
endfunction
function main takes nothing returns nothing
    call InitBlizzard()
    call FogEnable(false)
    call FogMaskEnable(false)
    call TimerStart(clock,1000,false,null)
    call TimerStart(CreateTimer(),0.5,false,function Go)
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
