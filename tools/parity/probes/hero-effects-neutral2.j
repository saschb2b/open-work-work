// round 0: ANsg Nbst summongrizzly buffs 0=BNsg 1=BPSE 2=BSTN
// round 1: ANsq Nbst summonquillbeast buffs 0=BNsq 1=BPSE 2=BSTN
// round 2: ANsw Nbst summonwareagle buffs 0=BNsw 1=BPSE 2=BSTN
// round 3: ANst Nbst stampede buffs 0=BNst 1=BPSE 2=BSTN
// round 4: ANhs Nalc healingspray buffs 0=BNhs 1=BPSE 2=BSTN
// round 5: ANab Nalc acidbomb buffs 0=BNab 1=BPSE 2=BSTN
// round 6: ANcr Nalc chemicalrage buffs 0=BNcr 1=BPSE 2=BSTN
// round 7: ANtm Nalc transmute buffs 0=BNtm 1=BPSE 2=BSTN
// round 8: ANsy Ntin summonfactory buffs 0=BNfy 1=BNcg 2=BPSE 3=BSTN
// round 9: ANcs Ntin clusterrockets buffs 0=BNcs 1=BPSE 2=BSTN
// round 10: ANrg Ntin robogoblin buffs 0=BPSE 1=BSTN
// round 11: ANia Nfir incineratearrow buffs 0=BNic 1=BPSE 2=BSTN
// round 12: ANso Nfir soulburn buffs 0=BNso 1=BPSE 2=BSTN
// round 13: ANlm Nfir lavamonster buffs 0=BNlm 1=BPSE 2=BSTN
// round 14: ANvc Nfir volcano buffs 0=BNvc 1=BNva 2=BPSE 3=BSTN
globals
    timer clock=CreateTimer()
    string array lines
    integer nline=0
    integer round=-1
    integer nround=0
    integer array r_hero
    integer array r_code
    string array r_order
    string array r_shape
    string array r_target
    real array r_secs
    integer array r_buff
    integer array r_nbuff
    integer array r_lvl
    unit array au
    integer array nsum
    unit array caster
    real array mana0
    real t0=0
    real array pl
    real array pm
    real array px
    real array py
    integer array pmask
    integer array pown
    boolean array palive
    boolean array pstun
    boolean array pinv
    boolean array phid
    real array pspd
    real array parm
    real array dsum
    integer array dcnt
    real array dfirst
    real array dlast
    real array hsum
    integer array hcnt
    real array hfirst
    integer array cbuf
    boolean polling=false
    destructable array trees
    integer ntree=0
    string array kname
    trigger dmgtrig=CreateTrigger()
    integer dmgcap=3
    integer array r_setup
    boolean array r_heroatk
    boolean bare=false
    boolean edge=false
    integer array natk
endglobals
function T takes nothing returns string
    return R2SW(TimerGetElapsed(clock)-t0,1,2)
endfunction
function L takes string m returns nothing
    if nline<8100 then
        set lines[nline]="PROBE "+I2S(round)+" "+m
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
function AX takes integer s returns real
    return -2400.0+1600.0*s
endfunction
function Key takes unit u returns integer
    return GetUnitUserData(u)-1
endfunction
function KN takes integer i returns string
    local integer k=ModuloInteger(i,16)
    if k<10 then
        return I2S(i/16)+kname[k]
    endif
    return I2S(i/16)+"S"+I2S(k-10)
endfunction
function Dmg takes nothing returns nothing
    local integer i=Key(GetTriggerUnit())
    local real d=GetEventDamage()
    local unit src=GetEventDamageSource()
    if i<0 or not polling then
        return
    endif
    if dcnt[i]<dmgcap then
        call L("dmg "+KN(i)+" "+R2SW(d,1,2)+" t="+T()+" src="+GetUnitName(src))
    endif
    if dcnt[i]==0 then
        set dfirst[i]=TimerGetElapsed(clock)-t0
    endif
    set dlast[i]=TimerGetElapsed(clock)-t0
    set dcnt[i]=dcnt[i]+1
    set dsum[i]=dsum[i]+d
