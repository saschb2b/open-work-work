//===========================================================================
// PROBE: more non-hero unit abilities, one scene each on a 1100 grid, player 0 with every research against player 1
// units with acquisition range 0 (the map's creeps are removed):
//   militia  - a Peasant beside a Town Hall orders militia at 1 s; its unit type whenever it changes.
//   unsummon - an Acolyte unsummons a finished Ziggurat at 1 s; player 0's gold and the Ziggurat's life every 2 s.
//   detonate - a Wisp detonates at 1 s beside a Sorceress with 200 mana; her mana and the Wisp at 2 s.
//   spirit   - a Spirit Walker casts ancestralspirit on a Tauren killed at 0.5 s; the Tauren's life when it lives.
//   skeleton - a Necromancer with Skeletal Mastery raises two corpses at 3 s; its skeletons at 5 s and at 46 s.
//   invis    - a Sorceress makes a Footman invisible at 1 s, which attacks at 4 s; Binv and invisibility changes.
//   flare    - a Mortar Team flares at 2 s onto an enemy Shade; the Shade's invisibility to player 0 when it changes.
//   stations - a Burrow orders battlestations at 1 s with three Peons near; the Peons hidden every 0.5 s to 6 s.
//   defend   - an Archer attacks a Footman with Defend on, another a plain Footman, from 2 s; Bdef, hits, damage.
// `python3 tools/oww.py parity tools/parity/probes/unit-misc-abilities-2.j --record` splices it into (4)LostTemple.w3m.
//
// globals
//     integer un_tick = 0
//     unit un_pea = null
//     integer un_peat = 0
//     unit un_aco = null
//     unit un_zig = null
//     integer un_gold0 = 0
//     unit un_wisp = null
//     unit un_sor = null
//     unit un_spw = null
//     unit un_tau = null
//     boolean un_taul = false
//     unit un_nec = null
//     unit un_c1 = null
//     unit un_c2 = null
//     unit un_isor = null
//     unit un_ifoot = null
//     unit un_ivic = null
//     integer un_ibuf = 0
//     boolean un_iinv = false
//     unit un_mort = null
//     unit un_shade = null
//     boolean un_sinv = true
//     unit un_bur = null
//     unit array un_peon
//     unit array un_dv
//     unit array un_da
//     integer array un_dh
//     real array un_dd
// endglobals
//===========================================================================
function B2S takes boolean b returns string
    if b then
        return "1"
    endif
    return "0"
endfunction

function UN_P takes string s returns nothing
    call Preload("PROBE " + s + " t=" + I2S(un_tick))
endfunction

function UN_At takes integer p, integer id, integer scene, real dx, real dy returns unit
    local real x = -2750.0 + I2R(ModuloInteger(scene, 6)) * 1100.0 + dx
    local real y = -2200.0 + I2R(scene / 6) * 1100.0 + dy
    local unit u = CreateUnit(Player(p), id, x, y, 90.0)
    call SetUnitAcquireRange(u, 0.0)
    return u
endfunction

function UN_Count takes integer id returns integer
    local group g = CreateGroup()
    local integer n = 0
    local unit u
    call GroupEnumUnitsOfPlayer(g, Player(0), null)
    loop
        set u = FirstOfGroup(g)
        exitwhen u == null
        if GetUnitTypeId(u) == id and not IsUnitType(u, UNIT_TYPE_DEAD) then
            set n = n + 1
        endif
        call GroupRemoveUnit(g, u)
    endloop
    call DestroyGroup(g)
    set g = null
    return n
endfunction

function UN_Damaged takes nothing returns nothing
    local integer i = 0
    loop
        exitwhen i >= 2
        if GetTriggerUnit() == un_dv[i] then
            set un_dh[i] = un_dh[i] + 1
            set un_dd[i] = un_dd[i] + GetEventDamage()
        endif
        set i = i + 1
    endloop
endfunction

function UN_Watch takes nothing returns nothing
    local boolean b
    if GetUnitTypeId(un_pea) != un_peat then
        set un_peat = GetUnitTypeId(un_pea)
        call UN_P("militia type=" + I2S(un_peat))
    endif
    if GetUnitAbilityLevel(un_ifoot, 'Binv') != un_ibuf then
        set un_ibuf = GetUnitAbilityLevel(un_ifoot, 'Binv')
        call UN_P("invis buff=" + I2S(un_ibuf))
    endif
    set b = IsUnitInvisible(un_ifoot, Player(1))
    if b != un_iinv then
        set un_iinv = b
        call UN_P("invis invisible=" + B2S(b))
    endif
    set b = IsUnitInvisible(un_shade, Player(0))
    if b != un_sinv then
        set un_sinv = b
        call UN_P("flare invisible=" + B2S(b))
    endif
    if not un_taul and un_tick > 5 and not IsUnitType(un_tau, UNIT_TYPE_DEAD) then
        set un_taul = true
        call UN_P("spirit alive life=" + R2SW(GetWidgetLife(un_tau), 1, 0) + " mana=" + R2SW(GetUnitState(un_spw, UNIT_STATE_MANA), 1, 0))
    endif
