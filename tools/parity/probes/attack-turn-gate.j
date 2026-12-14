//===========================================================================
// PROBE (issue #1560): on which movement update does a turning attacker swing? Arrows wait no ReactionDelay, so their
// CHANNEL, which comes with the swing, times the turn alone. 84 heroes (a Naga Sea Witch with Frost Arrows, turnRate
// 0.6, and a Priestess of the Moon with Searing Arrows, 0.4) face east with a paused Neutral Passive Footman 250 away
// at 30 to 180 degrees, six of each, and get their arrow order at 1 + 0.305 k s, which steps the order moment through
// the 0.03 s update. CHANNEL logs "PROBE <t since order> chan <k> <ang> <facing at order> <angle to target at order>
// <facing now>" to turnrate.txt at 28 s. Other turn rates: set the Naga's in the map's object data first
// (maptool -objects -obj Nngs.umvr=0.3; orientInterp, uori, changed nothing). 1.29.2: CHANNEL on update
// 1 + ceil((angle - 0.2 rad) / turnRate) after the order, for turnRate 0.3 to 1.0. Pack it as it is into a flat map
// maptool -newmap made; the results are in docs/games/warcraft-3/attack-swing-rate.md.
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
    call PreloadGenEnd("turnrate.txt")
endfunction

function Add takes integer id, integer abil, string o, real a returns nothing
    set atk[n] = CreateUnit(Player(0), id, -1700. + 360. * ModuloInteger(n, 10), 1700. - 360. * (n / 10), 0)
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
    call Add('Nngs', 'ANfa', "coldarrowstarg", 30.)
    call Add('Nngs', 'ANfa', "coldarrowstarg", 30.)
    call Add('Nngs', 'ANfa', "coldarrowstarg", 30.)
    call Add('Nngs', 'ANfa', "coldarrowstarg", 30.)
    call Add('Nngs', 'ANfa', "coldarrowstarg", 30.)
    call Add('Nngs', 'ANfa', "coldarrowstarg", 30.)
    call Add('Nngs', 'ANfa', "coldarrowstarg", 45.)
    call Add('Nngs', 'ANfa', "coldarrowstarg", 45.)
    call Add('Nngs', 'ANfa', "coldarrowstarg", 45.)
    call Add('Nngs', 'ANfa', "coldarrowstarg", 45.)
    call Add('Nngs', 'ANfa', "coldarrowstarg", 45.)
    call Add('Nngs', 'ANfa', "coldarrowstarg", 45.)
    call Add('Nngs', 'ANfa', "coldarrowstarg", 60.)
    call Add('Nngs', 'ANfa', "coldarrowstarg", 60.)
    call Add('Nngs', 'ANfa', "coldarrowstarg", 60.)
    call Add('Nngs', 'ANfa', "coldarrowstarg", 60.)
    call Add('Nngs', 'ANfa', "coldarrowstarg", 60.)
    call Add('Nngs', 'ANfa', "coldarrowstarg", 60.)
    call Add('Nngs', 'ANfa', "coldarrowstarg", 90.)
    call Add('Nngs', 'ANfa', "coldarrowstarg", 90.)
    call Add('Nngs', 'ANfa', "coldarrowstarg", 90.)
    call Add('Nngs', 'ANfa', "coldarrowstarg", 90.)
    call Add('Nngs', 'ANfa', "coldarrowstarg", 90.)
    call Add('Nngs', 'ANfa', "coldarrowstarg", 90.)
    call Add('Nngs', 'ANfa', "coldarrowstarg", 120.)
    call Add('Nngs', 'ANfa', "coldarrowstarg", 120.)
    call Add('Nngs', 'ANfa', "coldarrowstarg", 120.)
    call Add('Nngs', 'ANfa', "coldarrowstarg", 120.)
    call Add('Nngs', 'ANfa', "coldarrowstarg", 120.)
    call Add('Nngs', 'ANfa', "coldarrowstarg", 120.)
    call Add('Nngs', 'ANfa', "coldarrowstarg", 150.)
    call Add('Nngs', 'ANfa', "coldarrowstarg", 150.)
    call Add('Nngs', 'ANfa', "coldarrowstarg", 150.)
    call Add('Nngs', 'ANfa', "coldarrowstarg", 150.)
    call Add('Nngs', 'ANfa', "coldarrowstarg", 150.)
    call Add('Nngs', 'ANfa', "coldarrowstarg", 150.)
    call Add('Nngs', 'ANfa', "coldarrowstarg", 180.)
    call Add('Nngs', 'ANfa', "coldarrowstarg", 180.)
    call Add('Nngs', 'ANfa', "coldarrowstarg", 180.)
    call Add('Nngs', 'ANfa', "coldarrowstarg", 180.)
    call Add('Nngs', 'ANfa', "coldarrowstarg", 180.)
    call Add('Nngs', 'ANfa', "coldarrowstarg", 180.)
    call Add('Emoo', 'AHfa', "flamingarrowstarg", 30.)
    call Add('Emoo', 'AHfa', "flamingarrowstarg", 30.)
    call Add('Emoo', 'AHfa', "flamingarrowstarg", 30.)
    call Add('Emoo', 'AHfa', "flamingarrowstarg", 30.)
    call Add('Emoo', 'AHfa', "flamingarrowstarg", 30.)
    call Add('Emoo', 'AHfa', "flamingarrowstarg", 30.)
    call Add('Emoo', 'AHfa', "flamingarrowstarg", 45.)
    call Add('Emoo', 'AHfa', "flamingarrowstarg", 45.)
    call Add('Emoo', 'AHfa', "flamingarrowstarg", 45.)
    call Add('Emoo', 'AHfa', "flamingarrowstarg", 45.)
    call Add('Emoo', 'AHfa', "flamingarrowstarg", 45.)
    call Add('Emoo', 'AHfa', "flamingarrowstarg", 45.)
    call Add('Emoo', 'AHfa', "flamingarrowstarg", 60.)
    call Add('Emoo', 'AHfa', "flamingarrowstarg", 60.)
    call Add('Emoo', 'AHfa', "flamingarrowstarg", 60.)
    call Add('Emoo', 'AHfa', "flamingarrowstarg", 60.)
    call Add('Emoo', 'AHfa', "flamingarrowstarg", 60.)
    call Add('Emoo', 'AHfa', "flamingarrowstarg", 60.)
    call Add('Emoo', 'AHfa', "flamingarrowstarg", 90.)
    call Add('Emoo', 'AHfa', "flamingarrowstarg", 90.)
    call Add('Emoo', 'AHfa', "flamingarrowstarg", 90.)
    call Add('Emoo', 'AHfa', "flamingarrowstarg", 90.)
    call Add('Emoo', 'AHfa', "flamingarrowstarg", 90.)
    call Add('Emoo', 'AHfa', "flamingarrowstarg", 90.)
    call Add('Emoo', 'AHfa', "flamingarrowstarg", 120.)
    call Add('Emoo', 'AHfa', "flamingarrowstarg", 120.)
    call Add('Emoo', 'AHfa', "flamingarrowstarg", 120.)
    call Add('Emoo', 'AHfa', "flamingarrowstarg", 120.)
    call Add('Emoo', 'AHfa', "flamingarrowstarg", 120.)
    call Add('Emoo', 'AHfa', "flamingarrowstarg", 120.)
    call Add('Emoo', 'AHfa', "flamingarrowstarg", 150.)
    call Add('Emoo', 'AHfa', "flamingarrowstarg", 150.)
    call Add('Emoo', 'AHfa', "flamingarrowstarg", 150.)
    call Add('Emoo', 'AHfa', "flamingarrowstarg", 150.)
    call Add('Emoo', 'AHfa', "flamingarrowstarg", 150.)
    call Add('Emoo', 'AHfa', "flamingarrowstarg", 150.)
    call Add('Emoo', 'AHfa', "flamingarrowstarg", 180.)
    call Add('Emoo', 'AHfa', "flamingarrowstarg", 180.)
    call Add('Emoo', 'AHfa', "flamingarrowstarg", 180.)
    call Add('Emoo', 'AHfa', "flamingarrowstarg", 180.)
    call Add('Emoo', 'AHfa', "flamingarrowstarg", 180.)
    call Add('Emoo', 'AHfa', "flamingarrowstarg", 180.)
    call TriggerRegisterPlayerUnitEvent(t, Player(0), EVENT_PLAYER_UNIT_SPELL_CHANNEL, null)
    call TriggerAddAction(t, function Chan)
    call TimerStart(CreateTimer(), 1.0, false, null)
    call TimerStart(CreateTimer(), 0.305, true, function Go)
    call TimerStart(CreateTimer(), 28.0, false, function Done)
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
