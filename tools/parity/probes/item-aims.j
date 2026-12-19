// #2995: what each usable item of a Hero's inventory aims at. One item every 0.4 s: five fresh hurt Paladins of Player 0
// carry it in slot 1 and use it by script, in order without a target (none), at a point 100 south (point), on their own
// Footman 100 south (own), on an enemy Footman 100 south (enemy) and on themselves (self). One row per item:
//   PROBE <item> none=<bool><orders> point=... own=... enemy=... self=...
// where <orders> is n, p or t for each issued-order event without a target, at a point and at a target inside the call,
// and u for each EVENT_PLAYER_UNIT_USE_ITEM. `none=true:nu` is an item that goes off at once, `none=true:n` one that asks
// the player for a target and was not used (docs/games/warcraft-3/item-aims.md). item-aims.py makes a version with
// custom items. Everything the uses left behind is removed before the next item.
// globals
//     string array ia_name
//     integer array ia_id
//     integer ia_n = 0
//     integer ia_at = 0
//     string ia_log = ""
//     group ia_old = null
// endglobals

function IA_Add takes string name, integer id returns nothing
    set ia_name[ia_n] = name
    set ia_id[ia_n] = id
    set ia_n = ia_n + 1
endfunction

function IA_None takes nothing returns nothing
    set ia_log = ia_log + "n"
endfunction

function IA_Point takes nothing returns nothing
    set ia_log = ia_log + "p"
endfunction

function IA_Target takes nothing returns nothing
    set ia_log = ia_log + "t"
endfunction

function IA_Use takes nothing returns nothing
    set ia_log = ia_log + "u"
endfunction

function IA_Remove takes nothing returns nothing
    if GetUnitTypeId(GetEnumUnit()) != 'htow' then
        call RemoveUnit(GetEnumUnit())
    endif
endfunction

function IA_Hero takes integer k returns unit
    local unit u = CreateUnit(Player(0), 'Hpal', -1600.0 + 700.0 * k, 0.0, 270.0)
    call SetUnitState(u, UNIT_STATE_LIFE, 100.0)
    call SetUnitState(u, UNIT_STATE_MANA, 0.0)
    call UnitAddItemById(u, ia_id[ia_at])
    return u
endfunction

function IA_Row takes string how, boolean b returns string
    local string s = " " + how + "="
    if b then
        set s = s + "true:"
    else
        set s = s + "false:"
    endif
    set s = s + ia_log
    set ia_log = ""
    return s
endfunction

function IA_Next takes nothing returns nothing
    local unit u
    local unit t
    local string row
    local integer p = 0
    loop
        exitwhen p > 1
        call GroupEnumUnitsOfPlayer(ia_old, Player(p), null)
        call ForGroup(ia_old, function IA_Remove)
        set p = p + 1
    endloop
    if ia_at >= ia_n then
        call PauseTimer(GetExpiredTimer())
        call Preload("PROBE done S end")
        call PreloadGenEnd("item-aims.txt")
        return
    endif
    set row = "PROBE " + ia_name[ia_at]
    set u = IA_Hero(0)
    set ia_log = ""
    set row = row + IA_Row("none", UnitUseItem(u, UnitItemInSlot(u, 0)))
    set u = IA_Hero(1)
    set ia_log = ""
    set row = row + IA_Row("point", UnitUseItemPoint(u, UnitItemInSlot(u, 0), GetUnitX(u), -100.0))
    set u = IA_Hero(2)
    set t = CreateUnit(Player(0), 'hfoo', GetUnitX(u), -100.0, 90.0)
    call SetUnitState(t, UNIT_STATE_LIFE, 100.0)
    set ia_log = ""
    set row = row + IA_Row("own", UnitUseItemTarget(u, UnitItemInSlot(u, 0), t))
    set u = IA_Hero(3)
    set t = CreateUnit(Player(1), 'hfoo', GetUnitX(u), -100.0, 90.0)
    set ia_log = ""
    set row = row + IA_Row("enemy", UnitUseItemTarget(u, UnitItemInSlot(u, 0), t))
    set u = IA_Hero(4)
    set ia_log = ""
    set row = row + IA_Row("self", UnitUseItemTarget(u, UnitItemInSlot(u, 0), u))
    call Preload(row)
    set ia_at = ia_at + 1
endfunction

function IA_Trigger takes playerunitevent e, code act returns nothing
    local trigger t = CreateTrigger()
    call TriggerRegisterPlayerUnitEvent(t, Player(0), e, null)
    call TriggerAddAction(t, act)
endfunction