endfunction
function Track takes unit u,integer i returns nothing
    set au[i]=u
    call SetUnitUserData(u,i+1)
    call TriggerRegisterUnitEvent(dmgtrig,u,EVENT_UNIT_DAMAGED)
    set pl[i]=GetWidgetLife(u)
    set pm[i]=GetUnitState(u,UNIT_STATE_MANA)
    set px[i]=GetUnitX(u)
    set py[i]=GetUnitY(u)
    set pmask[i]=0
    set pown[i]=GetPlayerId(GetOwningPlayer(u))
    set palive[i]=GetWidgetLife(u)>0.405
    set pstun[i]=false
    set pinv[i]=false
    set phid[i]=false
    set pspd[i]=GetUnitMoveSpeed(u)
    set parm[i]=BlzGetUnitArmor(u)
    set dsum[i]=0
    set dcnt[i]=0
    set hsum[i]=0
    set hcnt[i]=0
endfunction
function Area takes unit u returns integer
    local integer s=0
    loop
        exitwhen s>=4
        if caster[s]==u then
            return s
        endif
        set s=s+1
    endloop
    if GetUnitUserData(u)>0 then
        return Key(u)/16
    endif
    return -1
endfunction
function Spell takes nothing returns nothing
    local integer s=Area(GetTriggerUnit())
    local eventid e=GetTriggerEventId()
    local string n="effect"
    local unit tg=GetSpellTargetUnit()
    local string tn="-"
    if s<0 or GetTriggerUnit()!=caster[s] then
        return
    endif
    if e==EVENT_PLAYER_UNIT_SPELL_CHANNEL then
        set n="channel"
    elseif e==EVENT_PLAYER_UNIT_SPELL_CAST then
        set n="cast"
    elseif e==EVENT_PLAYER_UNIT_SPELL_ENDCAST then
        set n="endcast"
    elseif e==EVENT_PLAYER_UNIT_SPELL_FINISH then
        set n="finish"
    endif
    if tg!=null and GetUnitUserData(tg)>0 then
        set tn=KN(Key(tg))
    elseif tg!=null then
        set tn=GetUnitName(tg)
    endif
    call L("ev "+I2S(s)+" "+n+" t="+T()+" "+GetObjectName(GetSpellAbilityId())+" tgt="+tn+" mana="+I2S(R2I(mana0[s]-GetUnitState(caster[s],UNIT_STATE_MANA)+0.5))+" cd="+R2SW(BlzGetUnitAbilityCooldownRemaining(caster[s],r_code[round]),1,1))
endfunction
function Sum takes nothing returns nothing
    local unit u=GetSummonedUnit()
    local integer s=Area(GetSummoningUnit())
    local integer i
    if s<0 or nsum[s]>=6 then
        call L("summon? "+GetUnitName(u)+" by "+GetUnitName(GetSummoningUnit()))
        return
    endif
    set i=s*16+10+nsum[s]
    set nsum[s]=nsum[s]+1
    call Track(u,i)
    call L("sum "+KN(i)+" t="+T()+" "+GetUnitName(u)+" hp="+I2S(R2I(GetUnitState(u,UNIT_STATE_MAX_LIFE)))+" mp="+I2S(R2I(GetUnitState(u,UNIT_STATE_MAX_MANA)))+" arm="+R2SW(BlzGetUnitArmor(u),1,1)+" dmg="+I2S(BlzGetUnitBaseDamage(u,0))+"+"+I2S(BlzGetUnitDiceNumber(u,0))+"d"+I2S(BlzGetUnitDiceSides(u,0))+" cd="+R2SW(BlzGetUnitAttackCooldown(u,0),1,2)+" spd="+I2S(R2I(GetUnitMoveSpeed(u)))+" lvl="+I2S(GetUnitLevel(u))+" by="+GetUnitName(GetSummoningUnit()))
