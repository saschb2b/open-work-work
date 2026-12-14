// round 0: AHhb Hpal holybolt buffs 0=BPSE 1=BSTN
// round 1: AHmt Hamg massteleport buffs 0=BPSE 1=BSTN
// round 2: AHtb Hmkg thunderbolt buffs 0=BPSE 1=BSTN
// round 3: AHbn Hblm banish buffs 0=BHbn 1=BPSE 2=BSTN
// round 4: AHdr Hblm drain buffs 0=Bdcb 1=Bdcl 2=Bdcm 3=Bdtb 4=Bdtl 5=Bdtm 6=Bdbb 7=Bdbl
// round 5: AOcl Ofar chainlightning buffs 0=BPSE 1=BSTN
// round 6: AOhw Oshd healingwave buffs 0=BPSE 1=BSTN
// round 7: AOhx Oshd hex buffs 0=BOhx 1=BPSE 2=BSTN
// round 8: AUdc Udea deathcoil buffs 0=BPSE 1=BSTN
// round 9: AUdp Udea deathpact buffs 0=BPSE 1=BSTN
// round 10: AUsl Udre sleep buffs 0=BUsl 1=BUsp 2=Bust 3=BPSE 4=BSTN
// round 11: AUfn Ulic frostnova buffs 0=Bfro 1=BPSE 2=BSTN
// round 12: AUfu Ulic frostarmor buffs 0=BUfa 1=BPSE 2=BSTN
// round 13: AUdr Ulic darkritual buffs 0=BPSE 1=BSTN
// round 14: AEer Ekee entanglingroots buffs 0=BEer 1=BPSE 2=BSTN
// round 15: AHfa Emoo flamingarrowstarg buffs 0=BPSE 1=BSTN
// round 16: AEmb Edem manaburn buffs 0=BPSE 1=BSTN
// round 17: AEsh Ewar shadowstrike buffs 0=BEsh 1=BPSE 2=BSTN
// round 18: ANdh Npbm drunkenhaze buffs 0=BNdh 1=BPSE 2=BSTN
// round 19: ANba Nbrn blackarrowtarg buffs 0=BNba 1=BNdm 2=BPSE 3=BSTN
// round 20: ANdr Nbrn drain buffs 0=Bdcb 1=Bdcl 2=Bdcm 3=Bdtb 4=Bdtl 5=Bdtm 6=Bdbb 7=Bdbl
// round 21: ANch Nbrn charm buffs 0=BPSE 1=BSTN
// round 22: ANfl Nngs forkedlightning buffs 0=BPSE 1=BSTN
// round 23: ANfa Nngs coldarrowstarg buffs 0=BHca 1=Bcsd 2=BPSE 3=BSTN
// round 24: ANdo Nplh doom buffs 0=BNdo 1=BNdi 2=BPSE 3=BSTN
// round 25: ANab Nalc acidbomb buffs 0=BNab 1=BPSE 2=BSTN
// round 26: ANtm Nalc transmute buffs 0=BNtm 1=BPSE 2=BSTN
// round 27: ANia Nfir incineratearrow buffs 0=BNic 1=BPSE 2=BSTN
// round 28: ANso Nfir soulburn buffs 0=BNso 1=BPSE 2=BSTN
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
    boolean edge=true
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
    set r_hero[0]='Hpal'
    set r_code[0]='AHhb'
    set r_order[0]="holybolt"
    set r_shape[0]="unit"
    set r_target[0]="friend"
    set r_secs[0]=6
    set r_buff[0]='BPSE'
    set r_buff[1]='BSTN'
    set r_nbuff[0]=2
    set r_lvl[0]=1
    set r_lvl[1]=2
    set r_lvl[2]=3
    set r_lvl[3]=3
    set r_hero[1]='Hamg'
    set r_code[1]='AHmt'
    set r_order[1]="massteleport"
    set r_shape[1]="unit"
    set r_target[1]="own"
    set r_secs[1]=8
    set r_buff[8]='BPSE'
    set r_buff[9]='BSTN'
    set r_nbuff[1]=2
    set r_lvl[4]=1
    set r_lvl[5]=1
    set r_lvl[6]=1
    set r_lvl[7]=1
    set r_hero[2]='Hmkg'
    set r_code[2]='AHtb'
    set r_order[2]="thunderbolt"
    set r_shape[2]="unit"
    set r_target[2]="enemy"
    set r_secs[2]=8
    set r_buff[16]='BPSE'
    set r_buff[17]='BSTN'
    set r_nbuff[2]=2
    set r_lvl[8]=1
    set r_lvl[9]=2
    set r_lvl[10]=3
    set r_lvl[11]=3
    set r_hero[3]='Hblm'
    set r_code[3]='AHbn'
    set r_order[3]="banish"
    set r_shape[3]="unit"
    set r_target[3]="enemy"
    set r_secs[3]=8
    set r_buff[24]='BHbn'
    set r_buff[25]='BPSE'
    set r_buff[26]='BSTN'
    set r_nbuff[3]=3
    set r_lvl[12]=1
    set r_lvl[13]=2
    set r_lvl[14]=3
    set r_lvl[15]=3
    set r_hero[4]='Hblm'
    set r_code[4]='AHdr'
    set r_order[4]="drain"
    set r_shape[4]="unit"
    set r_target[4]="enemy"
    set r_secs[4]=8
    set r_buff[32]='Bdcb'
    set r_buff[33]='Bdcl'
    set r_buff[34]='Bdcm'
    set r_buff[35]='Bdtb'
    set r_buff[36]='Bdtl'
    set r_buff[37]='Bdtm'
    set r_buff[38]='Bdbb'
    set r_buff[39]='Bdbl'
    set r_nbuff[4]=8
    set r_lvl[16]=1
    set r_lvl[17]=2
    set r_lvl[18]=3
    set r_lvl[19]=3
    set r_hero[5]='Ofar'
    set r_code[5]='AOcl'
    set r_order[5]="chainlightning"
    set r_shape[5]="unit"
    set r_target[5]="enemy"
    set r_secs[5]=6
    set r_buff[40]='BPSE'
    set r_buff[41]='BSTN'
    set r_nbuff[5]=2
    set r_lvl[20]=1
    set r_lvl[21]=2
    set r_lvl[22]=3
    set r_lvl[23]=3
    set r_hero[6]='Oshd'
    set r_code[6]='AOhw'
    set r_order[6]="healingwave"
    set r_shape[6]="unit"
    set r_target[6]="friend"
    set r_secs[6]=6
    set r_buff[48]='BPSE'
    set r_buff[49]='BSTN'
    set r_nbuff[6]=2
    set r_lvl[24]=1
    set r_lvl[25]=2
    set r_lvl[26]=3
    set r_lvl[27]=3
    set r_hero[7]='Oshd'
    set r_code[7]='AOhx'
    set r_order[7]="hex"
    set r_shape[7]="unit"
    set r_target[7]="enemy"
    set r_secs[7]=8
    set r_buff[56]='BOhx'
    set r_buff[57]='BPSE'
    set r_buff[58]='BSTN'
    set r_nbuff[7]=3
    set r_lvl[28]=1
    set r_lvl[29]=2
    set r_lvl[30]=3
    set r_lvl[31]=3
    set r_hero[8]='Udea'
    set r_code[8]='AUdc'
    set r_order[8]="deathcoil"
    set r_shape[8]="unit"
    set r_target[8]="friend"
    set r_secs[8]=6
    set r_buff[64]='BPSE'
    set r_buff[65]='BSTN'
    set r_nbuff[8]=2
    set r_lvl[32]=1
    set r_lvl[33]=2
    set r_lvl[34]=3
    set r_lvl[35]=3
    set r_hero[9]='Udea'
    set r_code[9]='AUdp'
    set r_order[9]="deathpact"
    set r_shape[9]="unit"
    set r_target[9]="own"
    set r_secs[9]=6
    set r_buff[72]='BPSE'
    set r_buff[73]='BSTN'
    set r_nbuff[9]=2
    set r_lvl[36]=1
    set r_lvl[37]=2
    set r_lvl[38]=3
    set r_lvl[39]=3
    set r_hero[10]='Udre'
    set r_code[10]='AUsl'
    set r_order[10]="sleep"
    set r_shape[10]="unit"
    set r_target[10]="enemy"
    set r_secs[10]=8
    set r_buff[80]='BUsl'
    set r_buff[81]='BUsp'
    set r_buff[82]='Bust'
    set r_buff[83]='BPSE'
    set r_buff[84]='BSTN'
    set r_nbuff[10]=5
    set r_lvl[40]=1
    set r_lvl[41]=2
    set r_lvl[42]=3
    set r_lvl[43]=3
    set r_hero[11]='Ulic'
    set r_code[11]='AUfn'
    set r_order[11]="frostnova"
    set r_shape[11]="unit"
    set r_target[11]="enemy"
    set r_secs[11]=8
    set r_buff[88]='Bfro'
    set r_buff[89]='BPSE'
    set r_buff[90]='BSTN'
    set r_nbuff[11]=3
    set r_lvl[44]=1
    set r_lvl[45]=2
    set r_lvl[46]=3
    set r_lvl[47]=3
    set r_hero[12]='Ulic'
    set r_code[12]='AUfu'
    set r_order[12]="frostarmor"
    set r_shape[12]="unit"
    set r_target[12]="friend"
    set r_secs[12]=8
    set r_buff[96]='BUfa'
    set r_buff[97]='BPSE'
    set r_buff[98]='BSTN'
    set r_nbuff[12]=3
    set r_lvl[48]=1
    set r_lvl[49]=2
    set r_lvl[50]=3
    set r_lvl[51]=3
    set r_hero[13]='Ulic'
    set r_code[13]='AUdr'
    set r_order[13]="darkritual"
    set r_shape[13]="unit"
    set r_target[13]="own"
    set r_secs[13]=6
    set r_buff[104]='BPSE'
    set r_buff[105]='BSTN'
    set r_nbuff[13]=2
    set r_lvl[52]=1
    set r_lvl[53]=2
    set r_lvl[54]=3
    set r_lvl[55]=3
    set r_hero[14]='Ekee'
    set r_code[14]='AEer'
    set r_order[14]="entanglingroots"
    set r_shape[14]="unit"
    set r_target[14]="enemy"
    set r_secs[14]=8
    set r_buff[112]='BEer'
    set r_buff[113]='BPSE'
    set r_buff[114]='BSTN'
    set r_nbuff[14]=3
    set r_lvl[56]=1
    set r_lvl[57]=2
    set r_lvl[58]=3
    set r_lvl[59]=3
    set r_hero[15]='Emoo'
    set r_code[15]='AHfa'
    set r_order[15]="flamingarrowstarg"
    set r_shape[15]="unit"
    set r_target[15]="enemy"
    set r_secs[15]=6
    set r_buff[120]='BPSE'
    set r_buff[121]='BSTN'
    set r_nbuff[15]=2
    set r_lvl[60]=1
    set r_lvl[61]=2
    set r_lvl[62]=3
    set r_lvl[63]=3
    set r_hero[16]='Edem'
    set r_code[16]='AEmb'
    set r_order[16]="manaburn"
    set r_shape[16]="unit"
    set r_target[16]="enemy"
    set r_secs[16]=6
    set r_buff[128]='BPSE'
    set r_buff[129]='BSTN'
    set r_nbuff[16]=2
    set r_lvl[64]=1
    set r_lvl[65]=2
    set r_lvl[66]=3
    set r_lvl[67]=3
    set r_hero[17]='Ewar'
    set r_code[17]='AEsh'
    set r_order[17]="shadowstrike"
    set r_shape[17]="unit"
    set r_target[17]="enemy"
    set r_secs[17]=8
    set r_buff[136]='BEsh'
    set r_buff[137]='BPSE'
    set r_buff[138]='BSTN'
    set r_nbuff[17]=3
    set r_lvl[68]=1
    set r_lvl[69]=2
    set r_lvl[70]=3
    set r_lvl[71]=3
    set r_hero[18]='Npbm'
    set r_code[18]='ANdh'
    set r_order[18]="drunkenhaze"
    set r_shape[18]="unit"
    set r_target[18]="enemy"
    set r_secs[18]=8
    set r_buff[144]='BNdh'
    set r_buff[145]='BPSE'
    set r_buff[146]='BSTN'
    set r_nbuff[18]=3
    set r_lvl[72]=1
    set r_lvl[73]=2
    set r_lvl[74]=3
    set r_lvl[75]=3
    set r_hero[19]='Nbrn'
    set r_code[19]='ANba'
    set r_order[19]="blackarrowtarg"
    set r_shape[19]="unit"
    set r_target[19]="enemy"
    set r_secs[19]=6
    set r_buff[152]='BNba'
    set r_buff[153]='BNdm'
    set r_buff[154]='BPSE'
    set r_buff[155]='BSTN'
    set r_nbuff[19]=4
    set r_lvl[76]=1
    set r_lvl[77]=2
    set r_lvl[78]=3
    set r_lvl[79]=3
    set r_hero[20]='Nbrn'
    set r_code[20]='ANdr'
    set r_order[20]="drain"
    set r_shape[20]="unit"
    set r_target[20]="enemy"
    set r_secs[20]=8
    set r_buff[160]='Bdcb'
    set r_buff[161]='Bdcl'
    set r_buff[162]='Bdcm'
    set r_buff[163]='Bdtb'
    set r_buff[164]='Bdtl'
    set r_buff[165]='Bdtm'
    set r_buff[166]='Bdbb'
    set r_buff[167]='Bdbl'
    set r_nbuff[20]=8
    set r_lvl[80]=1
    set r_lvl[81]=2
    set r_lvl[82]=3
    set r_lvl[83]=3
    set r_hero[21]='Nbrn'
    set r_code[21]='ANch'
    set r_order[21]="charm"
    set r_shape[21]="unit"
    set r_target[21]="enemy"
    set r_secs[21]=6
    set r_buff[168]='BPSE'
    set r_buff[169]='BSTN'
    set r_nbuff[21]=2
    set r_lvl[84]=1
    set r_lvl[85]=1
    set r_lvl[86]=1
    set r_lvl[87]=1
    set r_hero[22]='Nngs'
    set r_code[22]='ANfl'
    set r_order[22]="forkedlightning"
    set r_shape[22]="unit"
    set r_target[22]="enemy"
    set r_secs[22]=6
    set r_buff[176]='BPSE'
    set r_buff[177]='BSTN'
    set r_nbuff[22]=2
    set r_lvl[88]=1
    set r_lvl[89]=2
    set r_lvl[90]=3
    set r_lvl[91]=3
    set r_hero[23]='Nngs'
    set r_code[23]='ANfa'
    set r_order[23]="coldarrowstarg"
    set r_shape[23]="unit"
    set r_target[23]="enemy"
    set r_secs[23]=7
    set r_buff[184]='BHca'
    set r_buff[185]='Bcsd'
    set r_buff[186]='BPSE'
    set r_buff[187]='BSTN'
    set r_nbuff[23]=4
    set r_lvl[92]=1
    set r_lvl[93]=2
    set r_lvl[94]=3
    set r_lvl[95]=3
    set r_hero[24]='Nplh'
    set r_code[24]='ANdo'
    set r_order[24]="doom"
    set r_shape[24]="unit"
    set r_target[24]="enemy"
    set r_secs[24]=8
    set r_buff[192]='BNdo'
    set r_buff[193]='BNdi'
    set r_buff[194]='BPSE'
    set r_buff[195]='BSTN'
    set r_nbuff[24]=4
    set r_lvl[96]=1
    set r_lvl[97]=1
    set r_lvl[98]=1
    set r_lvl[99]=1
    set r_hero[25]='Nalc'
    set r_code[25]='ANab'
    set r_order[25]="acidbomb"
    set r_shape[25]="unit"
    set r_target[25]="enemy"
    set r_secs[25]=8
    set r_buff[200]='BNab'
    set r_buff[201]='BPSE'
    set r_buff[202]='BSTN'
    set r_nbuff[25]=3
    set r_lvl[100]=1
    set r_lvl[101]=2
    set r_lvl[102]=3
    set r_lvl[103]=3
    set r_hero[26]='Nalc'
    set r_code[26]='ANtm'
    set r_order[26]="transmute"
    set r_shape[26]="unit"
    set r_target[26]="enemy"
    set r_secs[26]=6
    set r_buff[208]='BNtm'
    set r_buff[209]='BPSE'
    set r_buff[210]='BSTN'
    set r_nbuff[26]=3
    set r_lvl[104]=1
    set r_lvl[105]=1
    set r_lvl[106]=1
    set r_lvl[107]=1
    set r_hero[27]='Nfir'
    set r_code[27]='ANia'
    set r_order[27]="incineratearrow"
    set r_shape[27]="unit"
    set r_target[27]="enemy"
    set r_secs[27]=7
    set r_buff[216]='BNic'
    set r_buff[217]='BPSE'
    set r_buff[218]='BSTN'
    set r_nbuff[27]=3
    set r_lvl[108]=1
    set r_lvl[109]=2
    set r_lvl[110]=3
    set r_lvl[111]=3
    set r_hero[28]='Nfir'
    set r_code[28]='ANso'
    set r_order[28]="soulburn"
    set r_shape[28]="unit"
    set r_target[28]="enemy"
    set r_secs[28]=8
    set r_buff[224]='BNso'
    set r_buff[225]='BPSE'
    set r_buff[226]='BSTN'
    set r_nbuff[28]=3
    set r_lvl[112]=1
    set r_lvl[113]=2
    set r_lvl[114]=3
    set r_lvl[115]=3
    set nround=29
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
        call Flush("hx_edge.txt")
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
