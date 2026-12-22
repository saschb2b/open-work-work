// PROBE (issues #1657, #3282): whom GetSpellTargetUnit names in the spell events of a spell without a target. Each case is
// a fresh unit with half its life, ordered 0.4 s after it was made and told to stop 2.4 s later: a unit that has the spell
// in stock data (Sts_Add), a Sorceress who is given it (Sts_Give) or a Paladin who uses an item (Sts_Use). A corpse lies
// beside it for the spells that want one. The map's own units go first. A line per event has
//   the event: channel, cast, effect, finish, endcast; whom it names: none, self or other; the spell's code when it is
//   not the case's; the order the unit reads as its current one
// and one line per order or use with what the call returned.
// Run: tools/oww.py parity spell-target-self --ensure --timeout 600
//
// globals
//     integer sts_n = 0
//     integer sts_case = -1
//     integer array sts_type
//     integer array sts_code
//     integer array sts_item
//     boolean array sts_give
//     string array sts_order
//     unit sts_u = null
//     timer sts_wait = null
//     timer sts_act = null
//     real sts_x = 0.0
//     real sts_y = 0.0
// endglobals

function Sts_Add takes integer id, integer spell, string order returns nothing
    set sts_type[sts_n] = id
    set sts_code[sts_n] = spell
    set sts_order[sts_n] = order
    set sts_item[sts_n] = 0
    set sts_give[sts_n] = false
    set sts_n = sts_n + 1
endfunction

function Sts_Give takes integer spell, string order returns nothing
    call Sts_Add('hsor', spell, order)
    set sts_give[sts_n - 1] = true
endfunction

function Sts_Use takes integer id, integer spell, string name returns nothing
    call Sts_Add('Hpal', spell, name)
    set sts_item[sts_n - 1] = id
endfunction

function Sts_Log takes string what returns nothing
    local unit t = GetSpellTargetUnit()
    local string s = " other"
    if sts_u == null or GetTriggerUnit() != sts_u then
        set t = null
        return
    endif
    if t == null then
        set s = " none"
    elseif t == sts_u then
        set s = " self"
    endif
    if GetSpellAbilityId() != sts_code[sts_case] then
        set s = s + " code " + I2S(GetSpellAbilityId())
    endif
    call Preload("PROBE " + what + s + " now " + I2S(GetUnitCurrentOrder(sts_u)))
    set t = null
endfunction

function Sts_Channel takes nothing returns nothing
    call Sts_Log("channel")
endfunction

function Sts_Cast takes nothing returns nothing
    call Sts_Log("cast")
endfunction

function Sts_Effect takes nothing returns nothing
    call Sts_Log("effect")
endfunction

function Sts_Finish takes nothing returns nothing
    call Sts_Log("finish")
endfunction

function Sts_EndCast takes nothing returns nothing
    call Sts_Log("endcast")
endfunction

function Sts_Stop takes nothing returns nothing
    call Preload("PROBE stop")
    call IssueImmediateOrder(sts_u, "stop")
endfunction

function Sts_UseItem takes nothing returns boolean
    local item it = CreateItem(sts_item[sts_case], sts_x, sts_y)
    local boolean ok = UnitAddItem(sts_u, it)
    if UnitHasItem(sts_u, it) then
        set ok = UnitUseItem(sts_u, it)
    endif
    set it = null
    return ok
endfunction

function Sts_Go takes nothing returns nothing
    local boolean ok
    if sts_item[sts_case] != 0 then
        set ok = Sts_UseItem()
    else
        set ok = IssueImmediateOrder(sts_u, sts_order[sts_case])
    endif
    if ok then
        call Preload("PROBE taken")
    else
        call Preload("PROBE refused")
    endif
    call TimerStart(sts_act, 2.4, false, function Sts_Stop)
endfunction

function Sts_RemoveOne takes nothing returns nothing
    call RemoveUnit(GetEnumUnit())
endfunction

function Sts_Clear takes nothing returns nothing
    local group g = CreateGroup()
    set sts_u = null
    call GroupEnumUnitsInRect(g, GetWorldBounds(), null)
    call ForGroup(g, function Sts_RemoveOne)
    call DestroyGroup(g)
    set g = null
endfunction