endfunction
function Poll takes nothing returns nothing
    local integer i=0
    local integer b
    local integer m
    local real v
    local unit u
    local string tt
    if not polling then
        return
    endif
    set tt=T()
    loop
        exitwhen i>=64
        set u=au[i]
        if u!=null and GetUnitTypeId(u)!=0 then
            set v=GetWidgetLife(u)
            if (v>0.405)!=palive[i] then
                set palive[i]=v>0.405
                if palive[i] then
                    call L("alive "+KN(i)+" t="+tt)
                else
                    call L("dead "+KN(i)+" t="+tt)
                endif
            endif
            if v>pl[i]+1.5 then
                if hcnt[i]==0 then
                    set hfirst[i]=TimerGetElapsed(clock)-t0
                endif
                set hcnt[i]=hcnt[i]+1
                set hsum[i]=hsum[i]+v-pl[i]
            endif
            set pl[i]=v
            set v=GetUnitState(u,UNIT_STATE_MANA)
            if ModuloInteger(i,16)==1 or ModuloInteger(i,16)==7 or ModuloInteger(i,16)==10 then
                if v<pm[i]-2 or v>pm[i]+5 then
                    call L("mana "+KN(i)+" "+R2SW(v-pm[i],1,1)+" t="+tt)
                endif
            endif
            set pm[i]=v
            set m=0
            set b=0
            loop
                exitwhen b>=r_nbuff[round]
                if GetUnitAbilityLevel(u,r_buff[round*8+b])>0 then
                    set m=m+R2I(Pow(2,b))
                    if ModuloInteger(pmask[i]/R2I(Pow(2,b)),2)==0 then
                        call L("buff+ "+KN(i)+" "+I2S(b)+" t="+tt)
                    endif
                elseif ModuloInteger(pmask[i]/R2I(Pow(2,b)),2)==1 then
                    call L("buff- "+KN(i)+" "+I2S(b)+" t="+tt)
                endif
                set b=b+1
            endloop
            set pmask[i]=m
            if IsUnitType(u,UNIT_TYPE_STUNNED)!=pstun[i] then
                set pstun[i]=not pstun[i]
                call L("stun "+KN(i)+" "+I2S(IntegerTertiaryOp(pstun[i],1,0))+" t="+tt)
            endif
            if BlzIsUnitInvulnerable(u)!=pinv[i] then
                set pinv[i]=not pinv[i]
                call L("invul "+KN(i)+" "+I2S(IntegerTertiaryOp(pinv[i],1,0))+" t="+tt)
            endif
            if IsUnitHidden(u)!=phid[i] then
                set phid[i]=not phid[i]
                call L("hidden "+KN(i)+" "+I2S(IntegerTertiaryOp(phid[i],1,0))+" t="+tt)
            endif
            if GetPlayerId(GetOwningPlayer(u))!=pown[i] then
                set pown[i]=GetPlayerId(GetOwningPlayer(u))
                call L("owner "+KN(i)+" "+I2S(pown[i])+" t="+tt)
            endif
            set v=GetUnitMoveSpeed(u)
            if RAbsBJ(v-pspd[i])>1 then
                call L("speed "+KN(i)+" "+I2S(R2I(v))+" t="+tt)
                set pspd[i]=v
            endif
            set v=BlzGetUnitArmor(u)
            if RAbsBJ(v-parm[i])>0.05 then
                call L("armor "+KN(i)+" "+R2SW(v,1,1)+" t="+tt)
                set parm[i]=v
            endif
            set v=SquareRoot((GetUnitX(u)-px[i])*(GetUnitX(u)-px[i])+(GetUnitY(u)-py[i])*(GetUnitY(u)-py[i]))
            if v>60 and ModuloInteger(i,16)<10 then
                call L("move "+KN(i)+" "+I2S(R2I(GetUnitX(u)-AX(i/16)))+","+I2S(R2I(GetUnitY(u)))+" t="+tt)
                set px[i]=GetUnitX(u)
                set py[i]=GetUnitY(u)
            endif
        endif
        set i=i+1
    endloop
