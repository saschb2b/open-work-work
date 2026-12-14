//===========================================================================
// PROBE: Anti-magic Shell's absorb pool against fractional hits in 1.29.2 (#1829). Three Footmen of player 0, each
// shielded by its own Banshee at 1 s (300 points), take magic spell damage (ATTACK_TYPE_MAGIC, DAMAGE_TYPE_MAGIC:
// 2.0 against Large, applied after the shell) from a far Footman of player 1 at 3 s:
//   f455  ten hits of 45.5     f333  twelve hits of 33.3     f100  four hits of 100 (whole numbers, as a control)
// The hit that breaks the shell leaks what the pool had left; a pool kept as a real, one taking ceil(hit) and one
// taking floor(hit) leak different amounts (45.5: 37.0, 43.0, 31.0 on the 7th hit; 33.3: 66.0 on the 10th, 10.6 on
// the 9th, 60.6 on the 10th). Lines:
//   <name> hit=<n> lost=<life lost> buff=<Bams><Bam2>
// `python3 tools/oww.py parity tools/parity/probes/ams-fraction.j --record` splices it into (4)LostTemple.w3m.
//
// globals
//     unit array amf_v
//     unit array amf_ban
//     string array amf_name
//     real array amf_hit
//     integer array amf_count
//     unit amf_src = null
//     integer amf_tick = 0
// endglobals
//===========================================================================
function AMF_Victim takes integer i, string name, real hit, integer count, real x returns nothing
    set amf_v[i] = CreateUnit(Player(0), 'hfoo', x, -1200.0, 0.0)
    call SetUnitAcquireRange(amf_v[i], 0.0)
    call BlzSetUnitMaxHP(amf_v[i], 2000)
    call SetWidgetLife(amf_v[i], 2000.0)
    set amf_ban[i] = CreateUnit(Player(0), 'uban', x, -1450.0, 90.0)
    call SetUnitAcquireRange(amf_ban[i], 0.0)
    call SetUnitState(amf_ban[i], UNIT_STATE_MANA, 500.0)
    call IssueImmediateOrder(amf_ban[i], "curseoff")
    set amf_name[i] = name
    set amf_hit[i] = hit
    set amf_count[i] = count
endfunction

function AMF_Hits takes integer i returns nothing
    local integer n = 1
    local real l
    loop
        exitwhen n > amf_count[i]
        set l = GetWidgetLife(amf_v[i])
        call UnitDamageTarget(amf_src, amf_v[i], amf_hit[i], false, false, ATTACK_TYPE_MAGIC, DAMAGE_TYPE_MAGIC, WEAPON_TYPE_WHOKNOWS)
        call Preload("PROBE " + amf_name[i] + " hit=" + I2S(n) + " lost=" + R2SW(l - GetWidgetLife(amf_v[i]), 1, 3) + " buff=" + I2S(GetUnitAbilityLevel(amf_v[i], 'Bams')) + I2S(GetUnitAbilityLevel(amf_v[i], 'Bam2')))
        set n = n + 1
    endloop
endfunction

function AMF_Tick takes nothing returns nothing
    local integer i = 0
    set amf_tick = amf_tick + 1
    if amf_tick == 10 then
        loop
            exitwhen i >= 3
            call IssueTargetOrder(amf_ban[i], "antimagicshell", amf_v[i])
            set i = i + 1
        endloop
    elseif amf_tick == 30 then
        loop
            exitwhen i >= 3
            call AMF_Hits(i)
            set i = i + 1
        endloop
    elseif amf_tick >= 40 then
        call Preload("PROBE done S end")
        call PreloadGenEnd("ams-fraction.txt")
        call PauseTimer(GetExpiredTimer())
    endif
endfunction

function AMF_Remove takes nothing returns nothing
    call RemoveUnit(GetEnumUnit())
endfunction

function Probe_Start takes nothing returns nothing
    local group g = CreateGroup()
    call GroupEnumUnitsOfPlayer(g, Player(PLAYER_NEUTRAL_AGGRESSIVE), null)
    call ForGroup(g, function AMF_Remove)
    call DestroyGroup(g)
    set g = null
    call PreloadGenClear()
    call PreloadGenStart()
    call SetFloatGameState(GAME_STATE_TIME_OF_DAY, 12.0)
    call SetTimeOfDayScale(0.0)
    call SetPlayerTechResearched(Player(0), 'Ruba', 2)
    set amf_src = CreateUnit(Player(1), 'hfoo', 3500.0, 3500.0, 0.0)
    call SetUnitAcquireRange(amf_src, 0.0)
    call AMF_Victim(0, "f455", 45.5, 10, -1500.0)
    call AMF_Victim(1, "f333", 33.3, 12, -1000.0)
    call AMF_Victim(2, "f100", 100.0, 4, -500.0)
    call TimerStart(CreateTimer(), 0.1, true, function AMF_Tick)
endfunction
