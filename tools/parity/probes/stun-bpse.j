//===========================================================================
// PROBE: what a stunned or sleeping unit answers to scripts (issue #1785). A Mountain King Storm Bolts a Footman, a
// Tauren Chieftain War Stomps a Footman 150 away and a Dreadlord puts one to sleep, all at level 1 and at 0.5 s. Every 0.05 s
// each Footman's BPSE, BUsl and BUsp levels and IsUnitType STUNNED and SLEEPING are read, and a row is logged when
// one of them changes. A second Mountain King's Footman has BPSE removed with UnitRemoveAbility at 2.0 s and is
// ordered to move away; its rows also say whether it has moved 10 or more from where it stood at 2.0 s. The map's creeps are removed.
// `python3 tools/oww.py parity tools/parity/probes/stun-bpse.j --record` splices it into (4)LostTemple.w3m.
//
// globals
//     unit array sb_u
//     unit array sb_h
//     string array sb_name
//     string array sb_last
//     real sb_y = 0.0
//     integer sb_n = 0
//     integer sb_tick = 0
// endglobals
//===========================================================================
function SB_Add takes string name, integer hero, integer skill, real dist returns nothing
    local integer i = sb_n
    set sb_h[i] = CreateUnit(Player(0), hero, -3000.0 + I2R(i) * 700.0, -2000.0, 0.0)
    set sb_u[i] = CreateUnit(Player(1), 'hfoo', -3000.0 + I2R(i) * 700.0, -2000.0 + dist, 270.0)
    call SetUnitAcquireRange(sb_h[i], 0.0)
    call SetUnitAcquireRange(sb_u[i], 0.0)
    call SelectHeroSkill(sb_h[i], skill)
    call SetUnitState(sb_h[i], UNIT_STATE_MANA, 1000.0)
    set sb_name[i] = name
    set sb_last[i] = ""
    set sb_n = sb_n + 1
endfunction

function SB_B2S takes boolean b returns string
    if b then
        return "1"
    endif
    return "0"
endfunction

function SB_Log takes nothing returns nothing
    local integer i = 0
    local unit u
    local string s
    loop
        exitwhen i >= sb_n
        set u = sb_u[i]
        set s = "bpse=" + I2S(GetUnitAbilityLevel(u, 'BPSE')) + " busl=" + I2S(GetUnitAbilityLevel(u, 'BUsl')) + " busp=" + I2S(GetUnitAbilityLevel(u, 'BUsp')) + " stunned=" + SB_B2S(IsUnitType(u, UNIT_TYPE_STUNNED)) + " sleeping=" + SB_B2S(IsUnitType(u, UNIT_TYPE_SLEEPING))
        if i == 3 and sb_tick >= 40 then
            set s = s + " moved=" + SB_B2S(RAbsBJ(GetUnitY(u) - sb_y) >= 10.0)
        endif
        if s != sb_last[i] then
            call Preload("PROBE " + sb_name[i] + " t=" + R2SW(I2R(sb_tick) * 0.05, 1, 2) + " " + s)
            set sb_last[i] = s
        endif
        set i = i + 1
    endloop
    set u = null
endfunction

function SB_Tick takes nothing returns nothing
    set sb_tick = sb_tick + 1
    if sb_tick == 10 then
        call IssueTargetOrder(sb_h[0], "thunderbolt", sb_u[0])
        call IssueImmediateOrder(sb_h[1], "stomp")
        call IssueTargetOrder(sb_h[2], "sleep", sb_u[2])
        call IssueTargetOrder(sb_h[3], "thunderbolt", sb_u[3])
    elseif sb_tick == 40 then
        call Preload("PROBE bolt-removed t=2.00 remove=" + SB_B2S(UnitRemoveAbility(sb_u[3], 'BPSE')))
        set sb_y = GetUnitY(sb_u[3])
        call IssuePointOrder(sb_u[3], "move", GetUnitX(sb_u[3]), sb_y + 400.0)
    endif
    call SB_Log()
    if sb_tick == 200 then
        call Preload("PROBE done S end")
        call PreloadGenEnd("stun-bpse.txt")
        call PauseTimer(GetExpiredTimer())
    endif
endfunction

function SB_Remove takes nothing returns nothing
    call RemoveUnit(GetEnumUnit())
endfunction

function Probe_Start takes nothing returns nothing
    local group g = CreateGroup()
    call GroupEnumUnitsOfPlayer(g, Player(PLAYER_NEUTRAL_AGGRESSIVE), null)
    call ForGroup(g, function SB_Remove)
    call DestroyGroup(g)
    set g = null
    call PreloadGenClear()
    call PreloadGenStart()
    call SB_Add("storm-bolt", 'Hmkg', 'AHtb', 300.0)
    call SB_Add("war-stomp", 'Otch', 'AOws', 150.0)
    call SB_Add("sleep", 'Udre', 'AUsl', 300.0)
    call SB_Add("bolt-removed", 'Hmkg', 'AHtb', 300.0)
    call TimerStart(CreateTimer(), 0.05, true, function SB_Tick)
endfunction