endfunction
function Report takes nothing returns nothing
    local integer i=0
    local integer s
    local group g=CreateGroup()
    local unit u
    set polling=false
    loop
        exitwhen i>=64
        if au[i]!=null then
            if dcnt[i]>0 then
                call L("dsum "+KN(i)+" n="+I2S(dcnt[i])+" sum="+R2SW(dsum[i],1,1)+" first="+R2SW(dfirst[i],1,2)+" last="+R2SW(dlast[i],1,2))
            endif
            if hcnt[i]>0 then
                call L("hsum "+KN(i)+" n="+I2S(hcnt[i])+" sum="+I2S(R2I(hsum[i]+0.5))+" first="+R2SW(hfirst[i],1,2))
            endif
            if GetUnitTypeId(au[i])!=0 then
                call L("end "+KN(i)+" hp="+I2S(R2I(GetWidgetLife(au[i])+0.5))+" mp="+I2S(R2I(GetUnitState(au[i],UNIT_STATE_MANA)+0.5)))
            endif
        endif
        set i=i+1
    endloop
    set s=0
    loop
        exitwhen s>=4
        if natk[s]>0 then
            call L("atks "+I2S(s)+" n="+I2S(natk[s]))
        endif
        set natk[s]=0
        call L("caster "+I2S(s)+" mana="+I2S(R2I(mana0[s]-GetUnitState(caster[s],UNIT_STATE_MANA)+0.5))+" cd="+R2SW(BlzGetUnitAbilityCooldownRemaining(caster[s],r_code[round]),1,1)+" cur="+OrderId2String(GetUnitCurrentOrder(caster[s]))+" pos="+I2S(R2I(GetUnitX(caster[s])-AX(s)))+","+I2S(R2I(GetUnitY(caster[s]))))
        call GroupEnumUnitsInRange(g,AX(s)+200,0,700,null)
        loop
            set u=FirstOfGroup(g)
            exitwhen u==null
            call GroupRemoveUnit(g,u)
            if GetUnitUserData(u)==0 and u!=caster[s] then
                call L("extra "+I2S(s)+" "+GetUnitName(u)+" hp="+I2S(R2I(GetWidgetLife(u)+0.5))+"/"+I2S(R2I(GetUnitState(u,UNIT_STATE_MAX_LIFE)))+" own="+I2S(GetPlayerId(GetOwningPlayer(u)))+" pos="+I2S(R2I(GetUnitX(u)-AX(s)))+","+I2S(R2I(GetUnitY(u))))
            endif
        endloop
        set s=s+1
    endloop
    call DestroyGroup(g)
endfunction
function Atk takes nothing returns nothing
    local integer s=Area(GetTriggerUnit())
    if s>=0 and GetTriggerUnit()==caster[s] then
        set natk[s]=natk[s]+1
    endif
endfunction
function Put takes integer p,integer t,integer i,real x,real y,real life returns unit
    local unit u
    if p==1 then
        set u=CreateUnit(Player(PLAYER_NEUTRAL_AGGRESSIVE),t,x,y,0)
    else
        set u=CreateUnit(Player(p),t,x,y,0)
    endif
    call BlzSetUnitMaxHP(u,2000)
    call SetWidgetLife(u,life)
    call BlzSetUnitArmor(u,0)
    if not bare then
        call UnitRemoveAbility(u,'Aatk')
    endif
    if t=='Hamg' then
        call SetHeroLevel(u,5,false)
        call BlzSetUnitMaxHP(u,2000)
        call SetWidgetLife(u,life)
        call BlzSetUnitArmor(u,0)
        call SetUnitState(u,UNIT_STATE_MANA,100)
    endif
    call IssueImmediateOrder(u,"holdposition")
    if i>=0 then
        call Track(u,i)
    endif
    return u