function Sts_Make takes nothing returns nothing
    call CreateCorpse(Player(0), 'hfoo', sts_x + 120.0, sts_y, 0.0)
    set sts_u = CreateUnit(Player(0), sts_type[sts_case], sts_x, sts_y, 270.0)
    if sts_give[sts_case] then
        call UnitAddAbility(sts_u, sts_code[sts_case])
    elseif IsUnitType(sts_u, UNIT_TYPE_HERO) then
        call SetHeroLevel(sts_u, 10, false)
        if sts_item[sts_case] == 0 then
            call SelectHeroSkill(sts_u, sts_code[sts_case])
        endif
    endif
    call SetWidgetLife(sts_u, GetUnitState(sts_u, UNIT_STATE_MAX_LIFE) * 0.5)
    if sts_item[sts_case] == 0 then
        call SetUnitState(sts_u, UNIT_STATE_MANA, 2000.0)
    else
        call SetUnitState(sts_u, UNIT_STATE_MANA, 10.0)
    endif
endfunction

function Sts_Next takes nothing returns nothing
    call PauseTimer(sts_act)
    call Sts_Clear()
    set sts_case = sts_case + 1
    if sts_case >= sts_n then
        call PauseTimer(sts_wait)
        call Preload("PROBE done S end")
        call PreloadGenEnd("spelltargetself.txt")
        return
    endif
    call Preload("PROBE case " + I2S(sts_case) + " " + sts_order[sts_case])
    call Sts_Make()
    call TimerStart(sts_act, 0.4, false, function Sts_Go)
endfunction

function Sts_On takes playerunitevent e, code c returns nothing
    local trigger t = CreateTrigger()
    call TriggerRegisterPlayerUnitEvent(t, Player(0), e, null)
    call TriggerAddAction(t, c)
    set t = null
endfunction

function Sts_Heroes takes nothing returns nothing
    call Sts_Add('Hmkg', 'AHtc', "thunderclap")
    call Sts_Add('Hmkg', 'AHav', "avatar")
    call Sts_Add('Hamg', 'AHwe', "waterelemental")
    call Sts_Add('Hpal', 'AHds', "divineshield")
    call Sts_Add('Hpal', 'AHre', "resurrection")
    call Sts_Add('Hblm', 'AHpx', "summonphoenix")
    call Sts_Add('Ofar', 'AOsf', "spiritwolf")
    call Sts_Add('Obla', 'AOmi', "mirrorimage")
    call Sts_Add('Obla', 'AOwk', "windwalk")
    call Sts_Add('Obla', 'AOww', "whirlwind")
    call Sts_Add('Otch', 'AOws', "stomp")
    call Sts_Add('Oshd', 'AOvd', "voodoo")
    call Sts_Add('Edem', 'AEim', "immolation")
    call Sts_Add('Edem', 'AEme', "metamorphosis")
    call Sts_Add('Emoo', 'AEst', "scout")
    call Sts_Add('Emoo', 'AEsf', "starfall")
    call Sts_Add('Emfr', 'AEtq', "tranquility")
    call Sts_Add('Ewar', 'AEfk', "fanofknives")
    call Sts_Add('Ewar', 'AEsv', "spiritofvengeance")
    call Sts_Add('Udea', 'AUan', "animatedead")
    call Sts_Add('Ucrl', 'AUls', "Locustswarm")
    call Sts_Add('Nbst', 'ANsg', "summongrizzly")
    call Sts_Add('Nbst', 'ANsq', "summonquillbeast")
    call Sts_Add('Nbst', 'ANsw', "summonwareagle")
    call Sts_Add('Nalc', 'ANcr', "chemicalrage")
    call Sts_Add('Ntin', 'ANrg', "robogoblin")
    call Sts_Add('Nfir', 'ANlm', "lavamonster")
    call Sts_Add('Npbm', 'ANef', "elementalfury")
    call Sts_Add('Nplh', 'ANht', "howlofterror")
    call Sts_Add('Nngs', 'ANms', "manashieldon")
endfunction

