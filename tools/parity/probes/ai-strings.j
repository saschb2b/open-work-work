// What the natives that return a text answer in a computer's own script, and then in the map's script (#3393). The
// computer asks each for a new text first, and then for an old one, which the map's script had made before it started
// the computer's script.
// Rows: the script, new or old, the native, whether its text was right, null, empty or another one, and its letters.
// 1.29.2 gives the computer's script another text for most of the new ones. Ours is always right, so those rows differ.
// Run with: python3 tools/oww.py parity ai-strings --timeout 200 --import Scripts/ai-strings.ai=tools/parity/probes/ai-strings.ai
// globals
//     integer as_told = 0
//     string array as_name
//     string array as_old
// endglobals

// 10000 for each question, 1000 for each verdict and the letters: what the computer's script can hand over as a number.
function AS_Row takes string script, integer told returns nothing
    local integer which = told / 10000
    local integer verdict = told / 1000 - which * 10
    local string word = "another text"
    if verdict == 1 then
        set word = "right"
    elseif verdict == 2 then
        set word = "null"
    elseif verdict == 3 then
        set word = "empty"
    endif
    call Preload("PROBE " + script + " " + as_name[which] + ": " + word + ", " + I2S(told - told / 1000 * 1000) + " letters")
endfunction

function AS_Poll takes nothing returns nothing
    local integer told = GetPlayerState(Player(11), PLAYER_STATE_RESOURCE_GOLD)
    if told != as_told then
        set as_told = told
        call AS_Row("computer", told)
    endif
endfunction

function AS_Judge takes integer which, string got, string want returns nothing
    local integer verdict = 4
    if got == null then
        set verdict = 2
    elseif got == "" then
        set verdict = 3
    elseif got == want then
        set verdict = 1
    endif
    call AS_Row("map", 10000 * which + 1000 * verdict + StringLength(got))
endfunction

function AS_End takes nothing returns nothing
    local hashtable kept = InitHashtable()
    call SaveStr(kept, 1, 2, "kept")
    call AS_Judge(1, GetPlayerName(Player(1)), "Anna")
    call AS_Judge(2, "Foot" + "man", "Footman")
    call AS_Judge(3, SubString("Footman", 0, 4), "Foot")
    call AS_Judge(4, StringCase("Foot", true), "FOOT")
    call AS_Judge(5, I2S(1234), "1234")
    call AS_Judge(6, R2S(1.5), "1.500")
    call AS_Judge(7, R2SW(1.5, 1, 1), "1.5")
    call AS_Judge(8, GetPlayerName(Player(3)), "Clara")
    call AS_Judge(9, GetObjectName('Hpal'), "Paladin")
    call AS_Judge(10, LoadStr(kept, 1, 2), "kept")
    call AS_Judge(11, GetLocalizedString("PERCENT_100"), "100%")
    call Preload("PROBE done S end")
    call PreloadGenEnd("ai-strings.txt")
endfunction

function AS_Names takes nothing returns nothing
    set as_name[1] = "new GetPlayerName"
    set as_name[2] = "new text of two joined"
    set as_name[3] = "new SubString"
    set as_name[4] = "new StringCase"
    set as_name[5] = "new I2S"
    set as_name[6] = "new R2S"
    set as_name[7] = "new R2SW"
    set as_name[8] = "new GetPlayerName, asked later"
    set as_name[9] = "new GetObjectName"
    set as_name[10] = "new LoadStr"
    set as_name[11] = "new GetLocalizedString"
    set as_name[12] = "old SubString"
    set as_name[13] = "old StringCase"
    set as_name[14] = "old I2S"
    set as_name[15] = "old R2S"
    set as_name[16] = "old R2SW"
    set as_name[17] = "old GetPlayerName"
    set as_name[18] = "old GetObjectName"
    set as_name[19] = "old LoadStr"
    set as_name[20] = "old GetLocalizedString"
endfunction

// The texts the computer asks for in the second round, kept so that the map's script does not let go of them.
function AS_Old takes nothing returns nothing
    call SetPlayerName(Player(2), "Bertram")
    set as_old[1] = SubString("Archmage", 4, 8)
    set as_old[2] = StringCase("ARCH", false)
    set as_old[3] = I2S(-56)
    set as_old[4] = R2S(0.25)
    set as_old[5] = R2SW(12.5, 1, 2)
    set as_old[6] = GetPlayerName(Player(2))
    set as_old[7] = GetObjectName('Ulic')
    set as_old[8] = "also kept"
    set as_old[9] = GetLocalizedString("PERCENT_50")
endfunction

// A name the map gives after the computer's script has started is a new text as well.
function AS_Rename takes nothing returns nothing
    call SetPlayerName(Player(1), "Anna")
    call SetPlayerName(Player(3), "Clara")
endfunction

function Probe_Start takes nothing returns nothing
    call PreloadGenClear()
    call PreloadGenStart()
    call AS_Names()
    call AS_Old()
    call SetPlayerState(Player(11), PLAYER_STATE_RESOURCE_GOLD, 0)
    call TimerStart(CreateTimer(), 0.05, true, function AS_Poll)
    call StartMeleeAI(Player(1), "Scripts\\ai-strings.ai")
    call TimerStart(CreateTimer(), 0.5, false, function AS_Rename)
    call TimerStart(CreateTimer(), 12.0, false, function AS_End)
endfunction
