#!/usr/bin/env python3
"""Generate the hero-ability effect probes: python3 tools/parity/probes/hero-effects-gen.py [SET ...]

Writes hero-effects-<set>.j beside this script for each SET of SETS (all of them by default); each probe writes its
trace as hx_<trace>.txt, the name the parity issues it filed quote. Ability rows (levels, buff ids) come from the
AbilityData.slk in your War3x.mpq. Run a probe on both engines with hero-effects-run.py, compare with
hero-effects-cmp.py.

Each round casts one hero ability in four areas at once: levels 1, 2, 3 (an ultimate: three copies of level 1) and
an edge area at the top level (unit spells aimed at the magic-immune Footman, or at an enemy for a friendly spell;
area spells with the first enemy Footman invulnerable). Around each caster stand an enemy Footman, an enemy Hero, an
enemy Siege Engine, an enemy magic-immune Footman, an enemy Gryphon Rider, an enemy Scout Tower, a hurt own
Footman and two corpses. Every unit has 0 armor and 2000 life (the own Footman 400). Logged per round: the order's
result, the five spell events with the mana spent and the cooldown left, each unit's damage (first hits and sums),
heals, buffs on and off, stun, moves, owner, death, speed and armor changes, every summon's numbers and units
nobody tracked.
"""
import subprocess
import sys
from pathlib import Path

HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE.parents[1]))
import oww  # noqa: E402

# set: (trace name, ability codes, edge); the edge set aims every unit spell at the immune Footman or an enemy
SETS = {
    "human": ("hx_human", "AHhb,AHds,AHre,AHbz,AHwe,AHmt,AHtc,AHtb,AHav,AHfs,AHbn,AHdr,AHpx", False),
    "orc": ("hx_orc", "AOwk,AOmi,AOww,AOfs,AOsf,AOcl,AOeq,AOsh,AOws,AOhw,AOhx,AOsw,AOvd", False),
    "undead": ("hx_undead", "AUdc,AUdp,AUan,AUsl,AUcs,AUin,AUfn,AUfu,AUdr,AUdd,AUim,AUcb,AUls", False),
    "nelf": ("hx_nelf", "AEer,AEfn,AEtq,AHfa,AEst,AEsf,AEmb,AEim,AEme,AEbl,AEfk,AEsh,AEsv", False),
    "neutral1": ("hx_neut1", "ANbf,ANdh,ANef,ANsi,ANba,ANdr,ANch,ANfl,ANfa,ANms,ANto,ANrf,ANht,ANdo", False),
    "neutral2": ("hx_neut2", "ANsg,ANsq,ANsw,ANst,ANhs,ANab,ANcr,ANtm,ANsy,ANcs,ANrg,ANia,ANso,ANlm,ANvc", False),
    "passive": ("hx_pass", "AHad,AHab,AUau,AOae,AEar,AUav,AEah,AUts,AHbh,AOcr,ANca,AEev,ANdb,AOre", False),
    "edge": ("hx_edge", "AHhb,AHmt,AHtb,AHbn,AHdr,AOcl,AOhw,AOhx,AUdc,AUdp,AUsl,AUfn,AUfu,AUdr,AEer,AHfa,AEmb,AEsh,"
             "ANdh,ANba,ANdr,ANch,ANfl,ANfa,ANdo,ANab,ANtm,ANia,ANso", True),
}


def slk_rows(text):
    """The rows of an SLK table as {first column: {header: value}}."""
    rows, cur = {}, None
    for line in text.splitlines():
        f = line.split(";")
        if f[0] != "C":
            continue
        x = val = None
        for p in f[1:]:
            if p[:1] == "X":
                x = int(p[1:])
            elif p[:1] == "Y":
                cur = int(p[1:])
            elif p[:1] == "K":
                val = p[1:]
        if x is not None and val is not None:
            rows.setdefault(cur, {})[x] = val[1:-1] if val.startswith('"') and val.endswith('"') else val.lstrip('"')
    hdr = rows.pop(1)
    out = {}
    for r in rows.values():
        d = {hdr.get(x, str(x)): v for x, v in r.items()}
        if d.get(hdr[1]):
            out[d[hdr[1]]] = d
    return out


def ability_rows():
    archive = oww.data_dir() / "War3x.mpq"
    r = subprocess.run([str(oww.MPQTOOL), "-mpq", str(archive), "cat", "Units\\AbilityData.slk"], capture_output=True,
                       env=oww.tool_env())
    if r.returncode or not r.stdout:
        sys.exit(f"cannot read Units\\AbilityData.slk from {archive} (build mpqtool first)")
    return slk_rows(r.stdout.decode("latin-1"))