function IA_Items takes nothing returns nothing
    call IA_Add("desc", 'desc')
    call IA_Add("fgdg", 'fgdg')
    call IA_Add("infs", 'infs')
    call IA_Add("shar", 'shar')
    call IA_Add("sand", 'sand')
    call IA_Add("wild", 'wild')
    call IA_Add("srrc", 'srrc')
    call IA_Add("ssil", 'ssil')
    call IA_Add("sres", 'sres')
    call IA_Add("pdiv", 'pdiv')
    call IA_Add("pres", 'pres')
    call IA_Add("totw", 'totw')
    call IA_Add("fgfh", 'fgfh')
    call IA_Add("fgrd", 'fgrd')
    call IA_Add("fgrg", 'fgrg')
    call IA_Add("crys", 'crys')
    call IA_Add("whwd", 'whwd')
    call IA_Add("fgsk", 'fgsk')
    call IA_Add("wcyc", 'wcyc')
    call IA_Add("hlst", 'hlst')
    call IA_Add("mnst", 'mnst')
    call IA_Add("pghe", 'pghe')
    call IA_Add("pgma", 'pgma')
    call IA_Add("pnvu", 'pnvu')
    call IA_Add("sror", 'sror')
    call IA_Add("woms", 'woms')
    call IA_Add("rej3", 'rej3')
    call IA_Add("will", 'will')
    call IA_Add("wlsd", 'wlsd')
    call IA_Add("wswd", 'wswd')
    call IA_Add("pnvl", 'pnvl')
    call IA_Add("pomn", 'pomn')
    call IA_Add("wshs", 'wshs')
    call IA_Add("rej6", 'rej6')
    call IA_Add("rej5", 'rej5')
    call IA_Add("rej4", 'rej4')
    call IA_Add("dsum", 'dsum')
    call IA_Add("tret", 'tret')
    call IA_Add("tgrh", 'tgrh')
    call IA_Add("rej2", 'rej2')
    call IA_Add("stel", 'stel')
    call IA_Add("stwp", 'stwp')
    call IA_Add("wneg", 'wneg')
    call IA_Add("sneg", 'sneg')
    call IA_Add("wneu", 'wneu')
    call IA_Add("shea", 'shea')
    call IA_Add("sman", 'sman')
    call IA_Add("rej1", 'rej1')
    call IA_Add("pspd", 'pspd')
    call IA_Add("dust", 'dust')
    call IA_Add("pinv", 'pinv')
    call IA_Add("phea", 'phea')
    call IA_Add("pman", 'pman')
    call IA_Add("spro", 'spro')
    call IA_Add("hslv", 'hslv')
    call IA_Add("moon", 'moon')
    call IA_Add("shas", 'shas')
    call IA_Add("skul", 'skul')
    call IA_Add("mcri", 'mcri')
    call IA_Add("rnec", 'rnec')
    call IA_Add("tsct", 'tsct')
    call IA_Add("fgun", 'fgun')
    call IA_Add("lure", 'lure')
    call IA_Add("amrc", 'amrc')
    call IA_Add("ccmd", 'ccmd')
    call IA_Add("gobm", 'gobm')
    call IA_Add("gsou", 'gsou')
    call IA_Add("pams", 'pams')
    call IA_Add("pgin", 'pgin')
    call IA_Add("sbok", 'sbok')
    call IA_Add("spre", 'spre')
    call IA_Add("sfog", 'sfog')
    call IA_Add("shtm", 'shtm')
    call IA_Add("esaz", 'esaz')
    call IA_Add("tbsm", 'tbsm')
    call IA_Add("tfar", 'tfar')
    call IA_Add("tlum", 'tlum')
    call IA_Add("tbar", 'tbar')
    call IA_Add("tbak", 'tbak')
    call IA_Add("stre", 'stre')
    call IA_Add("hbth", 'hbth')
    call IA_Add("gvsm", 'gvsm')
    call IA_Add("crdt", 'crdt')
    call IA_Add("arsc", 'arsc')
    call IA_Add("scul", 'scul')
    call IA_Add("tmsc", 'tmsc')
    call IA_Add("dtsb", 'dtsb')
    call IA_Add("grsl", 'grsl')
    call IA_Add("thdm", 'thdm')
    call IA_Add("stpg", 'stpg')
    call IA_Add("shrs", 'shrs')
    call IA_Add("cosl", 'cosl')
    call IA_Add("envl", 'envl')
    call IA_Add("rots", 'rots')
    call IA_Add("axas", 'axas')
    call IA_Add("schl", 'schl')
    call IA_Add("pclr", 'pclr')
    call IA_Add("plcl", 'plcl')
    call IA_Add("silk", 'silk')
    call IA_Add("vamp", 'vamp')
    call IA_Add("sreg", 'sreg')
    call IA_Add("ssan", 'ssan')
    call IA_Add("tcas", 'tcas')
endfunction

function Probe_Start takes nothing returns nothing
    set ia_old = CreateGroup()
    call PreloadGenClear()
    call PreloadGenStart()
    call SetTimeOfDay(12.0)
    call SuspendTimeOfDay(true)
    call CreateUnit(Player(0), 'htow', GetStartLocationX(0), GetStartLocationY(0), 270.0)
    call IA_Items()
    call IA_Trigger(EVENT_PLAYER_UNIT_ISSUED_ORDER, function IA_None)
    call IA_Trigger(EVENT_PLAYER_UNIT_ISSUED_POINT_ORDER, function IA_Point)
    call IA_Trigger(EVENT_PLAYER_UNIT_ISSUED_TARGET_ORDER, function IA_Target)
    call IA_Trigger(EVENT_PLAYER_UNIT_USE_ITEM, function IA_Use)
    call TimerStart(CreateTimer(), 0.4, true, function IA_Next)
endfunction
