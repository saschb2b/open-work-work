//===========================================================================
// PROBE (#3065): whose level counts against Devour's Dev1 (5, "max creep level"). One pair every 0.5 s: a fresh Kodo Beast
// of Player 0 is ordered "devour" at a unit 100 east of it. spell-order-targets.j had Player 1's level 7 Ogre Lord
// refused, spell-order-forms.j a level 6 Elder Sasquatch refused and a level 6 Mountain Giant taken. One row per unit:
// its level, its race by the race test a script has, its owner and the answer.
//
// globals
//     integer array dl_type
//     integer array dl_owner
//     integer dl_n = 0
//     integer dl_at = 0
//     string array dl_row
// endglobals
//===========================================================================
function DL_Add takes integer id, integer owner returns nothing
    set dl_type[dl_n] = id
    set dl_owner[dl_n] = owner
    set dl_n = dl_n + 1
endfunction

function DL_Step takes nothing returns nothing
    local unit k
    local unit v
    local integer i = 0
    if dl_at >= dl_n then
        call PauseTimer(GetExpiredTimer())
        call PreloadGenClear()
        call PreloadGenStart()
        loop
            exitwhen i >= dl_n
            call Preload("PROBE " + dl_row[i])
            set i = i + 1
        endloop
        call Preload("PROBE done S end")
        call PreloadGenEnd("devour-levels.txt")
        return
    endif
    set k = CreateUnit(Player(0), 'okod', -300.0, -200.0, 0.0)
    set v = CreateUnit(Player(dl_owner[dl_at]), dl_type[dl_at], -200.0, -200.0, 180.0)
    call PauseUnit(v, false)
    set dl_row[dl_at] = I2S(dl_at) + " " + GetUnitName(v) + " level=" + I2S(GetUnitLevel(v)) + " p" + I2S(dl_owner[dl_at]) + " ok=" + I2S(IntegerTertiaryOp(IssueTargetOrder(k, "devour", v), 1, 0))
    call RemoveUnit(k)
    call RemoveUnit(v)
    set dl_at = dl_at + 1
    set k = null
    set v = null
endfunction

function Probe_Start takes nothing returns nothing
    call DL_Add('emtg', 1)
    call DL_Add('emtg', PLAYER_NEUTRAL_AGGRESSIVE)
    call DL_Add('emtg', PLAYER_NEUTRAL_PASSIVE)
    call DL_Add('ninf', 1)
    call DL_Add('nbal', 1)
    call DL_Add('nnrg', 1)
    call DL_Add('nnrg', PLAYER_NEUTRAL_AGGRESSIVE)
    call DL_Add('nsqe', 1)
    call DL_Add('nsqe', PLAYER_NEUTRAL_AGGRESSIVE)
    call DL_Add('nsqe', PLAYER_NEUTRAL_PASSIVE)
    call DL_Add('nogl', 1)
    call DL_Add('nogl', PLAYER_NEUTRAL_AGGRESSIVE)
    call DL_Add('nwld', 1)
    call DL_Add('nthl', 1)
    call DL_Add('nhyd', 1)
    call DL_Add('nsqt', 1)
    call DL_Add('nsqt', PLAYER_NEUTRAL_AGGRESSIVE)
    call DL_Add('nogm', 1)
    call DL_Add('hfoo', PLAYER_NEUTRAL_AGGRESSIVE)
    call DL_Add('hkni', PLAYER_NEUTRAL_AGGRESSIVE)
    call TimerStart(CreateTimer(), 0.5, true, function DL_Step)
endfunction
