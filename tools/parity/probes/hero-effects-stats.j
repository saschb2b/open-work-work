// Hero stats (trace hx_stats.txt): all 24 melee Heroes at level 1 and 10 (attributes, life, mana, armor, weapon,
// move speed, acquisition range, XP, skill points), their learning rules (ultimate at 6, skill points), the XP
// natives and SetUnitAcquireRange 0. BlzGetUnitBaseDamage and the like are 1-based in 1.29.2 (#1683), so the weapon
// columns add index 0 and 1.
// A whole war3map.j: python3 tools/parity/probes/hero-effects-run.py tools/parity/probes/hero-effects-stats.j --retail --native
globals
    string array lines
    integer nline=0
    unit array hs
    integer nh=0
endglobals
function L takes string m returns nothing
    set lines[nline]="PROBE "+m
    set nline=nline+1
endfunction
function St takes string tag,unit u returns nothing
    call L(tag+" "+GetUnitName(u)+" lv="+I2S(GetHeroLevel(u))+" s/a/i="+I2S(GetHeroStr(u,false))+"/"+I2S(GetHeroAgi(u,false))+"/"+I2S(GetHeroInt(u,false))+" hp="+I2S(R2I(GetUnitState(u,UNIT_STATE_MAX_LIFE)))+" mp="+I2S(R2I(GetUnitState(u,UNIT_STATE_MAX_MANA)))+" arm="+R2SW(BlzGetUnitArmor(u),1,2)+" dmg="+I2S(BlzGetUnitBaseDamage(u,0)+BlzGetUnitBaseDamage(u,1))+"+"+I2S(BlzGetUnitDiceNumber(u,0)+BlzGetUnitDiceNumber(u,1))+"d"+I2S(BlzGetUnitDiceSides(u,0)+BlzGetUnitDiceSides(u,1))+" cd="+R2SW(BlzGetUnitAttackCooldown(u,0)+BlzGetUnitAttackCooldown(u,1),1,3)+" spd="+I2S(R2I(GetUnitMoveSpeed(u)))+" acq="+I2S(R2I(GetUnitAcquireRange(u)))+" xp="+I2S(GetHeroXP(u))+" sp="+I2S(GetHeroSkillPoints(u)))
endfunction
function Row takes integer i,integer h,integer a1,integer ult returns nothing
    local unit u=CreateUnit(Player(0),h,-2000+(i-(i/8)*8)*500,-1500+(i/8)*1000,270)
    set hs[i]=u
    call St("l1",u)
    call SelectHeroSkill(u,ult)
    call SelectHeroSkill(u,a1)
    call SelectHeroSkill(u,a1)
    call L("learn1 "+GetUnitName(u)+" ult="+I2S(GetUnitAbilityLevel(u,ult))+" a1="+I2S(GetUnitAbilityLevel(u,a1))+" sp="+I2S(GetHeroSkillPoints(u)))
    call SetHeroLevel(u,5,false)
    call SelectHeroSkill(u,ult)
    call SelectHeroSkill(u,a1)
    call SelectHeroSkill(u,a1)
    call L("learn5 "+GetUnitName(u)+" ult="+I2S(GetUnitAbilityLevel(u,ult))+" a1="+I2S(GetUnitAbilityLevel(u,a1))+" sp="+I2S(GetHeroSkillPoints(u)))
    call SetHeroLevel(u,10,false)
    call SelectHeroSkill(u,ult)
    call SelectHeroSkill(u,ult)
    call L("learn10 "+GetUnitName(u)+" ult="+I2S(GetUnitAbilityLevel(u,ult))+" a1="+I2S(GetUnitAbilityLevel(u,a1))+" sp="+I2S(GetHeroSkillPoints(u)))
    call St("l10",u)
    set nh=nh+1