endfunction

function UN_Tick takes nothing returns nothing
    local integer i = 0
    local integer n = 0
    set un_tick = un_tick + 1
    call UN_Watch()
    if un_tick == 5 then
        call KillUnit(un_tau)
        call KillUnit(un_c1)
        call KillUnit(un_c2)
    elseif un_tick == 10 then
        call UN_P("militia order=" + B2S(IssueImmediateOrder(un_pea, "militia")))
        set un_gold0 = GetPlayerState(Player(0), PLAYER_STATE_RESOURCE_GOLD)
        call UN_P("unsummon order=" + B2S(IssueTargetOrder(un_aco, "unsummon", un_zig)))
        call UN_P("detonate mana=" + R2SW(GetUnitState(un_sor, UNIT_STATE_MANA), 1, 0) + " order=" + B2S(IssueImmediateOrder(un_wisp, "detonate")))
        call UN_P("invis order=" + B2S(IssueTargetOrder(un_isor, "invisibility", un_ifoot)))
        call UN_P("stations order=" + B2S(IssueImmediateOrder(un_bur, "battlestations")))
        call UN_P("defend order=" + B2S(IssueImmediateOrder(un_dv[0], "defend")))
    elseif un_tick == 15 then
        call UN_P("defend buff=" + I2S(GetUnitAbilityLevel(un_dv[0], 'Bdef')))
    elseif un_tick == 20 then
        call UN_P("detonate after mana=" + R2SW(GetUnitState(un_sor, UNIT_STATE_MANA), 1, 0) + " wisp=" + B2S(not IsUnitType(un_wisp, UNIT_TYPE_DEAD)))
        call UN_P("flare order=" + B2S(IssuePointOrder(un_mort, "flare", GetUnitX(un_shade), GetUnitY(un_shade))))
        call IssueTargetOrder(un_da[0], "attack", un_dv[0])
        call IssueTargetOrder(un_da[1], "attack", un_dv[1])
    elseif un_tick == 30 then
        if IssueTargetOrder(un_spw, "ancestralspirittarget", un_tau) then
            call UN_P("spirit order=target")
        else
            call UN_P("spirit order=" + B2S(IssueTargetOrder(un_spw, "ancestralspirit", un_tau)))
        endif
        call UN_P("skeleton order=" + B2S(IssueImmediateOrder(un_nec, "raisedead")))
    elseif un_tick == 40 then
        call IssueTargetOrder(un_ifoot, "attack", un_ivic)
    elseif un_tick == 50 then
        call UN_P("skeleton warriors=" + I2S(UN_Count('uske')) + " mages=" + I2S(UN_Count('uskm')))
    elseif un_tick == 140 then
        call UN_P("defend hits=" + I2S(un_dh[0]) + " dmg=" + R2SW(un_dd[0], 1, 1) + " plain hits=" + I2S(un_dh[1]) + " dmg=" + R2SW(un_dd[1], 1, 1))
        call UN_P("defend buff=" + I2S(GetUnitAbilityLevel(un_dv[0], 'Bdef')))
        call IssueImmediateOrder(un_da[0], "stop")
        call IssueImmediateOrder(un_da[1], "stop")
    elseif un_tick == 460 then
        call UN_P("skeleton warriors=" + I2S(UN_Count('uske')) + " mages=" + I2S(UN_Count('uskm')))
    endif
    if un_tick >= 10 and un_tick <= 60 and ModuloInteger(un_tick, 5) == 0 then
        loop
            exitwhen i >= 3
            if IsUnitHidden(un_peon[i]) then
                set n = n + 1
            endif
            set i = i + 1
        endloop
        call UN_P("stations hidden=" + I2S(n))
    endif
    if un_tick >= 10 and un_tick <= 400 and ModuloInteger(un_tick, 20) == 0 then
        call UN_P("unsummon gold=" + I2S(GetPlayerState(Player(0), PLAYER_STATE_RESOURCE_GOLD) - un_gold0) + " life=" + R2SW(GetWidgetLife(un_zig), 1, 0) + " alive=" + B2S(not IsUnitType(un_zig, UNIT_TYPE_DEAD)))
    endif
    if un_tick == 700 then
        call Preload("PROBE done S end")
        call PreloadGenEnd("unit-misc-abilities-2.txt")
        call PauseTimer(GetExpiredTimer())
    endif
