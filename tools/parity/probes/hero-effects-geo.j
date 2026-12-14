globals
    timer clock=CreateTimer()
    string array lines
    integer nline=0
    real t0=0
    integer round=-1
    unit array ring
    boolean array hit
    unit array caster
    unit array centre
    trigger dmg=CreateTrigger()
endglobals
function L takes string m returns nothing
    set lines[nline]="PROBE "+I2S(round)+" "+m
    set nline=nline+1
endfunction
function AX takes integer s returns real
    return -2400.0+1600.0*s
endfunction
function OnDmg takes nothing returns nothing
    local integer i=GetUnitUserData(GetTriggerUnit())-1
    if i>=0 and not hit[i] then
        set hit[i]=true
        call L("hit "+I2S(i/8)+" "+I2S(ModuloInteger(i,8))+" "+R2SW(GetEventDamage(),1,1)+" t="+R2SW(TimerGetElapsed(clock)-t0,1,2))
    endif
endfunction
function OnHeal takes nothing returns nothing
    local integer i=0
    loop
        exitwhen i>=32
        if ring[i]!=null and not hit[i] and GetOwningPlayer(ring[i])==Player(0) and GetWidgetLife(ring[i])>1010 then
            set hit[i]=true
            call L("heal "+I2S(i/8)+" "+I2S(ModuloInteger(i,8))+" t="+R2SW(TimerGetElapsed(clock)-t0,1,2))
        endif
        set i=i+1
    endloop
endfunction
function Wipe takes nothing returns nothing
    local group g=CreateGroup()
    local unit u
    call GroupEnumUnitsInRect(g,GetWorldBounds(),null)
    loop
        set u=FirstOfGroup(g)
        exitwhen u==null
        call GroupRemoveUnit(g,u)
        call RemoveUnit(u)
    endloop
    call DestroyGroup(g)
endfunction
function Off takes integer k returns real
    return IntegerTertiaryOp(k==0,-35,0)+IntegerTertiaryOp(k==1,-25,0)+IntegerTertiaryOp(k==2,-15,0)+IntegerTertiaryOp(k==3,-5,0)+IntegerTertiaryOp(k==4,5,0)+IntegerTertiaryOp(k==5,15,0)+IntegerTertiaryOp(k==6,25,0)+IntegerTertiaryOp(k==7,35,0)+0.0
endfunction
function Ring takes integer s,real cx,real r,boolean own returns nothing
    local integer k=0
    local unit u
    local real a
    loop
        exitwhen k>=8
        set a=k*45.0*bj_DEGTORAD+0.3
        if own then
            set u=CreateUnit(Player(0),'hfoo',cx+(r+Off(k))*Cos(a),(r+Off(k))*Sin(a),0)
        else
            set u=CreateUnit(Player(PLAYER_NEUTRAL_AGGRESSIVE),'hfoo',cx+(r+Off(k))*Cos(a),(r+Off(k))*Sin(a),0)
        endif
        call UnitRemoveAbility(u,'Aatk')
        call BlzSetUnitMaxHP(u,2000)
        call SetWidgetLife(u,2000)
        if own then
            call SetWidgetLife(u,1000)
        endif
        call BlzSetUnitArmor(u,0)
        call IssueImmediateOrder(u,"holdposition")
        call SetUnitUserData(u,s*8+k+1)
        call TriggerRegisterUnitEvent(dmg,u,EVENT_UNIT_DAMAGED)
        set ring[s*8+k]=u
        set hit[s*8+k]=false
        set k=k+1
    endloop