endfunction
function Setup takes integer s returns nothing
    local real x=AX(s)
    local unit c=caster[s]
    set dmgcap=3
endfunction
function Go takes integer s returns nothing
    local real x=AX(s)
    local unit c=caster[s]
endfunction
function Plan takes nothing returns nothing
    set r_hero[0]='Nbst'
    set r_code[0]='ANsg'
    set r_order[0]="summongrizzly"
    set r_shape[0]="none"
    set r_target[0]="self"
    set r_secs[0]=62
    set r_buff[0]='BNsg'
    set r_buff[1]='BPSE'
    set r_buff[2]='BSTN'
    set r_nbuff[0]=3
    set r_lvl[0]=1
    set r_lvl[1]=2
    set r_lvl[2]=3
    set r_lvl[3]=3
    set r_hero[1]='Nbst'
    set r_code[1]='ANsq'
    set r_order[1]="summonquillbeast"
    set r_shape[1]="none"
    set r_target[1]="self"
    set r_secs[1]=62
    set r_buff[8]='BNsq'
    set r_buff[9]='BPSE'
    set r_buff[10]='BSTN'
    set r_nbuff[1]=3
    set r_lvl[4]=1
    set r_lvl[5]=2
    set r_lvl[6]=3
    set r_lvl[7]=3
    set r_hero[2]='Nbst'
    set r_code[2]='ANsw'
    set r_order[2]="summonwareagle"
    set r_shape[2]="none"
    set r_target[2]="self"
    set r_secs[2]=62
    set r_buff[16]='BNsw'
    set r_buff[17]='BPSE'
    set r_buff[18]='BSTN'
    set r_nbuff[2]=3
    set r_lvl[8]=1
    set r_lvl[9]=2
    set r_lvl[10]=3
    set r_lvl[11]=3
    set r_hero[3]='Nbst'
    set r_code[3]='ANst'
    set r_order[3]="stampede"
    set r_shape[3]="point"
    set r_target[3]="enemy"
    set r_secs[3]=32
    set r_buff[24]='BNst'
    set r_buff[25]='BPSE'
    set r_buff[26]='BSTN'
    set r_nbuff[3]=3
    set r_lvl[12]=1
    set r_lvl[13]=1
    set r_lvl[14]=1
    set r_lvl[15]=1
    set r_hero[4]='Nalc'
    set r_code[4]='ANhs'
    set r_order[4]="healingspray"
    set r_shape[4]="point"
    set r_target[4]="friend"
    set r_secs[4]=10
    set r_buff[32]='BNhs'
    set r_buff[33]='BPSE'
    set r_buff[34]='BSTN'
    set r_nbuff[4]=3
    set r_lvl[16]=1
    set r_lvl[17]=2
    set r_lvl[18]=3
    set r_lvl[19]=3
    set r_hero[5]='Nalc'
    set r_code[5]='ANab'
    set r_order[5]="acidbomb"
    set r_shape[5]="unit"
    set r_target[5]="enemy"
    set r_secs[5]=17
    set r_buff[40]='BNab'
    set r_buff[41]='BPSE'
    set r_buff[42]='BSTN'
    set r_nbuff[5]=3
    set r_lvl[20]=1
    set r_lvl[21]=2
    set r_lvl[22]=3
    set r_lvl[23]=3
    set r_hero[6]='Nalc'
    set r_code[6]='ANcr'
    set r_order[6]="chemicalrage"
    set r_shape[6]="none"
    set r_target[6]="self"
    set r_secs[6]=17
    set r_buff[48]='BNcr'
    set r_buff[49]='BPSE'
    set r_buff[50]='BSTN'
    set r_nbuff[6]=3
    set r_lvl[24]=1
    set r_lvl[25]=2
    set r_lvl[26]=3
    set r_lvl[27]=3
    set r_hero[7]='Nalc'
    set r_code[7]='ANtm'
    set r_order[7]="transmute"
    set r_shape[7]="unit"
    set r_target[7]="enemy"
    set r_secs[7]=6
    set r_buff[56]='BNtm'
    set r_buff[57]='BPSE'
    set r_buff[58]='BSTN'
    set r_nbuff[7]=3
    set r_lvl[28]=1
    set r_lvl[29]=1
    set r_lvl[30]=1
    set r_lvl[31]=1
    set r_hero[8]='Ntin'
    set r_code[8]='ANsy'
    set r_order[8]="summonfactory"
    set r_shape[8]="point"
    set r_target[8]="ground"
    set r_secs[8]=42
    set r_buff[64]='BNfy'
    set r_buff[65]='BNcg'
    set r_buff[66]='BPSE'
    set r_buff[67]='BSTN'
    set r_nbuff[8]=4
    set r_lvl[32]=1
    set r_lvl[33]=2
    set r_lvl[34]=3
    set r_lvl[35]=3
    set r_hero[9]='Ntin'
    set r_code[9]='ANcs'
    set r_order[9]="clusterrockets"
    set r_shape[9]="point"
    set r_target[9]="enemy"
    set r_secs[9]=6
    set r_buff[72]='BNcs'
    set r_buff[73]='BPSE'
    set r_buff[74]='BSTN'
    set r_nbuff[9]=3
    set r_lvl[36]=1
    set r_lvl[37]=2
    set r_lvl[38]=3
    set r_lvl[39]=3
    set r_hero[10]='Ntin'
    set r_code[10]='ANrg'
    set r_order[10]="robogoblin"
    set r_shape[10]="none"
    set r_target[10]="self"
    set r_secs[10]=6
    set r_buff[80]='BPSE'
    set r_buff[81]='BSTN'
    set r_nbuff[10]=2
    set r_lvl[40]=1
    set r_lvl[41]=1
    set r_lvl[42]=1
    set r_lvl[43]=1
    set r_hero[11]='Nfir'
    set r_code[11]='ANia'
    set r_order[11]="incineratearrow"
    set r_shape[11]="unit"
    set r_target[11]="enemy"
    set r_secs[11]=7
    set r_buff[88]='BNic'
    set r_buff[89]='BPSE'
    set r_buff[90]='BSTN'
    set r_nbuff[11]=3
    set r_lvl[44]=1
    set r_lvl[45]=2
    set r_lvl[46]=3
    set r_lvl[47]=3
    set r_hero[12]='Nfir'
    set r_code[12]='ANso'
    set r_order[12]="soulburn"
    set r_shape[12]="unit"
    set r_target[12]="enemy"
    set r_secs[12]=22
    set r_buff[96]='BNso'
    set r_buff[97]='BPSE'
    set r_buff[98]='BSTN'
    set r_nbuff[12]=3
    set r_lvl[48]=1
    set r_lvl[49]=2
    set r_lvl[50]=3
    set r_lvl[51]=3
    set r_hero[13]='Nfir'
    set r_code[13]='ANlm'
    set r_order[13]="lavamonster"
    set r_shape[13]="none"
    set r_target[13]="self"
    set r_secs[13]=62
    set r_buff[104]='BNlm'
    set r_buff[105]='BPSE'
    set r_buff[106]='BSTN'
    set r_nbuff[13]=3
    set r_lvl[52]=1
    set r_lvl[53]=2
    set r_lvl[54]=3
    set r_lvl[55]=3
    set r_hero[14]='Nfir'
    set r_code[14]='ANvc'
    set r_order[14]="volcano"
    set r_shape[14]="point"
    set r_target[14]="enemy"
    set r_secs[14]=15
    set r_buff[112]='BNvc'
    set r_buff[113]='BNva'
    set r_buff[114]='BPSE'
    set r_buff[115]='BSTN'
    set r_nbuff[14]=4
    set r_lvl[56]=1
    set r_lvl[57]=1
    set r_lvl[58]=1
    set r_lvl[59]=1
    set nround=15
