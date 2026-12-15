// #2017. Both tags move for two seconds. Hold one until t=8, hide it at t=4-6.
globals
    texttag held
    integer phase = 0
endglobals

function MovingTag takes string label, real y returns texttag
    local texttag tag = CreateTextTag()
    call SetTextTagText(tag, label, 0.035)
    call SetTextTagPos(tag, -450., y, 0.)
    call SetTextTagVelocity(tag, 0.075, 0.)
    call SetTextTagLifespan(tag, 5.)
    call SetTextTagFadepoint(tag, 4.)
    call SetTextTagPermanent(tag, false)
    return tag
endfunction

function Step takes nothing returns nothing
    set phase = phase + 1
    if phase == 1 then
        call SetCameraPosition(0., 0.)
        call MovingTag("CONTROL", -180.)
        set held = MovingTag("HOLD", 180.)
        call PreloadGenClear()
        call PreloadGenStart()
        call Preload("ready")
        call PreloadGenEnd("step-ready.txt")
    elseif phase == 2 then
        call SetTextTagSuspended(held, true)
    elseif phase == 3 then
        call SetTextTagVisibility(held, false)
    elseif phase == 4 then
        call SetTextTagVisibility(held, true)
    elseif phase == 5 then
        call SetTextTagSuspended(held, false)
    endif
endfunction

function main takes nothing returns nothing
    call InitBlizzard()
    call FogEnable(false)
    call FogMaskEnable(false)
    call TimerStart(CreateTimer(), 2., true, function Step)
endfunction

function config takes nothing returns nothing
    call SetPlayers(1)
    call SetTeams(1)
    call DefineStartLocation(0, 0., 0.)
    call SetPlayerStartLocation(Player(0), 0)
    call SetPlayerController(Player(0), MAP_CONTROL_USER)
    call SetPlayerSlotAvailable(Player(0), MAP_CONTROL_USER)
    call InitGenericPlayerSlots()
endfunction