endfunction
function Fire takes nothing returns nothing
    local integer s=0
    local boolean ok
    set t0=TimerGetElapsed(clock)
    loop
        exitwhen s>=4
        set ok=false
        if round==0 then
            if s==0 then
                set ok=IssueImmediateOrder(caster[s],"thunderclap")
            endif
            if s==1 then
                set ok=IssueImmediateOrder(caster[s],"stomp")
            endif
            if s==2 then
                set ok=IssuePointOrder(caster[s],"blizzard",AX(s)+450,0)
            endif
            if s==3 then
                set ok=IssueImmediateOrder(caster[s],"fanofknives")
            endif
        endif
        if round==1 then
            if s==0 then
                set ok=IssuePointOrder(caster[s],"flamestrike",AX(s)+450,0)
            endif
            if s==1 then
                set ok=IssueTargetOrder(caster[s],"frostnova",centre[s])
            endif
            if s==2 then
                set ok=IssuePointOrder(caster[s],"rainoffire",AX(s)+450,0)
            endif
            if s==3 then
                set ok=IssuePointOrder(caster[s],"clusterrockets",AX(s)+450,0)
            endif
        endif
        if round==2 then
            if s==0 then
                set ok=IssuePointOrder(caster[s],"volcano",AX(s)+600,0)
            endif
            if s==1 then
                set ok=IssuePointOrder(caster[s],"inferno",AX(s)+450,0)
            endif
            if s==2 then
                set ok=IssuePointOrder(caster[s],"deathanddecay",AX(s)+450,0)
            endif
            if s==3 then
                set ok=IssuePointOrder(caster[s],"healingspray",AX(s)+450,0)
            endif
        endif
        if round==3 then
            if s==0 then
                set ok=IssuePointOrder(caster[s],"blizzard",AX(s)+450,0)
            endif
            if s==1 then
                set ok=IssuePointOrder(caster[s],"flamestrike",AX(s)+450,0)
            endif
            if s==2 then
                set ok=IssuePointOrder(caster[s],"rainoffire",AX(s)+450,0)
            endif
            if s==3 then
                set ok=IssuePointOrder(caster[s],"deathanddecay",AX(s)+450,0)
            endif
        endif
        call L("fire "+I2S(s)+" ok="+I2S(IntegerTertiaryOp(ok,1,0)))
        set s=s+1
    endloop
endfunction
function Report takes nothing returns nothing
    local integer i=0
    loop
        exitwhen i>=32
        if ring[i]!=null then
            call L("end "+I2S(i/8)+" "+I2S(ModuloInteger(i,8))+" hit="+I2S(IntegerTertiaryOp(hit[i],1,0))+" d="+I2S(R2I(SquareRoot((GetUnitX(ring[i])-GetUnitX(centre[i/8]))*(GetUnitX(ring[i])-GetUnitX(centre[i/8]))+(GetUnitY(ring[i])-GetUnitY(centre[i/8]))*(GetUnitY(ring[i])-GetUnitY(centre[i/8]))))))
        endif
        set i=i+1
    endloop
