//===========================================================================
// PROBE (issue #1539): does an arrow's one-shot order fire in the order call when its hero is a little off its
// target? Hero k (Naga Sea Witch with Frost Arrows, Priestess of the Moon with Searing Arrows), facing east, has a
// paused Neutral Passive Footman 250 away at angle ang[k] and gets its arrow order at 1 + 0.505 k s. CHANNEL logs
// "PROBE <t since order> chan <k> <ang> <facing at order> <angle to target at order> <facing now>" to arrowturn.txt
// at 20 s. 1.29.2: CHANNEL at 0.00 up to 11.37 degrees off, 0.035 to 0.06 s from 11.49, later from 35 degrees.
// Pack it as it is into a flat map maptool -newmap made; the results are in docs/games/warcraft-3/attack-swing-rate.md.
//===========================================================================
globals
    unit array atk
    unit array tgt
    real array ang
    real array t0
    real array f0
    real array a0
    string array ord
    boolean array done
    timer clock = null
    integer cur = 0
    integer n = 0
endglobals

function Log takes string s returns nothing
    call Preload("PROBE " + s)
endfunction

function Chan takes nothing returns nothing
    local integer i = 0
    loop
        exitwhen i >= n
        if GetTriggerUnit() == atk[i] and i < cur and not done[i] then
            set done[i] = true
            call Log(R2S(TimerGetElapsed(clock) - t0[i]) + " chan " + I2S(i) + " " + R2S(ang[i]) + " " + R2S(f0[i]) + " " + R2S(a0[i]) + " " + R2S(GetUnitFacing(atk[i])))
            call IssueImmediateOrder(atk[i], "stop")
        endif
        set i = i + 1
    endloop
endfunction

function Go takes nothing returns nothing
    set t0[cur] = TimerGetElapsed(clock)
    set f0[cur] = GetUnitFacing(atk[cur])
    set a0[cur] = bj_RADTODEG * Atan2(GetUnitY(tgt[cur]) - GetUnitY(atk[cur]), GetUnitX(tgt[cur]) - GetUnitX(atk[cur]))
    set cur = cur + 1
    if not IssueTargetOrder(atk[cur - 1], ord[cur - 1], tgt[cur - 1]) then
        call Log("refused " + I2S(cur - 1))
    endif
    if cur >= n then
        call PauseTimer(GetExpiredTimer())
    endif
endfunction

function Done takes nothing returns nothing
    call PreloadGenEnd("arrowturn.txt")
endfunction

function Add takes integer id, integer abil, string o, real a returns nothing
    set atk[n] = CreateUnit(Player(0), id, -1600. + 640. * ModuloInteger(n, 6), 1600. - 640. * (n / 6), 0)
    call SelectHeroSkill(atk[n], abil)
    call SetUnitState(atk[n], UNIT_STATE_MANA, 500.0)
    set ang[n] = a
    set ord[n] = o
    set tgt[n] = CreateUnit(Player(PLAYER_NEUTRAL_PASSIVE), 'hfoo', GetUnitX(atk[n]) + 250.0 * Cos(a * bj_DEGTORAD), GetUnitY(atk[n]) + 250.0 * Sin(a * bj_DEGTORAD), 0)
    call PauseUnit(tgt[n], true)
    set n = n + 1
endfunction

function AddBoth takes real a returns nothing
    call Add('Nngs', 'ANfa', "coldarrowstarg", a)
    call Add('Emoo', 'AHfa', "flamingarrowstarg", a)
endfunction

function main takes nothing returns nothing
    local trigger t = CreateTrigger()
    call InitBlizzard()
    set clock = CreateTimer()
    call TimerStart(clock, 100.0, false, null)
    call PreloadGenClear()
    call PreloadGenStart()
    call AddBoth(0.)
    call AddBoth(5.)
    call AddBoth(10.)
    call AddBoth(11.3)
    call AddBoth(11.4)
    call AddBoth(11.5)
    call AddBoth(11.6)
    call AddBoth(12.)
    call AddBoth(20.)
    call AddBoth(28.)
    call AddBoth(35.)
    call AddBoth(50.)
    call AddBoth(70.)
    call AddBoth(90.)
    call AddBoth(-11.3)
    call AddBoth(-11.6)
    call TriggerRegisterPlayerUnitEvent(t, Player(0), EVENT_PLAYER_UNIT_SPELL_CHANNEL, null)
    call TriggerAddAction(t, function Chan)
    call TimerStart(CreateTimer(), 1.0, false, null)
    call TimerStart(CreateTimer(), 0.505, true, function Go)
    call TimerStart(CreateTimer(), 20.0, false, function Done)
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