endfunction
function Aim takes integer s returns boolean
    local unit c=caster[s]
    local real x=AX(s)
    local string sh=r_shape[round]
    local string tg=r_target[round]
    local string o=r_order[round]
    local unit t=au[s*16+0]
    if o=="-" then
        return true
    endif
    if tg=="friend" or tg=="own" then
        set t=au[s*16+6]
    elseif tg=="self" then
        set t=c
    endif
    if edge and sh=="unit" then
        if s==0 then
            set t=au[0]
        elseif s==1 then
            set t=au[16+2]
        elseif s==2 then
            set t=au[32+5]
        else
            set t=au[48+9]
        endif
    elseif s==3 and sh=="unit" then
        if tg=="enemy" then
            set t=au[s*16+3]
        else
            set t=au[s*16+0]
        endif
    endif
    if sh=="none" then
        return IssueImmediateOrder(c,o)
    elseif sh=="unit" then
        return IssueTargetOrder(c,o,t)
    elseif tg=="ground" then
        return IssuePointOrder(c,o,x+400,250)
    elseif tg=="tree" then
        return IssuePointOrder(c,o,x-250,350)
    elseif tg=="friend" then
        return IssuePointOrder(c,o,x+80,150)
    endif
    return IssuePointOrder(c,o,x+250,0)