function Sts_Units takes nothing returns nothing
    call SetPlayerTechResearched(Player(0), 'Redc', 2)
    call SetPlayerTechResearched(Player(0), 'Redt', 2)
    call SetPlayerTechResearched(Player(0), 'Robk', 1)
    call SetPlayerTechResearched(Player(0), 'Rusf', 1)
    call SetPlayerTechResearched(Player(0), 'Rubu', 1)
    call SetPlayerTechResearched(Player(0), 'Rnsb', 1)
    call SetPlayerTechResearched(Player(0), 'Rusp', 1)
    call SetPlayerTechResearched(Player(0), 'Ruac', 1)
    call SetPlayerTechResearched(Player(0), 'Reht', 1)
    call Sts_Add('edoc', 'Aroa', "roar")
    call Sts_Add('edoc', 'Abrf', "bearform")
    call Sts_Add('edot', 'Arav', "ravenform")
    call Sts_Add('otbk', 'Absk', "berserk")
    call Sts_Add('unec', 'Arai', "raisedeadon")
    call Sts_Add('efdr', 'Amfl', "manaflareon")
    call Sts_Add('efdr', 'Apsh', "phaseshiftinstant")
    call Sts_Add('emtg', 'Atau', "taunt")
    call Sts_Add('ugar', 'Astn', "stoneform")
    call Sts_Add('ucry', 'Abur', "burrow")
    call Sts_Add('nmyr', 'Asb1', "submerge")
    call Sts_Add('ospw', 'Acpf', "corporealform")
    call Sts_Add('ospm', 'Aetf', "etherealform")
    call Sts_Add('uobs', 'Aave', "avengerform")
    call Sts_Add('uobs', 'Arpl', "replenishlife")
    call Sts_Add('uobs', 'Arpm', "replenishmana")
    call Sts_Add('uabo', 'Acn2', "cannibalize")
    call Sts_Add('ehpr', 'Adec', "decouple")
endfunction

function Sts_Given takes nothing returns nothing
    call Sts_Give('ANav', "avatar")
    call Sts_Give('ANbr', "battleroar")
    call Sts_Give('ACs8', "spiritwolf")
    call Sts_Give('Arsq', "summonquillbeast")
    call Sts_Give('Arsg', "spiritwolf")
    call Sts_Give('ANwm', "wateryminion")
    call Sts_Give('ANwk', "windwalk")
    call Sts_Give('ACtc', "creepthunderclap")
    call Sts_Give('Afzy', "frenzy")
    call Sts_Give('Arpb', "replenish")
    call Sts_Give('ANta', "taunt")
    call Sts_Give('Awrs', "stomp")
    call Sts_Give('Aami', "antimagicshell")
endfunction

function Sts_Items takes nothing returns nothing
    call Sts_Use('phea', 'AIh1', "phea")
    call Sts_Use('pman', 'AIm1', "pman")
    call Sts_Use('pinv', 'AIv1', "pinv")
    call Sts_Use('pnvu', 'AIvu', "pnvu")
    call Sts_Use('pres', 'AIre', "pres")
    call Sts_Use('pclr', 'AIpr', "pclr")
    call Sts_Use('vamp', 'AIpv', "vamp")
    call Sts_Use('pams', 'AIxs', "pams")
    call Sts_Use('spro', 'AIda', "spro")
    call Sts_Use('shea', 'AIha', "shea")
    call Sts_Use('sman', 'AImr', "sman")
    call Sts_Use('sreg', 'AIsl', "sreg")
    call Sts_Use('sres', 'AIra', "sres")
    call Sts_Use('srrc', 'AIrs', "srrc")
    call Sts_Use('shas', 'AIsa', "shas")
    call Sts_Use('dust', 'AItb', "dust")
    call Sts_Use('fgsk', 'AIfs', "fgsk")
    call Sts_Use('mcri', 'Amec', "mcri")
    call Sts_Use('moon', 'AIct', "moon")
    call Sts_Use('tret', 'Aret', "tret")
    call Sts_Use('rhe1', 'APh1', "rhe1")
    call Sts_Use('rman', 'APmr', "rman")
    call Sts_Use('rspd', 'APsa', "rspd")
    call Sts_Use('gomn', 'AIrv', "gomn")
endfunction

function Probe_Start takes nothing returns nothing
    call PreloadGenClear()
    call PreloadGenStart()
    set sts_wait = CreateTimer()
    set sts_act = CreateTimer()
    set sts_x = I2R(R2I(GetStartLocationX(0) / 128.0)) * 128.0
    set sts_y = I2R(R2I(GetStartLocationY(0) / 128.0)) * 128.0
    call SetTimeOfDay(12.0)
    call SuspendTimeOfDay(true)
    call Sts_Heroes()
    call Sts_Units()
    call Sts_Given()
    call Sts_Items()
    call Sts_On(EVENT_PLAYER_UNIT_SPELL_CHANNEL, function Sts_Channel)
    call Sts_On(EVENT_PLAYER_UNIT_SPELL_CAST, function Sts_Cast)
    call Sts_On(EVENT_PLAYER_UNIT_SPELL_EFFECT, function Sts_Effect)
    call Sts_On(EVENT_PLAYER_UNIT_SPELL_FINISH, function Sts_Finish)
    call Sts_On(EVENT_PLAYER_UNIT_SPELL_ENDCAST, function Sts_EndCast)
    call Sts_Next()
    call TimerStart(sts_wait, 3.0, true, function Sts_Next)
endfunction
