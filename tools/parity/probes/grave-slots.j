// PROBE (#3076): where and when a Graveyard lays its corpses, beyond grave-corpses.j: after one of its five is taken, with
// other corpses beside it, on a blocked place, beside a second Graveyard, and as a building an Acolyte raised.
// Every corpse within 600 of a site is a row: the site's name, the seconds since the Graveyard stood (for "built": since
// its construct-finish event), the corpse's owner, its place from the Graveyard's and its facing. "taken" rows say when a
// corpse was removed.
//   plain    five corpses, the second removed at 70 s, the first and the fourth at 100 s
//   ghouls   two Ghoul corpses of a script's lie 100 and 240 from it before it comes
//   footmen  three Footman corpses do
//   farm     a Farm stands on the first place
//   west, east  two Graveyards 384 apart
//   built    an Acolyte builds it
// Run: tools/oww.py parity grave-slots --ensure --timeout 400 --stock <flat map>
//
// globals
//     timer gvs_clock = null
//     group gvs_seen = null
//     unit array gvs_grave
//     string array gvs_name
//     real array gvs_x
//     real array gvs_y
//     real array gvs_from
//     integer gvs_n = 0
//     unit array gvs_corpse
//     integer array gvs_site
//     integer gvs_corpses = 0
//     integer gvs_built = 0
// endglobals

function GVS_Clear takes nothing returns nothing
    call RemoveUnit(GetEnumUnit())
endfunction

function GVS_B takes boolean b returns string
    if b then
        return "true"
    endif
    return "false"
endfunction

function GVS_End takes nothing returns nothing
    call Preload("PROBE done S end")
    call PreloadGenEnd("grave-slots.txt")
endfunction

function GVS_Log takes integer i, string s returns nothing
    call Preload("PROBE " + gvs_name[i] + " " + R2SW(TimerGetElapsed(gvs_clock) - gvs_from[i], 1, 2) + " " + s)
endfunction

function GVS_Look takes nothing returns nothing
    local unit u = GetEnumUnit()
    local integer i = 1
    local integer k = 0
    local real best = 170.0
    local real d
    if IsUnitInGroup(u, gvs_seen) or IsUnitType(u, UNIT_TYPE_STRUCTURE) or GetUnitState(u, UNIT_STATE_LIFE) > 0.0 then
        set u = null
        return
    endif
    call GroupAddUnit(gvs_seen, u)
    loop
        exitwhen i > gvs_n
        set d = RAbsBJ(SquareRoot((GetUnitX(u) - gvs_x[i]) * (GetUnitX(u) - gvs_x[i]) + (GetUnitY(u) - gvs_y[i]) * (GetUnitY(u) - gvs_y[i])) - 250.0)
        if d < best then
            set best = d
            set k = i
        endif
        set i = i + 1
    endloop
    if k > 0 then
        set gvs_corpses = gvs_corpses + 1
        set gvs_corpse[gvs_corpses] = u
        set gvs_site[gvs_corpses] = k
        call GVS_Log(k, UnitId2String(GetUnitTypeId(u)) + " p" + I2S(GetPlayerId(GetOwningPlayer(u))) + " (" + R2SW(GetUnitX(u) - gvs_x[k], 1, 0) + "," + R2SW(GetUnitY(u) - gvs_y[k], 1, 0) + ") f" + R2SW(GetUnitFacing(u), 1, 0))
    endif
    set u = null
endfunction

function GVS_Poll takes nothing returns nothing
    local group g = CreateGroup()
    call GroupEnumUnitsInRect(g, GetWorldBounds(), null)
    call ForGroup(g, function GVS_Look)
    call DestroyGroup(g)
    set g = null
endfunction

function GVS_Site takes string name, real x, real y returns integer
    set gvs_n = gvs_n + 1
    set gvs_name[gvs_n] = name
    set gvs_x[gvs_n] = x
    set gvs_y[gvs_n] = y
    set gvs_from[gvs_n] = 0.0
    return gvs_n
endfunction

function GVS_Take takes integer i, integer k returns nothing
    local integer c = 1
    local integer n = 0
    loop
        exitwhen c > gvs_corpses
        if gvs_site[c] == i then
            set n = n + 1
            if n == k then
                call GVS_Log(i, "taken " + I2S(k))
                call RemoveUnit(gvs_corpse[c])
            endif
        endif
        set c = c + 1
    endloop
endfunction

function GVS_At70 takes nothing returns nothing
    call GVS_Take(1, 2)
endfunction

function GVS_At100 takes nothing returns nothing
    call GVS_Take(1, 1)
    call GVS_Take(1, 4)