A = {}

# code: (hero, order, shape, target, round seconds after the cast)
ACT = {
    "AHhb": ("Hpal", "holybolt", "unit", "friend", 6), "AHds": ("Hpal", "divineshield", "none", "self", 37),
    "AHre": ("Hpal", "resurrection", "none", "corpse", 6),
    "AHbz": ("Hamg", "blizzard", "point", "enemy", 12), "AHwe": ("Hamg", "waterelemental", "none", "self", 62),
    "AHmt": ("Hamg", "massteleport", "unit", "own", 8),
    "AHtc": ("Hmkg", "thunderclap", "none", "enemy", 8), "AHtb": ("Hmkg", "thunderbolt", "unit", "enemy", 8),
    "AHav": ("Hmkg", "avatar", "none", "self", 62),
    "AHfs": ("Hblm", "flamestrike", "point", "enemy", 14), "AHbn": ("Hblm", "banish", "unit", "enemy", 20),
    "AHdr": ("Hblm", "drain", "unit", "enemy", 9), "AHpx": ("Hblm", "summonphoenix", "none", "self", 15),
    "AOwk": ("Obla", "windwalk", "none", "self", 52), "AOmi": ("Obla", "mirrorimage", "none", "self", 62),
    "AOww": ("Obla", "whirlwind", "none", "enemy", 9),
    "AOfs": ("Ofar", "farsight", "point", "enemy", 9), "AOsf": ("Ofar", "spiritwolf", "none", "self", 62),
    "AOcl": ("Ofar", "chainlightning", "unit", "enemy", 6), "AOeq": ("Ofar", "earthquake", "point", "enemy", 27),
    "AOsh": ("Otch", "shockwave", "point", "enemy", 6), "AOws": ("Otch", "stomp", "none", "enemy", 8),
    "AOre": ("Otch", "-", "none", "self", 4),
    "AOhw": ("Oshd", "healingwave", "unit", "friend", 6), "AOhx": ("Oshd", "hex", "unit", "enemy", 47),
    "AOsw": ("Oshd", "ward", "point", "enemy", 42), "AOvd": ("Oshd", "voodoo", "none", "self", 32),
    "AUdc": ("Udea", "deathcoil", "unit", "friend", 6), "AUdp": ("Udea", "deathpact", "unit", "own", 6),
    "AUan": ("Udea", "animatedead", "none", "corpse", 42),
    "AUsl": ("Udre", "sleep", "unit", "enemy", 57), "AUcs": ("Udre", "carrionswarm", "point", "enemy", 6),
    "AUin": ("Udre", "inferno", "point", "enemy", 15),
    "AUfn": ("Ulic", "frostnova", "unit", "enemy", 10), "AUfu": ("Ulic", "frostarmor", "unit", "friend", 47),
    "AUdr": ("Ulic", "darkritual", "unit", "own", 6), "AUdd": ("Ulic", "deathanddecay", "point", "enemy", 37),
    "AUim": ("Ucrl", "impale", "point", "enemy", 8), "AUcb": ("Ucrl", "carrionscarabs", "none", "corpse", 20),
    "AUls": ("Ucrl", "locustswarm", "none", "enemy", 32),
    "AEer": ("Ekee", "entanglingroots", "unit", "enemy", 32), "AEfn": ("Ekee", "forceofnature", "point", "tree", 62),
    "AEtq": ("Ekee", "tranquility", "none", "friend", 17),
    "AHfa": ("Emoo", "flamingarrowstarg", "unit", "enemy", 6), "AEst": ("Emoo", "scout", "none", "self", 62),
    "AEsf": ("Emoo", "starfall", "none", "enemy", 47),
    "AEmb": ("Edem", "manaburn", "unit", "enemy", 6), "AEim": ("Edem", "immolation", "none", "enemy", 10),
    "AEme": ("Edem", "metamorphosis", "none", "self", 62),
    "AEbl": ("Ewar", "blink", "point", "ground", 4), "AEfk": ("Ewar", "fanofknives", "none", "enemy", 6),
    "AEsh": ("Ewar", "shadowstrike", "unit", "enemy", 17), "AEsv": ("Ewar", "spiritofvengeance", "none", "self", 30),
    "ANbf": ("Npbm", "breathoffire", "point", "enemy", 8), "ANdh": ("Npbm", "drunkenhaze", "unit", "enemy", 14),
    "ANef": ("Npbm", "elementalfury", "none", "self", 47),
    "ANsi": ("Nbrn", "silence", "point", "enemy", 26), "ANba": ("Nbrn", "blackarrowtarg", "unit", "enemy", 6),
    "ANdr": ("Nbrn", "drain", "unit", "enemy", 10), "ANch": ("Nbrn", "charm", "unit", "enemy", 6),
    "ANfl": ("Nngs", "forkedlightning", "unit", "enemy", 6), "ANfa": ("Nngs", "coldarrowstarg", "unit", "enemy", 7),
    "ANms": ("Nngs", "manashieldon", "none", "self", 6), "ANto": ("Nngs", "tornado", "point", "enemy", 42),
    "ANrf": ("Nplh", "rainoffire", "point", "enemy", 12), "ANht": ("Nplh", "howlofterror", "none", "enemy", 17),
    "ANdo": ("Nplh", "doom", "unit", "enemy", 30),
    "ANsg": ("Nbst", "summongrizzly", "none", "self", 62), "ANsq": ("Nbst", "summonquillbeast", "none", "self", 62),
    "ANsw": ("Nbst", "summonwareagle", "none", "self", 62), "ANst": ("Nbst", "stampede", "point", "enemy", 32),
    "ANhs": ("Nalc", "healingspray", "point", "friend", 10), "ANab": ("Nalc", "acidbomb", "unit", "enemy", 17),
    "ANcr": ("Nalc", "chemicalrage", "none", "self", 17), "ANtm": ("Nalc", "transmute", "unit", "enemy", 6),
    "ANsy": ("Ntin", "summonfactory", "point", "ground", 42), "ANcs": ("Ntin", "clusterrockets", "point", "enemy", 6),
    "ANrg": ("Ntin", "robogoblin", "none", "self", 6),
    "ANia": ("Nfir", "incineratearrow", "unit", "enemy", 7), "ANso": ("Nfir", "soulburn", "unit", "enemy", 22),
    "ANlm": ("Nfir", "lavamonster", "none", "self", 62), "ANvc": ("Nfir", "volcano", "point", "enemy", 15),
}