endfunction

function UN_Remove takes nothing returns nothing
    call RemoveUnit(GetEnumUnit())
endfunction

function Probe_Start takes nothing returns nothing
    local group g = CreateGroup()
    local trigger t = CreateTrigger()
    local integer i = 0
    call GroupEnumUnitsOfPlayer(g, Player(PLAYER_NEUTRAL_AGGRESSIVE), null)
    call ForGroup(g, function UN_Remove)
    call DestroyGroup(g)
    set g = null
    call PreloadGenClear()
    call PreloadGenStart()
    call SetFloatGameState(GAME_STATE_TIME_OF_DAY, 12.0)
    call SetTimeOfDayScale(0.0)
    call SetPlayerTechResearched(Player(0), 'Rowt', 2)
    call SetPlayerTechResearched(Player(0), 'Rusm', 1)
    call SetPlayerTechResearched(Player(0), 'Rhst', 2)
    call SetPlayerTechResearched(Player(0), 'Rhfl', 1)
    call SetPlayerTechResearched(Player(0), 'Rhde', 1)
    call SetPlayerState(Player(0), PLAYER_STATE_RESOURCE_GOLD, 1000)
    call SetPlayerState(Player(0), PLAYER_STATE_RESOURCE_LUMBER, 1000)
    // militia
    call UN_At(0, 'htow', 0, 0.0, 0.0)
    set un_pea = UN_At(0, 'hpea', 0, 350.0, 0.0)
    set un_peat = GetUnitTypeId(un_pea)
    // unsummon
    set un_zig = UN_At(0, 'uzig', 1, 0.0, 0.0)
    set un_aco = UN_At(0, 'uaco', 1, 250.0, 0.0)
    // detonate
    set un_wisp = UN_At(0, 'ewsp', 2, 0.0, 0.0)
    set un_sor = UN_At(1, 'hsor', 2, 100.0, 0.0)
    call SetUnitState(un_sor, UNIT_STATE_MANA, 200.0)
    call IssueImmediateOrder(un_sor, "slowoff")
    // spirit
    set un_spw = UN_At(0, 'ospw', 3, 0.0, 0.0)
    call SetUnitState(un_spw, UNIT_STATE_MANA, 400.0)
    set un_tau = UN_At(0, 'otau', 3, 200.0, 0.0)
    // skeleton
    set un_nec = UN_At(0, 'unec', 4, 0.0, 0.0)
    call IssueImmediateOrder(un_nec, "raisedeadoff")
    set un_c1 = UN_At(1, 'hfoo', 4, 150.0, 0.0)
    set un_c2 = UN_At(1, 'hfoo', 4, 150.0, 150.0)
    // invis
    set un_isor = UN_At(0, 'hsor', 5, 0.0, 0.0)
    call IssueImmediateOrder(un_isor, "slowoff")
    call SetUnitState(un_isor, UNIT_STATE_MANA, 300.0)
    set un_ifoot = UN_At(0, 'hfoo', 5, 150.0, 0.0)
    set un_ivic = UN_At(1, 'hfoo', 5, 150.0, 300.0)
    // flare
    set un_mort = UN_At(0, 'hmtm', 6, 0.0, 0.0)
    set un_shade = UN_At(1, 'ushd', 6, 600.0, 0.0)
    set un_sinv = IsUnitInvisible(un_shade, Player(0))
    call UN_P("flare start invisible=" + B2S(un_sinv))
    // stations
    set un_bur = UN_At(0, 'otrb', 7, 0.0, 0.0)
    loop
        exitwhen i >= 3
        set un_peon[i] = UN_At(0, 'opeo', 7, 300.0 + I2R(i) * 100.0, 300.0)
        set i = i + 1
    endloop
    // defend
    set i = 0
    loop
        exitwhen i >= 2
        set un_dv[i] = UN_At(0, 'hfoo', 8 + i, 0.0, 0.0)
        call BlzSetUnitMaxHP(un_dv[i], 5000)
        call SetWidgetLife(un_dv[i], 5000.0)
        set un_da[i] = UN_At(1, 'earc', 8 + i, 0.0, 400.0)
        set un_dh[i] = 0
        set un_dd[i] = 0.0
        call TriggerRegisterUnitEvent(t, un_dv[i], EVENT_UNIT_DAMAGED)
        set i = i + 1
    endloop
    call TriggerAddAction(t, function UN_Damaged)
    set t = null
    call TimerStart(CreateTimer(), 0.1, true, function UN_Tick)
endfunction