endfunction
function Fire takes nothing returns nothing
    local integer s=0
    set t0=TimerGetElapsed(clock)
    set polling=true
    loop
        exitwhen s>=4
        set mana0[s]=GetUnitState(caster[s],UNIT_STATE_MANA)
        call Go(s)
        call L("fire "+I2S(s)+" lvl="+I2S(GetUnitAbilityLevel(caster[s],r_code[round]))+" ok="+I2S(IntegerTertiaryOp(Aim(s),1,0))+" cur="+OrderId2String(GetUnitCurrentOrder(caster[s]))+" mana="+I2S(R2I(mana0[s])))
        set s=s+1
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
    loop
        exitwhen ntree<=0
        set ntree=ntree-1
        call RemoveDestructable(trees[ntree])
    endloop
endfunction
function Next takes nothing returns nothing
    local integer s=0
    local integer i
    local integer l
    local real x
    local unit c
    if round>=0 then
        call Report()
    endif
    call Wipe()
    set i=0
    loop
        exitwhen i>=64
        set au[i]=null
        set i=i+1
    endloop
    set round=round+1
    if round>=nround then
        call L("fin")
        set lines[nline]="PROBE done S end"
        set nline=nline+1
        call Flush("hx_neut2.txt")
        return
    endif
    call L("round "+GetObjectName(r_code[round]))
    loop
        exitwhen s>=4
        set x=AX(s)
        set nsum[s]=0
        set c=CreateUnit(Player(0),r_hero[round],x,0,0)
        set caster[s]=c
        call SetHeroLevel(c,10,false)
        set l=r_lvl[round*4+s]
        loop
            exitwhen l<=0
            call SelectHeroSkill(c,r_code[round])
            set l=l-1
        endloop
        if not r_heroatk[round] then
            call UnitRemoveAbility(c,'Aatk')
        endif
        call BlzSetUnitMaxMana(c,1000)
        call SetUnitState(c,UNIT_STATE_MANA,1000)
        call BlzSetUnitArmor(c,0)
        call SetWidgetLife(c,GetUnitState(c,UNIT_STATE_MAX_LIFE)*0.6)
        call Track(c,s*16+7)
        call Put(1,'hfoo',s*16+0,x+200,0,2000)
        call Put(1,'Hamg',s*16+1,x+200,130,2000)
        call Put(1,'hmtt',s*16+2,x+200,-150,2000)
        call UnitAddAbility(Put(1,'hfoo',s*16+3,x+330,70,2000),'ACmi')
        call Put(1,'hgry',s*16+4,x+330,-70,2000)
        call Put(1,'hwtw',s*16+5,x+420,260,2000)
        call Put(0,'hfoo',s*16+6,x+80,150,400)
        call KillUnit(Put(0,'hfoo',s*16+8,x+80,-150,2000))
        call KillUnit(Put(1,'hfoo',s*16+9,x+300,-250,2000))
        set palive[s*16+8]=false
        set palive[s*16+9]=false
        call Setup(s)
        if edge and s==0 then
            call SetUnitInvulnerable(au[0],true)
            set pinv[0]=true
        endif
        if s==3 and r_shape[round]!="unit" and r_setup[round]==0 then
            call SetUnitInvulnerable(au[s*16+0],true)
            set pinv[s*16+0]=true
        endif
        if r_target[round]=="tree" then
            set trees[ntree]=CreateDestructable('LTlt',x-250,350,0,1,0)
            set trees[ntree+1]=CreateDestructable('LTlt',x-180,420,0,1,0)
            set trees[ntree+2]=CreateDestructable('LTlt',x-320,290,0,1,0)
            set trees[ntree+3]=CreateDestructable('LTlt',x-250,480,0,1,0)
            set ntree=ntree+4
        endif
        set s=s+1
    endloop
    call TimerStart(CreateTimer(),3.0,false,function Fire)
    call TimerStart(GetExpiredTimer(),3.0+r_secs[round],false,function Next)
