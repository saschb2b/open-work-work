//===========================================================================
// PROBE (#2267): which creeps answer when one of them sees an enemy or is hit. Needs open flat ground from 2600 west to
// 1400 east of the middle: run it on an empty map with --stock. Scenes one after another, 2.1 s each: up to five Gnolls in a
// row, made in the order given, all but the one at 0 with an acquisition of 100. 0.7 s later a Footman on Hold Position comes
// up in front of the one at 0, or stands anywhere and hits it. Whatever is left of a scene is removed 0.7 s before the next
// one, because a creep removed at the same instant still gathers the new ones. In the last scenes a Gnoll Hut of the creeps
// stands in for one of them (#2139).
// Rows: how it began (seen or hit, the Footman's place) and the Gnolls' places | x for each that went for the Footman.
// globals
//     unit array cc_gnoll
//     boolean array cc_hut
//     unit cc_foe = null
//     boolean array cc_came
//     real array cc_x
//     integer array cc_count
//     real array cc_at
//     boolean array cc_hit
//     integer cc_scenes = 0
//     integer cc_now = 0
//     integer cc_phase = 0
//     trigger cc_acquire = null
// endglobals
//===========================================================================
function CC_Acquired takes nothing returns nothing
    if GetEventTargetUnit() == cc_foe then
        set cc_came[GetUnitUserData(GetTriggerUnit())] = true
    endif
endfunction

// `x` holds places of five characters each, "+0000-0831", with "h0831" for a hut at -831.
function CC_Add takes boolean hit, real at, string x returns nothing
    local integer i = 0
    loop
        exitwhen i * 5 >= StringLength(x)
        set cc_x[cc_scenes * 5 + i] = S2R(SubString(x, i * 5 + 1, i * 5 + 5))
        set cc_hut[cc_scenes * 5 + i] = SubString(x, i * 5, i * 5 + 1) == "h"
        if SubString(x, i * 5, i * 5 + 1) == "-" or cc_hut[cc_scenes * 5 + i] then
            set cc_x[cc_scenes * 5 + i] = -cc_x[cc_scenes * 5 + i]
        endif
        set i = i + 1
    endloop
    set cc_count[cc_scenes] = i
    set cc_hit[cc_scenes] = hit
    set cc_at[cc_scenes] = at
    set cc_scenes = cc_scenes + 1
endfunction

function CC_Creeps takes nothing returns nothing
    local integer i = 0
    local integer id
    loop
        exitwhen i >= cc_count[cc_now]
        set id = 'ngno'
        if cc_hut[cc_now * 5 + i] then
            set id = 'ngnh'
        endif
        set cc_gnoll[i] = CreateUnit(Player(PLAYER_NEUTRAL_AGGRESSIVE), id, cc_x[cc_now * 5 + i], 0.0, 0.0)
        set cc_came[i] = false
        call SetUnitUserData(cc_gnoll[i], i)
        call TriggerRegisterUnitEvent(cc_acquire, cc_gnoll[i], EVENT_UNIT_ACQUIRED_TARGET)
        if cc_hit[cc_now] or cc_x[cc_now * 5 + i] != 0.0 then
            call SetUnitAcquireRange(cc_gnoll[i], 100.0)
        endif
        set i = i + 1
    endloop
endfunction

function CC_Enemy takes nothing returns nothing
    local integer i = 0
    set cc_foe = CreateUnit(Player(0), 'hfoo', cc_at[cc_now], 0.0, 180.0)
    call IssueImmediateOrder(cc_foe, "holdposition")
    if cc_hit[cc_now] then
        loop
            exitwhen cc_x[cc_now * 5 + i] == 0.0
            set i = i + 1
        endloop
        call UnitDamageTarget(cc_foe, cc_gnoll[i], 10.0, true, false, ATTACK_TYPE_NORMAL, DAMAGE_TYPE_NORMAL, null)
    endif
endfunction

function CC_Report takes nothing returns nothing
    local integer i = 0
    local string row = "PROBE CC seen at "
    local string came = ""
    if cc_hit[cc_now] then
        set row = "PROBE CC hit from "
    endif
    set row = row + I2S(R2I(cc_at[cc_now])) + ":"
    loop
        exitwhen i >= cc_count[cc_now]
        set row = row + " " + I2S(R2I(cc_x[cc_now * 5 + i]))
        if cc_hut[cc_now * 5 + i] then
            set row = row + " hut"
        endif
        if cc_came[i] then
            set came = came + "x"
        else
            set came = came + "."
        endif
        call RemoveUnit(cc_gnoll[i])
        set i = i + 1
    endloop
    call RemoveUnit(cc_foe)
    call Preload(row + " | " + came)
endfunction

function CC_Step takes nothing returns nothing
    if cc_now >= cc_scenes then
        call PauseTimer(GetExpiredTimer())
        call Preload("PROBE done S end")
        call PreloadGenEnd("creep-camp.txt")
    elseif cc_phase == 0 then
        call CC_Creeps()
        set cc_phase = 1
    elseif cc_phase == 1 then
        call CC_Enemy()
        set cc_phase = 2
    else
        call CC_Report()
        set cc_phase = 0
        set cc_now = cc_now + 1
    endif
endfunction

function CC_Scenes takes nothing returns nothing
    // How far a leader gathers.
    call CC_Add(false, 450.0, "+0000-0831")
    call CC_Add(false, 450.0, "+0000-0832")
    call CC_Add(true, 450.0, "+0000-0831")
    call CC_Add(true, 450.0, "+0000-0832")
    // Members 1600 apart, and a member that gathers nobody.
    call CC_Add(false, 450.0, "-0800-1600+0000")
    call CC_Add(true, 450.0, "-0800-1600+0000")
    call CC_Add(false, 450.0, "+0000-0800-1600")
    call CC_Add(true, 450.0, "+0000-0800-1600")
    // The nearest leader, and the older of two as near.
    call CC_Add(false, 450.0, "+0000-1000-0550")
    call CC_Add(true, 450.0, "+0000-1000-0550")
    call CC_Add(true, 450.0, "+0000-1200-0631")
    call CC_Add(true, 450.0, "+0000-1200-0632")
    call CC_Add(false, 450.0, "+0000-1400-0700")
    // A stranger beside a mate that comes, and its own neighbour.
    call CC_Add(false, 450.0, "+0000-0800-1431")
    call CC_Add(false, 450.0, "+0000-0800-1432")
    call CC_Add(false, 450.0, "+0000-0800-2500-1400-1960")
    // 2060 and 2070 from the enemy.
    call CC_Add(true, 1260.0, "+0000-0800")
    call CC_Add(true, 1270.0, "+0000-0800")
    // Two Gnolls 1600 apart with a hut between them, made first or last, and a hut that is hit.
    call CC_Add(true, 450.0, "h0800+0000-1600")
    call CC_Add(false, 450.0, "h0800+0000-1600")
    call CC_Add(true, 450.0, "+0000-1600h0800")
    call CC_Add(true, 450.0, "h0000-0800")
endfunction

function Probe_Start takes nothing returns nothing
    call PreloadGenClear()
    call PreloadGenStart()
    call SetFloatGameState(GAME_STATE_TIME_OF_DAY, 12.0)
    call SuspendTimeOfDay(true)
    set cc_acquire = CreateTrigger()
    call TriggerAddAction(cc_acquire, function CC_Acquired)
    call CC_Scenes()
    call TimerStart(CreateTimer(), 0.7, true, function CC_Step)
endfunction