endfunction
function Next takes nothing returns nothing
    local integer s=0
    if round>=0 then
        call Report()
    endif
    call Wipe()
    set round=round+1
    if round>=4 then
        call PreloadGenClear()
        call PreloadGenStart()
        loop
            exitwhen s>=nline
            call Preload(lines[s])
            set s=s+1
        endloop
        call Preload("PROBE done S end")
        call PreloadGenEnd("hx_geo.txt")
        return
    endif
    if round==0 then
        set caster[0]=CreateUnit(Player(0),'Hmkg',AX(0),0,0)
        call SetHeroLevel(caster[0],10,false)
        call SelectHeroSkill(caster[0],'AHtc')
        call UnitRemoveAbility(caster[0],'Aatk')
        call BlzSetUnitMaxMana(caster[0],1000)
        call SetUnitState(caster[0],UNIT_STATE_MANA,1000)
        call Ring(0,AX(0)+0,300,false)
        set centre[0]=caster[0]
        set caster[1]=CreateUnit(Player(0),'Otch',AX(1),0,0)
        call SetHeroLevel(caster[1],10,false)
        call SelectHeroSkill(caster[1],'AOws')
        call UnitRemoveAbility(caster[1],'Aatk')
        call BlzSetUnitMaxMana(caster[1],1000)
        call SetUnitState(caster[1],UNIT_STATE_MANA,1000)
        call Ring(1,AX(1)+0,250,false)
        set centre[1]=caster[1]
        set caster[2]=CreateUnit(Player(0),'Hamg',AX(2),0,0)
        call SetHeroLevel(caster[2],10,false)
        call SelectHeroSkill(caster[2],'AHbz')
        call UnitRemoveAbility(caster[2],'Aatk')
        call BlzSetUnitMaxMana(caster[2],1000)
        call SetUnitState(caster[2],UNIT_STATE_MANA,1000)
        call Ring(2,AX(2)+450,200,false)
        set centre[2]=CreateUnit(Player(PLAYER_NEUTRAL_PASSIVE),'nshe',AX(2)+450,0,0)
        call ShowUnit(centre[2],false)
        set caster[3]=CreateUnit(Player(0),'Ewar',AX(3),0,0)
        call SetHeroLevel(caster[3],10,false)
        call SelectHeroSkill(caster[3],'AEfk')
        call UnitRemoveAbility(caster[3],'Aatk')
        call BlzSetUnitMaxMana(caster[3],1000)
        call SetUnitState(caster[3],UNIT_STATE_MANA,1000)
        call Ring(3,AX(3)+0,400,false)
        set centre[3]=caster[3]
    endif
    if round==1 then
        set caster[0]=CreateUnit(Player(0),'Hblm',AX(0),0,0)
        call SetHeroLevel(caster[0],10,false)
        call SelectHeroSkill(caster[0],'AHfs')
        call UnitRemoveAbility(caster[0],'Aatk')
        call BlzSetUnitMaxMana(caster[0],1000)
        call SetUnitState(caster[0],UNIT_STATE_MANA,1000)
        call Ring(0,AX(0)+450,200,false)
        set centre[0]=CreateUnit(Player(PLAYER_NEUTRAL_PASSIVE),'nshe',AX(0)+450,0,0)
        call ShowUnit(centre[0],false)
        set caster[1]=CreateUnit(Player(0),'Ulic',AX(1),0,0)
        call SetHeroLevel(caster[1],10,false)
        call SelectHeroSkill(caster[1],'AUfn')
        call UnitRemoveAbility(caster[1],'Aatk')
        call BlzSetUnitMaxMana(caster[1],1000)
        call SetUnitState(caster[1],UNIT_STATE_MANA,1000)
        call Ring(1,AX(1)+450,200,false)
        set centre[1]=CreateUnit(Player(PLAYER_NEUTRAL_AGGRESSIVE),'hfoo',AX(1)+450,0,0)
        call UnitRemoveAbility(centre[1],'Aatk')
        call BlzSetUnitMaxHP(centre[1],2000)
        call SetWidgetLife(centre[1],2000)
        set caster[2]=CreateUnit(Player(0),'Nplh',AX(2),0,0)
        call SetHeroLevel(caster[2],10,false)
        call SelectHeroSkill(caster[2],'ANrf')
        call UnitRemoveAbility(caster[2],'Aatk')
        call BlzSetUnitMaxMana(caster[2],1000)
        call SetUnitState(caster[2],UNIT_STATE_MANA,1000)
        call Ring(2,AX(2)+450,200,false)
        set centre[2]=CreateUnit(Player(PLAYER_NEUTRAL_PASSIVE),'nshe',AX(2)+450,0,0)
        call ShowUnit(centre[2],false)
        set caster[3]=CreateUnit(Player(0),'Ntin',AX(3),0,0)
        call SetHeroLevel(caster[3],10,false)
        call SelectHeroSkill(caster[3],'ANcs')
        call UnitRemoveAbility(caster[3],'Aatk')
        call BlzSetUnitMaxMana(caster[3],1000)
        call SetUnitState(caster[3],UNIT_STATE_MANA,1000)
        call Ring(3,AX(3)+450,200,false)
        set centre[3]=CreateUnit(Player(PLAYER_NEUTRAL_PASSIVE),'nshe',AX(3)+450,0,0)
        call ShowUnit(centre[3],false)
    endif
    if round==2 then
        set caster[0]=CreateUnit(Player(0),'Nfir',AX(0),0,0)
        call SetHeroLevel(caster[0],10,false)
        call SelectHeroSkill(caster[0],'ANvc')
        call UnitRemoveAbility(caster[0],'Aatk')
        call BlzSetUnitMaxMana(caster[0],1000)
        call SetUnitState(caster[0],UNIT_STATE_MANA,1000)
        call Ring(0,AX(0)+600,500,false)
        set centre[0]=CreateUnit(Player(PLAYER_NEUTRAL_PASSIVE),'nshe',AX(0)+600,0,0)
        call ShowUnit(centre[0],false)
        set caster[1]=CreateUnit(Player(0),'Udre',AX(1),0,0)
        call SetHeroLevel(caster[1],10,false)
        call SelectHeroSkill(caster[1],'AUin')
        call UnitRemoveAbility(caster[1],'Aatk')
        call BlzSetUnitMaxMana(caster[1],1000)
        call SetUnitState(caster[1],UNIT_STATE_MANA,1000)
        call Ring(1,AX(1)+450,250,false)
        set centre[1]=CreateUnit(Player(PLAYER_NEUTRAL_PASSIVE),'nshe',AX(1)+450,0,0)
        call ShowUnit(centre[1],false)
        set caster[2]=CreateUnit(Player(0),'Ulic',AX(2),0,0)
        call SetHeroLevel(caster[2],10,false)
        call SelectHeroSkill(caster[2],'AUdd')
        call UnitRemoveAbility(caster[2],'Aatk')
        call BlzSetUnitMaxMana(caster[2],1000)
        call SetUnitState(caster[2],UNIT_STATE_MANA,1000)
        call Ring(2,AX(2)+450,300,false)
        set centre[2]=CreateUnit(Player(PLAYER_NEUTRAL_PASSIVE),'nshe',AX(2)+450,0,0)
        call ShowUnit(centre[2],false)
        set caster[3]=CreateUnit(Player(0),'Nalc',AX(3),0,0)
        call SetHeroLevel(caster[3],10,false)
        call SelectHeroSkill(caster[3],'ANhs')
        call UnitRemoveAbility(caster[3],'Aatk')
        call BlzSetUnitMaxMana(caster[3],1000)
        call SetUnitState(caster[3],UNIT_STATE_MANA,1000)
        call Ring(3,AX(3)+450,250,true)
        set centre[3]=CreateUnit(Player(PLAYER_NEUTRAL_PASSIVE),'nshe',AX(3)+450,0,0)
        call ShowUnit(centre[3],false)
    endif
    if round==3 then
        set caster[0]=CreateUnit(Player(0),'Hamg',AX(0),0,0)
        call SetHeroLevel(caster[0],10,false)
        call SelectHeroSkill(caster[0],'AHbz')
        call UnitRemoveAbility(caster[0],'Aatk')
        call BlzSetUnitMaxMana(caster[0],1000)
        call SetUnitState(caster[0],UNIT_STATE_MANA,1000)
        call Ring(0,AX(0)+450,200,true)
        set centre[0]=CreateUnit(Player(PLAYER_NEUTRAL_PASSIVE),'nshe',AX(0)+450,0,0)
        call ShowUnit(centre[0],false)
        set caster[1]=CreateUnit(Player(0),'Hblm',AX(1),0,0)
        call SetHeroLevel(caster[1],10,false)
        call SelectHeroSkill(caster[1],'AHfs')
        call UnitRemoveAbility(caster[1],'Aatk')
        call BlzSetUnitMaxMana(caster[1],1000)
        call SetUnitState(caster[1],UNIT_STATE_MANA,1000)
        call Ring(1,AX(1)+450,200,true)
        set centre[1]=CreateUnit(Player(PLAYER_NEUTRAL_PASSIVE),'nshe',AX(1)+450,0,0)
        call ShowUnit(centre[1],false)
        set caster[2]=CreateUnit(Player(0),'Nplh',AX(2),0,0)
        call SetHeroLevel(caster[2],10,false)
        call SelectHeroSkill(caster[2],'ANrf')
        call UnitRemoveAbility(caster[2],'Aatk')
        call BlzSetUnitMaxMana(caster[2],1000)
        call SetUnitState(caster[2],UNIT_STATE_MANA,1000)
        call Ring(2,AX(2)+450,200,true)
        set centre[2]=CreateUnit(Player(PLAYER_NEUTRAL_PASSIVE),'nshe',AX(2)+450,0,0)
        call ShowUnit(centre[2],false)
        set caster[3]=CreateUnit(Player(0),'Ulic',AX(3),0,0)
        call SetHeroLevel(caster[3],10,false)
        call SelectHeroSkill(caster[3],'AUdd')
        call UnitRemoveAbility(caster[3],'Aatk')
        call BlzSetUnitMaxMana(caster[3],1000)
        call SetUnitState(caster[3],UNIT_STATE_MANA,1000)
        call Ring(3,AX(3)+450,300,true)
        set centre[3]=CreateUnit(Player(PLAYER_NEUTRAL_PASSIVE),'nshe',AX(3)+450,0,0)
        call ShowUnit(centre[3],false)
    endif
    call TimerStart(CreateTimer(),2.0,false,function Fire)
    call TimerStart(GetExpiredTimer(),9.0,false,function Next)