# code: (hero, seconds, hero attacks, spawn-time JASS, fire-time JASS); s, x, c are the area, its x and the caster
PASS = {
    "AHad": ("Hpal", 12, False, "call Put(0,'hgry',s*16+10,x+80,-300,2000)", ""),
    "AHab": ("Hamg", 20, False, "call SetUnitState(Put(0,'hmpr',s*16+10,x+80,-300,2000),UNIT_STATE_MANA,0)", ""),
    "AUau": ("Udea", 20, False, "call Put(0,'hgry',s*16+10,x+80,-300,400)", ""),
    "AOae": ("Otch", 20, False, "set bare=true\n    call Put(0,'hrif',s*16+10,x+50,-300,2000)\n    set bare=false",
             "call IssueTargetOrder(au[s*16+10],\"attack\",au[s*16+0])"),
    "AEar": ("Emoo", 20, False, "set bare=true\n    call Put(0,'earc',s*16+10,x+50,-300,2000)\n    set bare=false",
             "call IssueTargetOrder(au[s*16+10],\"attack\",au[s*16+0])"),
    "AUav": ("Udre", 20, False, "set bare=true\n    call Put(0,'hfoo',s*16+10,x+120,-60,400)\n    set bare=false",
             "call IssueTargetOrder(au[s*16+10],\"attack\",au[s*16+0])"),
    "AEah": ("Ekee", 20, False, "set bare=true\n    call Put(1,'hfoo',s*16+10,x+150,250,2000)\n    set bare=false",
             "call IssueTargetOrder(au[s*16+10],\"attack\",au[s*16+6])"),
    "AUts": ("Ucrl", 20, False, "set bare=true\n    call Put(1,'hfoo',s*16+10,x+100,-60,2000)\n    set bare=false",
             "call IssueTargetOrder(au[s*16+10],\"attack\",c)"),
    "AHbh": ("Hmkg", 25, True, "", "call IssueTargetOrder(c,\"attack\",au[s*16+0])"),
    "AOcr": ("Obla", 25, True, "", "call IssueTargetOrder(c,\"attack\",au[s*16+0])"),
    "ANca": ("Nplh", 25, True, "", "call IssueTargetOrder(c,\"attack\",au[s*16+0])"),
    "AEev": ("Edem", 25, False, "set bare=true\n    call Put(1,'hfoo',s*16+10,x+90,-80,2000)\n    call Put(1,'hfoo',s*16+11,x-90,-80,2000)\n    call Put(1,'hfoo',s*16+12,x-90,80,2000)\n    set bare=false", ""),
    "ANdb": ("Npbm", 25, True, "set bare=true\n    call Put(1,'hfoo',s*16+10,x+90,-80,2000)\n    call Put(1,'hfoo',s*16+11,x-90,-80,2000)\n    set bare=false",
             "call IssueTargetOrder(c,\"attack\",au[s*16+0])"),
    "AOre": ("Otch", 15, False, "", "call UnitDamageTarget(au[s*16+0],c,100000,true,false,ATTACK_TYPE_CHAOS,DAMAGE_TYPE_UNIVERSAL,WEAPON_TYPE_WHOKNOWS)"),
}

