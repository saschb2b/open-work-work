// What 1.29.2 gives a script for the code of a map's text (TRIGSTR_n of war3map.wts): which functions take the text, how
// the number is read and what an unknown one is. The texts are those of Lost Temple's own war3map.wts, 0 to 7, in the
// language of the game's data: 0 to 3 the players' names, 4 to 7 the forces'.
//
// globals
// unit MTC_hero = null
// hashtable MTC_table = null
// gamecache MTC_cache = null
// endglobals

function MTC_Clear takes nothing returns nothing
    call RemoveUnit(GetEnumUnit())
endfunction

function MTC_B takes boolean b returns string
    if b then
        return "true"
    endif
    return "false"
endfunction

function MTC_End takes nothing returns nothing
    call Preload("PROBE done S end")
    call PreloadGenEnd("map-text-codes.txt")
endfunction

function MTC_S takes string name, string value returns nothing
    local string kind = "text"
    if value == null then
        set kind = "null"
    elseif value == "" then
        set kind = "empty"
    endif
    call Preload("PROBE " + name + " " + kind + " [" + value + "]")
endfunction

function MTC_Run takes nothing returns nothing
    call MTC_S("code", GetLocalizedString("TRIGSTR_001"))
    call MTC_S("code-short", GetLocalizedString("TRIGSTR_1"))
    call MTC_S("code-joined", GetLocalizedString("TRIGSTR_001" + " x"))
    call MTC_S("code-twice", GetLocalizedString("TRIGSTR_001TRIGSTR_002"))
    call MTC_S("code-unknown", GetLocalizedString("TRIGSTR_99999"))
    call MTC_S("code-word", GetLocalizedString("TRIGSTR_bad"))
    call MTC_S("code-bare", GetLocalizedString("TRIGSTR_"))
    call MTC_S("code-minus", GetLocalizedString("TRIGSTR_-1"))
    call MTC_S("code-lower", GetLocalizedString("trigstr_001"))
    call MTC_S("code-behind", GetLocalizedString("x TRIGSTR_001"))
    call MTC_S("identity", StringIdentity("TRIGSTR_004"))
    call MTC_S("length", I2S(StringLength("TRIGSTR_001")) + " " + I2S(StringLength("TRIGSTR_99999")))
    call MTC_S("upper", StringCase("TRIGSTR_003", true))
    call MTC_S("upper-unknown", StringCase("TRIGSTR_99999", true))
    call MTC_S("upper-empty", StringCase("", true))
    call MTC_S("local-empty", GetLocalizedString(""))
    call MTC_S("sub", SubString("TRIGSTR_001", 0, 7))
    call MTC_S("hash", MTC_B(StringHash("TRIGSTR_001") == StringHash(GetLocalizedString("TRIGSTR_001"))))
    call SetPlayerName(Player(11), "TRIGSTR_003")
    call MTC_S("player", GetPlayerName(Player(11)) + " win")
    set MTC_hero = CreateUnit(Player(0), 'Hpal', 0, 0, 270)
    call BlzSetUnitName(MTC_hero, "TRIGSTR_003")
    call MTC_S("unit", GetUnitName(MTC_hero))
    call BlzSetHeroProperName(MTC_hero, "TRIGSTR_002")
    call MTC_S("proper", GetHeroProperName(MTC_hero))
    call BlzSetAbilityTooltip('AHhb', "TRIGSTR_004", 1)
    call MTC_S("tip", BlzGetAbilityTooltip('AHhb', 1))
    set MTC_table = InitHashtable()
    call SaveStr(MTC_table, 1, 1, "TRIGSTR_003")
    call MTC_S("table", LoadStr(MTC_table, 1, 1))
    set MTC_cache = InitGameCache("mtc.w3v")
    call StoreString(MTC_cache, "a", "b", "TRIGSTR_003")
    call MTC_S("cache", GetStoredString(MTC_cache, "a", "b"))
    call MTC_End()
endfunction

function Probe_Start takes nothing returns nothing
    local group g = CreateGroup()
    local trigger t = CreateTrigger()
    call GroupEnumUnitsInRect(g, bj_mapInitialPlayableArea, null)
    call ForGroup(g, function MTC_Clear)
    call DestroyGroup(g)
    call PreloadGenClear()
    call PreloadGenStart()
    call TriggerRegisterTimerEvent(t, 0.5, false)
    call TriggerAddAction(t, function MTC_Run)
endfunction