endfunction
function main takes nothing returns nothing
    call InitBlizzard()
    call SetTimeOfDayScale(0)
    call SetFloatGameState(GAME_STATE_TIME_OF_DAY,12)
    call FogEnable(false)
    call FogMaskEnable(false)
    call TimerStart(clock,100000,false,null)
    call TriggerAddAction(dmg,function OnDmg)
    call TimerStart(CreateTimer(),0.1,true,function OnHeal)
    call TimerStart(CreateTimer(),1.0,false,function Next)
endfunction
function config takes nothing returns nothing
    call SetPlayers(1)
    call SetTeams(1)
    call SetGamePlacement(MAP_PLACEMENT_TEAMS_TOGETHER)
    call DefineStartLocation(0, 0.0, -1500.0)
    call SetPlayerStartLocation(Player(0), 0)
    call SetPlayerColor(Player(0), ConvertPlayerColor(0))
    call SetPlayerRacePreference(Player(0), RACE_PREF_HUMAN)
    call SetPlayerRaceSelectable(Player(0), true)
    call SetPlayerController(Player(0), MAP_CONTROL_USER)
    call SetPlayerTeam(Player(0), 0)
    call SetPlayerSlotAvailable(Player(0), MAP_CONTROL_USER)
    call InitGenericPlayerSlots()
endfunction