endfunction
function main takes nothing returns nothing
    local trigger t=CreateTrigger()
    local trigger m=CreateTrigger()
    call InitBlizzard()
    call SetTimeOfDayScale(0)
    call SetFloatGameState(GAME_STATE_TIME_OF_DAY,12)
    call FogEnable(false)
    call FogMaskEnable(false)
    call SetPlayerAlliance(Player(0),Player(1),ALLIANCE_PASSIVE,false)
    call SetPlayerAlliance(Player(1),Player(0),ALLIANCE_PASSIVE,false)
    call TimerStart(clock,100000,false,null)
    set kname[0]="Ef"
    set kname[1]="Eh"
    set kname[2]="Em"
    set kname[3]="Ei"
    set kname[4]="Ea"
    set kname[5]="Eb"
    set kname[6]="Af"
    set kname[7]="C"
    set kname[8]="Xo"
    set kname[9]="Xe"
    call TriggerRegisterPlayerUnitEvent(t,Player(0),EVENT_PLAYER_UNIT_SPELL_CHANNEL,null)
    call TriggerRegisterPlayerUnitEvent(t,Player(0),EVENT_PLAYER_UNIT_SPELL_CAST,null)
    call TriggerRegisterPlayerUnitEvent(t,Player(0),EVENT_PLAYER_UNIT_SPELL_EFFECT,null)
    call TriggerRegisterPlayerUnitEvent(t,Player(0),EVENT_PLAYER_UNIT_SPELL_FINISH,null)
    call TriggerRegisterPlayerUnitEvent(t,Player(0),EVENT_PLAYER_UNIT_SPELL_ENDCAST,null)
    call TriggerAddAction(t,function Spell)
    call TriggerRegisterPlayerUnitEvent(m,Player(0),EVENT_PLAYER_UNIT_SUMMON,null)
    call TriggerAddAction(m,function Sum)
    call TriggerAddAction(dmgtrig,function Dmg)
    set t=CreateTrigger()
    call TriggerRegisterPlayerUnitEvent(t,Player(0),EVENT_PLAYER_UNIT_ATTACKED,null)
    call TriggerAddAction(t,function Atk)
    call Plan()
    call TimerStart(CreateTimer(),0.2,true,function Poll)
    call TimerStart(CreateTimer(),1.0,false,function Next)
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