EDGE = [False]

HEAD = r'''globals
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
    boolean edge=@EDGE@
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
'''

TAIL = r'''function Aim takes integer s returns boolean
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
        call Flush("@NAME@.txt")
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
'''


def buffs(code):
    d = A[code]
    seen = []
    for i in range(1, int(d.get("levels", "1")) + 1):
        for b in (d.get(f"BuffID{i}") or "").split(","):
            b = b.strip()
            if len(b) == 4 and b not in seen and b[0] == "B":
                seen.append(b)
    for b in ("BPSE", "BSTN"):
        if b not in seen:
            seen.append(b)
    return seen[:8]


def plan(codes):
    out = ["function Plan takes nothing returns nothing"]
    legend = []
    setup, go = ["function Setup takes integer s returns nothing", "    local real x=AX(s)", "    local unit c=caster[s]",
                 "    set dmgcap=3"], ["function Go takes integer s returns nothing", "    local real x=AX(s)", "    local unit c=caster[s]"]
    for r, code in enumerate(codes):
        n = int(A[code].get("levels", "1"))
        if code in PASS:
            hero, secs, atk, sp, fi = PASS[code]
            order, shape, target = "-", "none", "self"
            lv = [1, 2, 3, 0] if n == 3 else [1, 1, 1, 0]
            out += [f"    set r_setup[{r}]={r + 1}", f"    set r_heroatk[{r}]={'true' if atk else 'false'}"]
            setup += [f"    if round=={r} then", "    set dmgcap=40", "    " + sp, "    endif"]
            go += [f"    if round=={r} and (s<3 or {'true' if code == 'AOre' else 'false'}) then", "    " + fi, "    endif"]
        else:
            hero, order, shape, target, secs = ACT[code]
            if EDGE[0]:
                secs = min(secs, 8)
            lv = [1, 2, 3, 3] if n == 3 else [1, 1, 1, 1]
        out += [f"    set r_hero[{r}]='{hero}'", f"    set r_code[{r}]='{code}'", f'    set r_order[{r}]="{order}"',
                f'    set r_shape[{r}]="{shape}"', f'    set r_target[{r}]="{target}"', f"    set r_secs[{r}]={secs}"]
        bl = buffs(code)
        for b, bid in enumerate(bl):
            out.append(f"    set r_buff[{r * 8 + b}]='{bid}'")
        out.append(f"    set r_nbuff[{r}]={len(bl)}")
        for s, l in enumerate(lv):
            out.append(f"    set r_lvl[{r * 4 + s}]={l}")
        legend.append(f"// round {r}: {code} {hero} {order} buffs " + " ".join(f"{i}={b}" for i, b in enumerate(bl)))
    out.append(f"    set nround={len(codes)}")
    out.append("endfunction")
    return legend, setup + ["endfunction"] + go + ["endfunction"] + out


def generate(key):
    name, codes, edge = SETS[key]
    codes = codes.split(",")
    EDGE[0] = edge
    if edge:
        codes = [c for c in codes if c in ACT and ACT[c][2] == "unit"]
    legend, body = plan(codes)
    text = "\n".join(legend) + "\n" + HEAD + "\n".join(body) + "\n" + TAIL.replace("@NAME@", name)
    text = text.replace("@EDGE@", "true" if edge else "false")
    out = HERE / f"hero-effects-{key}.j"
    out.write_text(text, encoding="utf-8", newline="\n")
    print(out.name, len(codes), "rounds", sum((PASS[c][1] if c in PASS else ACT[c][4]) + 3 for c in codes), "s")


def main():
    keys = sys.argv[1:] or list(SETS)
    unknown = [k for k in keys if k not in SETS]
    if unknown:
        sys.exit(f"unknown set {', '.join(unknown)}; sets: {', '.join(SETS)}")
    A.update(ability_rows())
    for key in keys:
        generate(key)


if __name__ == "__main__":
    main()
