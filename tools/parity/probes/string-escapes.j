//===========================================================================
// PROBE (issue #3364): what a string literal's escapes become. One "PROBE name len hash" row per string. The hash
// names the characters: tools/parity/probes/string-escapes.py's table has StringHash of every single byte. Then
// what a script reads back from a string with a backslash or a quote after it was joined, cut, stored and loaded.
// Run: tools/oww.py parity string-escapes --ensure; the result is in
// docs/games/warcraft-3/custom-map-script-contracts.md.
//===========================================================================
// globals
//     string udg_text = ""
//     string array udg_texts
//     hashtable udg_table = null
//     gamecache udg_cache = null
//     constant string UDG_CONST = "c\\d"
// endglobals

function P takes string s returns nothing
    call Preload("PROBE " + s)
endfunction

function Row takes string name, string s returns nothing
    call P(name + " len=" + I2S(StringLength(s)) + " hash=" + I2S(StringHash(s)))
endfunction

function Chars takes string name, string s returns nothing
    local integer i = 0
    local string r = ""
    loop
        exitwhen i >= StringLength(s)
        set r = r + " " + I2S(StringHash(SubString(s, i, i + 1)))
        set i = i + 1
    endloop
    call P(name + " chars" + r)
endfunction

function B takes string name, boolean b returns nothing
    if b then
        call P(name + "=T")
    else
        call P(name + "=F")
    endif
endfunction

function Same takes string s returns string
    return s
endfunction

function Literals takes nothing returns nothing
    call Row("n", "\n")
    call Row("r", "\r")
    call Row("t", "\t")
    call Row("b", "\b")
    call Row("f", "\f")
    call Row("quote", "\"")
    call Row("backslash", "\\")
    call Row("two backslashes", "\\\\")
    call Row("three backslashes", "\\\\\\")
    call Row("backslash n", "\\n")
    call Row("backslash quote", "\\\"")
    call Row("a n b", "a\nb")
    call Row("a r n b", "a\r\nb")
    call Row("path", "war3mapImported\\x.mdx")
    call Row("line break in the literal", "a
b")
    call Row("tab in the literal", "a	b")
endfunction

function Joined takes nothing returns nothing
    local string s = "\\"
    local string t = "\\" + "\\"
    call Row("joined", t)
    call Row("joined again", t + s)
    call Row("joined with quote", s + "\"")
    call Row("joined with n", s + "n")
    call B("joined equals literal", t == "\\\\")
    call B("backslash n is not n", s + "n" == "\n")
    set udg_text = t
    call Row("global", udg_text)
    set udg_texts[3] = t
    call Row("array", udg_texts[3])
    call Row("returned", Same(Same(t)))
    call Row("constant", UDG_CONST)
endfunction

function Cut takes nothing returns nothing
    local string s = "\\\\\\\\"
    call Row("four", s)
    call Row("cut two", SubString(s, 1, 3))
    call Row("cut one", SubString(s, 1, 2))
    call Row("upper", StringCase("a\\\\b\n", true))
    call Row("lower", StringCase("A\\\\B\n", false))
    call Chars("mixed", "a\\\\\"\n\t")
endfunction

function Stored takes nothing returns nothing
    local string s = "\\\\\n\\"
    set udg_table = InitHashtable()
    call SaveStr(udg_table, 1, 2, s)
    call Row("hashtable", LoadStr(udg_table, 1, 2))
    set udg_cache = InitGameCache("escapes.w3v")
    call StoreString(udg_cache, "m", "k", s)
    call Row("cache", GetStoredString(udg_cache, "m", "k"))
    call StoreString(udg_cache, "a\\\\b", "k\\", "v")
    call Row("cache keys", GetStoredString(udg_cache, "a\\\\b", "k\\"))
    call Row("cache keys joined", GetStoredString(udg_cache, "a\\" + "\\b", "k\\"))
    call SetPlayerName(Player(0), "p\\\\q\"r")
    call Row("player name", GetPlayerName(Player(0)))
    call Row("integer", I2S(S2I("\t12")))
endfunction

function Probe_Run takes nothing returns nothing
    call DestroyTimer(GetExpiredTimer())
    call Literals()
    call Joined()
    call Cut()
    call Stored()
    call Preload("PROBE done S end")
    call PreloadGenEnd("string-escapes.txt")
endfunction

function Probe_Start takes nothing returns nothing
    call PreloadGenClear()
    call PreloadGenStart()
    call TimerStart(CreateTimer(), 1.00, false, function Probe_Run)
endfunction