endfunction
function Later takes nothing returns nothing
    local integer i=0
    local unit u
    loop
        exitwhen i>=nh
        call St("l10b",hs[i])
        set i=i+1
    endloop
    set u=CreateUnit(Player(0),'Hpal',2500,2500,0)
    call SetUnitAcquireRange(u,0)
    call L("acq0 now="+R2SW(GetUnitAcquireRange(u),1,1))
    call SetHeroLevel(u,3,false)
    call AddHeroXP(u,100,true)
    call L("xp after lvl3+100 xp="+I2S(GetHeroXP(u))+" lv="+I2S(GetHeroLevel(u)))
    call SetHeroXP(u,1200,true)
    call L("setxp1200 lv="+I2S(GetHeroLevel(u))+" sp="+I2S(GetHeroSkillPoints(u)))
    call UnitStripHeroLevel(u,2)
    call L("strip2 lv="+I2S(GetHeroLevel(u))+" xp="+I2S(GetHeroXP(u))+" sp="+I2S(GetHeroSkillPoints(u)))
    set hs[40]=u
endfunction
function Done takes nothing returns nothing
    local integer i=0
    call L("acq0 later="+R2SW(GetUnitAcquireRange(hs[40]),1,1))
    call PreloadGenClear()
    call PreloadGenStart()
    loop
        exitwhen i>=nline
        call Preload(lines[i])
        set i=i+1
    endloop
    call Preload("PROBE done S end")
    call PreloadGenEnd("hx_stats.txt")
endfunction
function main takes nothing returns nothing
    call InitBlizzard()
    call FogEnable(false)
    call FogMaskEnable(false)
    call Row(0,'Hpal','AHhb','AHad')
    call Row(1,'Hamg','AHbz','AHmt')
    call Row(2,'Hmkg','AHtc','AHav')
    call Row(3,'Hblm','AHfs','AHpx')
    call Row(4,'Obla','AOwk','AOww')
    call Row(5,'Ofar','AOfs','AOeq')
    call Row(6,'Otch','AOsh','AOws')
    call Row(7,'Oshd','AOhw','AOvd')
    call Row(8,'Udea','AUdc','AUan')
    call Row(9,'Udre','AUav','AUin')
    call Row(10,'Ulic','AUfn','AUdd')
    call Row(11,'Ucrl','AUim','AUls')
    call Row(12,'Ekee','AEer','AEtq')
    call Row(13,'Emoo','AHfa','AEsf')
    call Row(14,'Edem','AEmb','AEme')
    call Row(15,'Ewar','AEbl','AEsv')
    call Row(16,'Npbm','ANbf','ANef')
    call Row(17,'Nbrn','ANsi','ANch')
    call Row(18,'Nngs','ANfl','ANto')
    call Row(19,'Nplh','ANrf','ANdo')
    call Row(20,'Nbst','ANsg','ANst')
    call Row(21,'Nalc','ANhs','ANtm')
    call Row(22,'Ntin','ANsy','ANrg')
    call Row(23,'Nfir','ANia','ANvc')
    call TimerStart(CreateTimer(),1.0,false,function Later)
    call TimerStart(CreateTimer(),3.0,false,function Done)
endfunction
function config takes nothing returns nothing
    call SetPlayers(1)
    call SetTeams(1)
    call SetGamePlacement(MAP_PLACEMENT_TEAMS_TOGETHER)
    call DefineStartLocation(0, 0.0, 0.0)
    call SetPlayerStartLocation(Player(0), 0)
    call SetPlayerColor(Player(0), ConvertPlayerColor(0))
    call SetPlayerRacePreference(Player(0), RACE_PREF_HUMAN)
    call SetPlayerRaceSelectable(Player(0), true)
    call SetPlayerController(Player(0), MAP_CONTROL_USER)
    call SetPlayerTeam(Player(0), 0)
    call SetPlayerSlotAvailable(Player(0), MAP_CONTROL_USER)
    call InitGenericPlayerSlots()
endfunction
