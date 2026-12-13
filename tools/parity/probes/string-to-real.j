//===========================================================================
// PROBE (issue #973): what S2R and S2I read from a string. One "PR [input]" row per input: S2R's value as
// R2SW(v, 1, 6) and as R2I(v * 1000), and S2I's value. Then one "PR bits [input] k m" row per input: S2R's float
// doubled k times (halved for a negative k) into [2^23, 2^24), so m is its mantissa, exact. Add Bits rows for more
// strings; "0.0...01" with n decimals gives S2R's tenth for n. Run with
// `tools/oww.py retail MAP --result string-to-real.txt` and read `grep -o 'PR [^"]*' build/retail/string-to-real.txt`;
// the result is in docs/games/warcraft-3/custom-map-script-contracts.md.
//===========================================================================
globals
    string array inputs
    integer count = 0
endglobals

function In takes string s returns nothing
    set inputs[count] = s
    set count = count + 1
endfunction

function Bits takes string s, integer scale returns nothing
    local real v = S2R(s)
    local integer n = scale
    loop
        exitwhen n == 0
        if n > 0 then
            set v = v * 2.0
            set n = n - 1
        else
            set v = v / 2.0
            set n = n + 1
        endif
    endloop
    call Preload("PR bits [" + s + "] " + I2S(scale) + " " + I2S(R2I(v)))
endfunction

function Start takes nothing returns nothing
    local integer i = 0
    local real v
    call In("1.5")
    call In("0.25")
    call In("-1.5")
    call In("  1.5")
    call In("+1.5")
    call In("1e3")
    call In("2.5abc")
    call In("")
    call In("1,5")
    call In(".5")
    call In("5.")
    call In("-.5")
    call In("1.5e2")
    call In("1E-2")
    call In("1.23456789")
    call In("123456.789")
    call In(" -2.75 ")
    call In("abc")
    call In("-")
    call In("0x10")
    call In("1.5.5")
    call In("12abc")
    call In("--1")
    call In("inf")
    call In("3000000000")
    call In("-3000000000")
    call In("2147483647")
    call In("2147483648")
    call In("-2147483648")
    call In("-2147483649")
    call In("9999999999999999999999999999999999999999")
    call In("0.000001")
    call In("-0")
    loop
        exitwhen i >= count
        set v = S2R(inputs[i])
        call Preload("PR [" + inputs[i] + "] r=" + R2SW(v, 1, 6) + " k=" + I2S(R2I(v * 1000.0)) + " i=" + I2S(S2I(inputs[i])))
        set i = i + 1
    endloop
    // S2R's float bits: R2I of the value scaled by a power of two is exact, so no real is printed. Fractions below 1
    // are doubled 30 times, below 2 23 times; whole numbers are read as they are, past 2^30 halved first.
    call Bits("0.1", 30)
    call Bits("0.2", 30)
    call Bits("0.3", 30)
    call Bits("0.7", 30)
    call Bits("0.9", 30)
    call Bits("0.123", 30)
    call Bits("0.10", 30)
    call Bits("0.1000000", 30)
    call Bits("0.33333333333", 30)
    call Bits("1.1", 23)
    call Bits("1.7", 23)
    call Bits("1.9999999", 23)
    call Bits("16777217", 0)
    call Bits("16777219", 0)
    call Bits("16777221", 0)
    call Bits("16777223", 0)
    call Bits("33554435", 0)
    call Bits("1073741889", -1)
    call Bits("2147483583", -1)
    call Bits("2147483584", -1)
    call Bits("2147483647", -1)
    call Bits("2147483648", -1)
    call Bits("4294967295", -2)
    call Preload("PR done")
    call PreloadGenEnd("string-to-real.txt")
endfunction

function main takes nothing returns nothing
    call InitBlizzard()
    call PreloadGenClear()
    call PreloadGenStart()
    call TimerStart(CreateTimer(), 1.0, false, function Start)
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