endfunction

function GVS_Built takes nothing returns nothing
    if GetUnitTypeId(GetTriggerUnit()) == 'ugrv' then
        set gvs_x[gvs_built] = GetUnitX(GetTriggerUnit())
        set gvs_y[gvs_built] = GetUnitY(GetTriggerUnit())
        set gvs_from[gvs_built] = TimerGetElapsed(gvs_clock)
        call GVS_Log(gvs_built, "stands")
    endif
endfunction

function GVS_Raise takes nothing returns nothing
    call UnitSetConstructionProgress(GetTriggerUnit(), 97)
endfunction

function GVS_Go takes nothing returns nothing
    local integer i = 1
    local unit u
    local trigger t = CreateTrigger()
    call TimerStart(gvs_clock, 1000.0, false, null)
    loop
        exitwhen i > 6
        set gvs_grave[i] = CreateUnit(Player(0), 'ugrv', gvs_x[i], gvs_y[i], 270.0)
        set gvs_x[i] = GetUnitX(gvs_grave[i])
        set gvs_y[i] = GetUnitY(gvs_grave[i])
        set i = i + 1
    endloop
    call TimerStart(CreateTimer(), 0.05, true, function GVS_Poll)
    call TimerStart(CreateTimer(), 70.0, false, function GVS_At70)
    call TimerStart(CreateTimer(), 100.0, false, function GVS_At100)
    call TimerStart(CreateTimer(), 160.0, false, function GVS_End)
    call TriggerRegisterPlayerUnitEvent(t, Player(0), EVENT_PLAYER_UNIT_CONSTRUCT_START, null)
    call TriggerAddAction(t, function GVS_Raise)
    set t = CreateTrigger()
    call TriggerRegisterPlayerUnitEvent(t, Player(0), EVENT_PLAYER_UNIT_CONSTRUCT_FINISH, null)
    call TriggerAddAction(t, function GVS_Built)
    set u = CreateUnit(Player(0), 'uaco', gvs_x[gvs_built], gvs_y[gvs_built] - 300.0, 90.0)
    if not IssueBuildOrderById(u, 'ugrv', gvs_x[gvs_built], gvs_y[gvs_built]) then
        call GVS_Log(gvs_built, "refused")
    endif
    set u = null
endfunction

function GVS_Run takes nothing returns nothing
    local integer i
    set gvs_clock = CreateTimer()
    set gvs_seen = CreateGroup()
    call SetPlayerState(Player(0), PLAYER_STATE_RESOURCE_GOLD, 5000)
    call SetPlayerState(Player(0), PLAYER_STATE_RESOURCE_LUMBER, 5000)
    call SetPlayerState(Player(0), PLAYER_STATE_RESOURCE_FOOD_CAP, 90)
    call CreateUnit(Player(0), 'unpl', 2304.0, 2304.0, 270.0)
    call SetBlight(Player(0), 1536.0, 1536.0, 1200.0, true)
    set i = GVS_Site("plain", -1536.0, 1536.0)
    set i = GVS_Site("ghouls", 0.0, 1536.0)
    set i = GVS_Site("footmen", -1536.0, 0.0)
    set i = GVS_Site("farm", 0.0, 0.0)
    set i = GVS_Site("west", -1536.0, -1536.0)
    set i = GVS_Site("east", -1152.0, -1536.0)
    set gvs_built = GVS_Site("built", 1536.0, 1536.0)
    call CreateCorpse(Player(0), 'ugho', 100.0, 1536.0, 0.0)
    call CreateCorpse(Player(0), 'ugho', 0.0, 1296.0, 0.0)
    call CreateCorpse(Player(1), 'hfoo', -1436.0, 0.0, 0.0)
    call CreateCorpse(Player(1), 'hfoo', -1536.0, -240.0, 0.0)
    call CreateCorpse(Player(1), 'hfoo', -1536.0, 200.0, 0.0)
    call CreateUnit(Player(1), 'hhou', 0.0, 256.0, 270.0)
    call TimerStart(CreateTimer(), 0.5, false, function GVS_Go)
endfunction

function Probe_Start takes nothing returns nothing
    local group g = CreateGroup()
    local trigger t = CreateTrigger()
    call GroupEnumUnitsInRect(g, bj_mapInitialPlayableArea, null)
    call ForGroup(g, function GVS_Clear)
    call DestroyGroup(g)
    call PreloadGenClear()
    call PreloadGenStart()
    call TriggerRegisterTimerEvent(t, 0.5, false)
    call TriggerAddAction(t, function GVS_Run)
endfunction
