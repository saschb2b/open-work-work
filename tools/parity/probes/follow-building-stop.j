// #3009: where a unit given `move` at a building stands when the order is over. One case after the other: the building
// (Player 0's, the Goblin Merchant neutral) at (-2496, -2880), the unit at the case's offset from it, the order in the
// same tick. "PROBE stop <case> <unit> <building> <start dx> <start dy> -> <dx> <dy> <distance>" once its order reads
// 0, or "PROBE late ..." with the order after 6 s. `--import war3mapMisc.txt=FILE` with "[Misc]" and
// "StructureFollowRange=200" moves that constant (MiscData 100).
// globals
//     unit fs_unit = null
//     unit fs_goal = null
//     integer array fs_kind
//     integer array fs_building
//     real array fs_dx
//     real array fs_dy
//     integer fs_count = 0
//     integer fs_case = -1
//     integer fs_tick = 0
// endglobals

function Fs_Add takes integer kind, integer building, real dx, real dy returns nothing
    set fs_kind[fs_count] = kind
    set fs_building[fs_count] = building
    set fs_dx[fs_count] = dx
    set fs_dy[fs_count] = dy
    set fs_count = fs_count + 1
endfunction

function Fs_Row takes string word returns nothing
    local real dx = GetUnitX(fs_unit) - GetUnitX(fs_goal)
    local real dy = GetUnitY(fs_unit) - GetUnitY(fs_goal)
    local string row = "PROBE " + word + " " + I2S(fs_case) + " " + GetUnitName(fs_unit) + " " + GetUnitName(fs_goal)
    set row = row + " " + I2S(R2I(fs_dx[fs_case])) + " " + I2S(R2I(fs_dy[fs_case])) + " -> " + R2SW(dx, 1, 1)
    call Preload(row + " " + R2SW(dy, 1, 1) + " " + R2SW(SquareRoot(dx * dx + dy * dy), 1, 1))
endfunction

function Fs_Next takes nothing returns nothing
    local player owner = Player(0)
    if fs_unit != null then
        call RemoveUnit(fs_unit)
        call RemoveUnit(fs_goal)
        set fs_unit = null
    endif
    set fs_case = fs_case + 1
    set fs_tick = 0
    if fs_case == fs_count then
        call Preload("PROBE done S end")
        call PreloadGenEnd("follow-building-stop.txt")
    endif
    if fs_case >= fs_count then
        set fs_case = fs_count
        return
    endif
    if fs_building[fs_case] == 'ngme' then
        set owner = Player(PLAYER_NEUTRAL_PASSIVE)
    endif
    set fs_goal = CreateUnit(owner, fs_building[fs_case], -2496.0, -2880.0, 270.0)
    set fs_unit = CreateUnit(Player(0), fs_kind[fs_case], -2496.0 + fs_dx[fs_case], -2880.0 + fs_dy[fs_case], 0.0)
    if not IssueTargetOrder(fs_unit, "move", fs_goal) then
        call Fs_Row("refused")
        call Fs_Next()
    endif
endfunction

function Fs_Tick takes nothing returns nothing
    set fs_tick = fs_tick + 1
    if fs_unit == null then
        if fs_case < fs_count then
            call Fs_Next()
        endif
    elseif GetUnitCurrentOrder(fs_unit) == 0 then
        call Fs_Row("stop")
        call Fs_Next()
    elseif fs_tick >= 120 then
        call Fs_Row("late")
        call Fs_Next()
    endif
endfunction

function Probe_Start takes nothing returns nothing
    call PreloadGenClear()
    call PreloadGenStart()
    call Fs_Add('hfoo', 'hhou', -600.0, 0.0)
    call Fs_Add('hfoo', 'hhou', -400.0, 0.0)
    call Fs_Add('hfoo', 'hhou', -250.0, 0.0)
    call Fs_Add('hfoo', 'hhou', -600.0, 40.0)
    call Fs_Add('hfoo', 'hhou', -430.0, -430.0)
    call Fs_Add('hfoo', 'hhou', 0.0, -400.0)
    call Fs_Add('hfoo', 'hbar', -600.0, 0.0)
    call Fs_Add('hfoo', 'hbar', -300.0, 0.0)
    call Fs_Add('hfoo', 'hbar', -600.0, 80.0)
    call Fs_Add('hfoo', 'hbar', -430.0, -430.0)
    call Fs_Add('hfoo', 'hbar', 0.0, -400.0)
    call Fs_Add('hfoo', 'htow', -600.0, 0.0)
    call Fs_Add('hfoo', 'htow', -430.0, -430.0)
    call Fs_Add('hfoo', 'ngme', -600.0, 0.0)
    call Fs_Add('hfoo', 'ngme', -430.0, -430.0)
    call Fs_Add('hfoo', 'hwtw', -600.0, 0.0)
    call Fs_Add('hpea', 'hhou', -600.0, 0.0)
    call Fs_Add('hpea', 'hbar', -600.0, 0.0)
    call Fs_Add('hpea', 'hhou', -430.0, -430.0)
    call Fs_Add('hkni', 'hhou', -600.0, 0.0)
    call Fs_Add('hkni', 'hbar', -600.0, 0.0)
    call Fs_Add('ocat', 'hhou', -600.0, 0.0)
    call Fs_Add('ocat', 'hbar', -600.0, 0.0)
    call Fs_Add('hgry', 'hhou', -600.0, 0.0)
    call Fs_Add('hgry', 'hbar', -600.0, 0.0)
    call TimerStart(CreateTimer(), 0.05, true, function Fs_Tick)
endfunction
