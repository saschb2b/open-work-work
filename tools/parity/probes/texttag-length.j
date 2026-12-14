//===========================================================================
// PROBE: how many bytes of a text tag's text 1.29.2 draws. Each tag's text is its length in bytes and a colon, then
// zero-width "|r" codes (and one "." for an odd remainder), then "OK", so a tag reads "1024:OK" when all of it is
// drawn and loses the "OK" when the text is cut. Phase A (5 s): 95 to 1025 bytes; phase B (15 s): 1100 to 4000.
// Troll And Elves 9.0 shows a 150-byte map description as a text tag; ours kept 95 bytes of it.
// docs/games/warcraft-3/multiboard-and-texttag.md#size-and-storage has the commands.
//===========================================================================
globals
    texttag array tags
    integer step = 0
endglobals

function Text takes integer n returns string
    local string s = I2S(n) + ":"
    loop
        exitwhen StringLength(s) + 2 >= n
        if n - StringLength(s) - 2 >= 2 then
            set s = s + "|r"
        else
            set s = s + "."
        endif
    endloop
    return s + "OK"
endfunction

function Tag takes integer i, integer n returns nothing
    local string s = Text(n)
    set tags[i] = CreateTextTag()
    call SetTextTagText(tags[i], s, 0.023)
    call SetTextTagPos(tags[i], -800.0 + 550.0 * (i / 6), 450.0 - 180.0 * ModuloInteger(i, 6), 0.0)
    call SetTextTagColor(tags[i], 255, 255, 255, 255)
    call SetTextTagPermanent(tags[i], true)
    call SetTextTagVisibility(tags[i], true)
    call Preload("PR tag " + I2S(i) + " n=" + I2S(n) + " len=" + I2S(StringLength(s)))
endfunction

function Step takes nothing returns nothing
    local integer i = 0
    set step = step + 1
    if step == 1 then
        call Tag(0, 95)
        call Tag(1, 96)
        call Tag(2, 97)
        call Tag(3, 127)
        call Tag(4, 128)
        call Tag(5, 129)
        call Tag(6, 255)
        call Tag(7, 256)
        call Tag(8, 257)
        call Tag(9, 511)
        call Tag(10, 512)
        call Tag(11, 513)
        call Tag(12, 1022)
        call Tag(13, 1023)
        call Tag(14, 1024)
        call Tag(15, 1025)
        call DisplayTimedTextToPlayer(Player(0), 0.0, 0.0, 60.0, "PHASE A")
    elseif step == 2 then
        loop
            exitwhen i >= 16
            call DestroyTextTag(tags[i])
            set i = i + 1
        endloop
        call Tag(0, 1100)
        call Tag(1, 2000)
        call Tag(2, 4000)
        call ClearTextMessages()
        call DisplayTimedTextToPlayer(Player(0), 0.0, 0.0, 60.0, "PHASE B")
    elseif step == 3 then
        call PreloadGenEnd("texttag-length.txt")
    endif
endfunction

function main takes nothing returns nothing
    call InitBlizzard()
    call PreloadGenClear()
    call PreloadGenStart()
    call FogEnable(false)
    call FogMaskEnable(false)
    call SetTimeOfDay(12.0)
    call SuspendTimeOfDay(true)
    call SetCameraPosition(0.0, 0.0)
    call TimerStart(CreateTimer(), 5.0, true, function Step)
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
