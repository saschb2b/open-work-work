// SCENE for input-probe.py --stock '(6)Highperch.w3x' (#2977): five geysers of the map (BRgs), whose "Stand" has the rarity
// 0 and whose "Stand 2", the burst, 2. Nothing is asked of them.
// globals
//     texttag cv_tag = null
//     timer cv_clock = null
// endglobals

function CV_Tick takes nothing returns nothing
    call SetTextTagText(cv_tag, R2SW(TimerGetElapsed(cv_clock), 1, 2), 0.06)
endfunction

function Scene_Stage takes nothing returns nothing
    call TimerStart(cv_clock, 100.0, false, null)
endfunction

function Probe_Start takes nothing returns nothing
    call IP_Clean()
    set cv_clock = CreateTimer()
    call FogMaskEnable(false)
    call FogEnable(false)
    call SetFloatGameState(GAME_STATE_TIME_OF_DAY, 12.0)
    call SuspendTimeOfDay(true)
    set cv_tag = CreateTextTag()
    call SetTextTagPos(cv_tag, -5200.0, 600.0, 0.0)
    call SetTextTagVisibility(cv_tag, true)
    call TimerStart(CreateTimer(), 0.02, true, function CV_Tick)
    call SetCameraPosition(-4672.0, 100.0)
    call IP_Begin(60.0)
endfunction
