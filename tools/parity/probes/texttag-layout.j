//===========================================================================
// PROBE (issue #781): how 1.29.2 lays out a JASS text tag: its size against TextTagSize2Height, where it sits against
// its position, how and where it wraps, and whether it scales with the camera distance.
// Set A: sizes 10, 15 and 20 of one 29-character text; set B: size 15 with texts of 10, 30 and 60 characters and a
// 36-character word; set C: sizes 10 and 20 of a 10-character text and of the word. A lightning cross marks each
// position at the ground's height (AddLightningEx takes absolute heights). Each set is shown at camera distance 1650
// and then 2500, five seconds each, with its phase name as a chat message. Capture with a --driver that grabs frames;
// result texttag-layout.txt ends the run.
// docs/games/warcraft-3/multiboard-and-texttag.md#text-tag-layout has the commands.
//===========================================================================
globals
    texttag array tags
    lightning array marks
    integer step = 0
endglobals

function Phase takes string name, real distance returns nothing
    call ClearTextMessages()
    call DisplayTimedTextToPlayer(Player(0), 0.0, 0.0, 60.0, name)
    call SetCameraPosition(0.0, 0.0)
    call SetCameraField(CAMERA_FIELD_TARGET_DISTANCE, distance, 0.0)
    call SetCameraField(CAMERA_FIELD_ANGLE_OF_ATTACK, 304.0, 0.0)
    call SetCameraField(CAMERA_FIELD_ROTATION, 90.0, 0.0)
    call Preload("PR " + name + " d=" + R2S(GetCameraField(CAMERA_FIELD_TARGET_DISTANCE)))
endfunction

function Tag takes integer i, string s, real size, real x, real y returns nothing
    local location l = Location(x, y)
    local real z = GetLocationZ(l)
    set tags[i] = CreateTextTag()
    call SetTextTagText(tags[i], s, size * 0.023 / 10.0)
    call SetTextTagPos(tags[i], x, y, 0.0)
    call SetTextTagColor(tags[i], 255, 255, 255, 255)
    call SetTextTagPermanent(tags[i], true)
    call SetTextTagVisibility(tags[i], true)
    call RemoveLocation(l)
    set marks[2 * i] = AddLightningEx("CLPB", false, x - 64.0, y, z, x + 64.0, y, z)
    set marks[2 * i + 1] = AddLightningEx("CLPB", false, x, y - 64.0, z, x, y + 64.0, z)
    call Preload("PR tag " + I2S(i) + " z=" + R2S(z))
endfunction

function Clear takes nothing returns nothing
    local integer i = 0
    loop
        exitwhen i >= 4
        call DestroyTextTag(tags[i])
        call DestroyLightning(marks[2 * i])
        call DestroyLightning(marks[2 * i + 1])
        set i = i + 1
    endloop
endfunction

function Step takes nothing returns nothing
    set step = step + 1
    if step == 1 then
        call Tag(0, "Pick The Hero Of Your Choice!", 10.0, -500.0, 350.0)
        call Tag(1, "Pick The Hero Of Your Choice!", 15.0, -500.0, 0.0)
        call Tag(2, "Pick The Hero Of Your Choice!", 20.0, -500.0, -350.0)
        call Phase("PHASE A 1650", 1650.0)
    elseif step == 2 then
        call Phase("PHASE A 2500", 2500.0)
    elseif step == 3 then
        call Clear()
        call Tag(0, "Pick Hero!", 15.0, -500.0, 450.0)
        call Tag(1, "Pick The Hero Of Your Choice!!", 15.0, -500.0, 150.0)
        call Tag(2, "Pick The Hero Of Your Choice And Then Fight For Your Team!!!", 15.0, -500.0, -150.0)
        call Tag(3, "ABCDEFGHIJKLMNOPQRSTUVWXYZABCDEFGHIJ", 15.0, -500.0, -450.0)
        call Phase("PHASE B 1650", 1650.0)
    elseif step == 4 then
        call Phase("PHASE B 2500", 2500.0)
    elseif step == 5 then
        call Clear()
        call Tag(0, "Pick Hero!", 10.0, -500.0, 450.0)
        call Tag(1, "Pick Hero!", 20.0, -500.0, 150.0)
        call Tag(2, "ABCDEFGHIJKLMNOPQRSTUVWXYZABCDEFGHIJ", 10.0, -500.0, -150.0)
        call Tag(3, "ABCDEFGHIJKLMNOPQRSTUVWXYZABCDEFGHIJ", 20.0, -500.0, -450.0)
        call Phase("PHASE C 1650", 1650.0)
    elseif step == 6 then
        call Phase("PHASE C 2500", 2500.0)
    elseif step == 7 then
        call PreloadGenEnd("texttag-layout.txt")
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
