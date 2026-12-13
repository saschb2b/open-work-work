//===========================================================================
// PROBE (issue #581, part 2): the rules by which 1.29.2's creep casters (Neutral Hostile, no AI script anywhere) use
// Defend, Immolation, Resurrection, Animate Dead, Ancestral Spirit, Healing Spray, Stone Form and Bear Form. 23
// scenes one after another near the map's middle, every unit removed between them; enemies are player 0's, with 1500
// life so a fight lasts. Heroes are level 10 with the spell learned three times; Defend, Bear Form and Ancestral
// Spirit are researched. Where a scene steps life, it sets the stepped units to a falling share of their life every
// 3 s, logged as "step". Logs, with the time since the scene began: every Neutral Hostile spell effect and every
// order of theirs other than attack, move, smart and stop, with the unit's life and its nearest enemy; the first hit
// each creep takes. The results (2026-12-13) are in docs/games/warcraft-3/ai-spell-casting.md, "Measured in 1.29.2".
//
// This is a whole war3map.j. Put it into a map whose middle is open ground and run it in 1.29.2 (about 8 minutes):
//   build/bin/maptool -script MAP.w3x -data War3.mpq -data War3x.mpq -j tools/parity/probes/ai-cast-left-out-2.j \
//       -save build/retail/ai-cast-left-out-2.w3x
//   python3 tools/oww.py retail build/retail/ai-cast-left-out-2.w3x --result ai-cast-left-out-2.txt --timeout 700
// and read the lines with grep -o 'PR [^"]*' build/retail/ai-cast-left-out-2.txt.
//===========================================================================
globals
    timer pclock = CreateTimer()
    integer pseq = 0
    integer lo_scene = 0
    group lo_units = CreateGroup()
    timer lo_steps = CreateTimer()
    group lo_step_group = CreateGroup()
    real lo_frac = 1.0
    real lo_stepv = 0.0
    string lo_name = ""
endglobals

function L takes string s returns nothing
    set pseq = pseq + 1
    call Preload("PR " + R2SW(TimerGetElapsed(pclock), 1, 3) + " #" + I2S(pseq) + " " + s)
endfunction

function LoLog takes string s returns nothing
    call L(lo_name + " " + s)
endfunction

function LoLife takes unit u returns string
    return R2SW(100.0 * GetWidgetLife(u) / GetUnitState(u, UNIT_STATE_MAX_LIFE), 1, 1) + "%"
endfunction

// The distance to the nearest live unit of player 0 within 2000, 99999 when there is none.
function LoNear takes unit u returns string
    local group g = CreateGroup()
    local unit e
    local real best = 99999.0
    local real d
    call GroupEnumUnitsInRange(g, GetUnitX(u), GetUnitY(u), 2000.0, null)
    loop
        set e = FirstOfGroup(g)
        exitwhen e == null
        if GetOwningPlayer(e) == Player(0) and GetWidgetLife(e) > 0.405 then
            set d = SquareRoot((GetUnitX(e) - GetUnitX(u)) * (GetUnitX(e) - GetUnitX(u)) + (GetUnitY(e) - GetUnitY(u)) * (GetUnitY(e) - GetUnitY(u)))
            if d < best then
                set best = d
            endif
        endif
        call GroupRemoveUnit(g, e)
    endloop
    call DestroyGroup(g)
    return I2S(R2I(best))
endfunction

function LoCast takes nothing returns nothing
    local unit t = GetSpellTargetUnit()
    local string tn = ""
    if t != null then
        set tn = " target=" + GetUnitName(t) + "(" + LoLife(t) + ")"
    endif
    call LoLog("cast " + GetUnitName(GetTriggerUnit()) + " spell=" + GetObjectName(GetSpellAbilityId()) + " life=" + LoLife(GetTriggerUnit()) + " near=" + LoNear(GetTriggerUnit()) + tn)
endfunction

function LoOrder takes nothing returns nothing
    local string o = OrderId2String(GetIssuedOrderId())
    if o == null then
        set o = "#" + I2S(GetIssuedOrderId())
    endif
    if o != "attack" and o != "move" and o != "smart" and o != "stop" then
        call LoLog("order " + GetUnitName(GetTriggerUnit()) + " o=" + o + " life=" + LoLife(GetTriggerUnit()) + " near=" + LoNear(GetTriggerUnit()))
    endif
endfunction

function LoDamaged takes nothing returns nothing
    call LoLog("hit " + GetUnitName(GetTriggerUnit()) + " by " + GetUnitName(GetEventDamageSource()) + " life=" + LoLife(GetTriggerUnit()))
    call DestroyTrigger(GetTriggeringTrigger())
endfunction

// The first hit a creep takes, logged once: when its fight began.
function LoFirstHit takes unit u returns nothing
    local trigger t = CreateTrigger()
    call TriggerRegisterUnitEvent(t, u, EVENT_UNIT_DAMAGED)
    call TriggerAddAction(t, function LoDamaged)
endfunction

function LoStepOne takes nothing returns nothing
    call SetWidgetLife(GetEnumUnit(), GetUnitState(GetEnumUnit(), UNIT_STATE_MAX_LIFE) * lo_frac)
endfunction

function LoStep takes nothing returns nothing
    if lo_stepv > 0.0 and lo_frac > 0.1 then
        set lo_frac = lo_frac - lo_stepv
        call ForGroup(lo_step_group, function LoStepOne)
        call LoLog("step life=" + R2SW(lo_frac * 100.0, 1, 1) + "%")
    endif
endfunction

function LoClear takes nothing returns nothing
    call RemoveUnit(GetEnumUnit())
endfunction

// A unit of `p`; `life` over 1 is its max and current life, a share of its life under 1, its own at 0. A creep is
// awake, has full mana and logs its first hit.
function LoAdd takes player p, integer id, real x, real y, real life returns unit
    local unit u = CreateUnit(p, id, x, y, 0.0)
    if life > 1.0 then
        call BlzSetUnitMaxHP(u, R2I(life))
        call SetWidgetLife(u, life)
    elseif life > 0.0 then
        call SetWidgetLife(u, GetUnitState(u, UNIT_STATE_MAX_LIFE) * life)
    endif
    if p == Player(PLAYER_NEUTRAL_AGGRESSIVE) then
        call UnitAddSleepPerm(u, false)
        call SetUnitState(u, UNIT_STATE_MANA, GetUnitState(u, UNIT_STATE_MAX_MANA))
        call LoFirstHit(u)
    endif
    call GroupAddUnit(lo_units, u)
    return u
endfunction

function LoHero takes integer id, real x, real y, integer a returns unit
    local unit u = LoAdd(Player(PLAYER_NEUTRAL_AGGRESSIVE), id, x, y, 0.0)
    call SetHeroLevel(u, 10, false)
    call SelectHeroSkill(u, a)
    call SelectHeroSkill(u, a)
    call SelectHeroSkill(u, a)
    call SetUnitState(u, UNIT_STATE_MANA, GetUnitState(u, UNIT_STATE_MAX_MANA))
    return u
endfunction

// `n` dead creeps of type `id` in a column from (x, y), 70 apart.
function LoCorpses takes integer id, integer n, real x, real y returns nothing
    local integer i = 0
    loop
        exitwhen i >= n
        call KillUnit(LoAdd(Player(PLAYER_NEUTRAL_AGGRESSIVE), id, x, y + 70.0 * I2R(i), 0.0))
        set i = i + 1
    endloop
endfunction

// `n` paused creep Footmen at `life` of their life, stepped by LoStep.
function LoFriends takes integer n, real life returns nothing
    local integer i = 0
    local unit u
    loop
        exitwhen i >= n
        set u = LoAdd(Player(PLAYER_NEUTRAL_AGGRESSIVE), 'hfoo', -250.0, 250.0 + 60.0 * I2R(i), life)
        call PauseUnit(u, true)
        call GroupAddUnit(lo_step_group, u)
        set i = i + 1
    endloop
endfunction

function LoFoe takes integer id, real x, real y, real life returns unit
    return LoAdd(Player(0), id, x, y, life)
endfunction

// `n` enemy Footmen in a column at x = 0, 70 apart.
function LoFoes takes integer n returns nothing
    local integer i = 0
    loop
        exitwhen i >= n
        call LoFoe('hfoo', 0.0, 70.0 * I2R(i) - 175.0, 1500.0)
        set i = i + 1
    endloop
endfunction

// `n` creep Druids of the Claw in a column at x = -300, 80 apart.
function LoDruids takes integer n returns nothing
    local integer i = 0
    loop
        exitwhen i >= n
        call LoAdd(Player(PLAYER_NEUTRAL_AGGRESSIVE), 'edoc', -300.0, 80.0 * I2R(i) - 40.0 * I2R(n - 1), 0.0)
        set i = i + 1
    endloop
endfunction

function LoScene takes nothing returns nothing
    local real len = 20.0
    local player n = Player(PLAYER_NEUTRAL_AGGRESSIVE)
    local unit u
    call ForGroup(lo_units, function LoClear)
    call GroupClear(lo_units)
    call GroupClear(lo_step_group)
    set lo_stepv = 0.0
    set lo_scene = lo_scene + 1
    call TimerStart(pclock, 100000.0, false, null)
    if lo_scene <= 2 then
        // Defend: two creep Footmen against two Riflemen (Piercing), then against two Footmen (Normal).
        set len = 25.0
        call LoAdd(n, 'hfoo', -300.0, -40.0, 0.0)
        call LoAdd(n, 'hfoo', -300.0, 40.0, 0.0)
        if lo_scene == 1 then
            set lo_name = "defrifle"
            call LoFoe('hrif', 200.0, -40.0, 1500.0)
            call LoFoe('hrif', 200.0, 40.0, 1500.0)
        else
            set lo_name = "deffoot"
            call LoFoe('hfoo', 200.0, -40.0, 1500.0)
            call LoFoe('hfoo', 200.0, 40.0, 1500.0)
        endif
    elseif lo_scene <= 4 then
        // Immolation: a Demon Hunter against two, then three Footmen.
        set lo_name = "immo" + I2S(lo_scene - 1)
        call LoHero('Edem', -300.0, 0.0, 'AEim')
        call LoFoes(lo_scene - 1)
    elseif lo_scene <= 8 then
        // Resurrection beside five and six dead Footmen, in a fight and out of one.
        set lo_name = "res" + I2S(5 + ModuloInteger(lo_scene - 5, 2))
        call LoCorpses('hfoo', 5 + ModuloInteger(lo_scene - 5, 2), -250.0, -150.0)
        call LoHero('Hpal', -350.0, 0.0, 'AHre')
        if lo_scene <= 6 then
            call LoFoe('hfoo', 0.0, 0.0, 1500.0)
        else
            set lo_name = lo_name + "calm"
        endif
    elseif lo_scene <= 11 then
        // Animate Dead beside five and six dead Footmen in a fight, and six out of one.
        set lo_name = "ani" + I2S(lo_scene - 4)
        call LoCorpses('hfoo', IMinBJ(lo_scene - 4, 6), -250.0, -150.0)
        call LoHero('Udea', -350.0, 0.0, 'AUan')
        if lo_scene <= 10 then
            call LoFoe('hfoo', 0.0, 0.0, 1500.0)
        else
            set lo_name = "ani6calm"
        endif
    elseif lo_scene <= 13 then
        // Ancestral Spirit beside one dead Tauren, in a fight and out of one.
        set lo_name = "anc1"
        call LoCorpses('otau', 1, -250.0, -100.0)
        call LoAdd(n, 'ospw', -350.0, 0.0, 0.0)
        if lo_scene == 12 then
            call LoFoe('hfoo', 0.0, 0.0, 1500.0)
        else
            set lo_name = "anc1calm"
        endif
    elseif lo_scene <= 16 then
        // Healing Spray: one paused friend from 61% down 1% every 3 s, in a fight and out of one; four friends from
        // 90% down 5% every 3 s in a fight.
        set len = 30.0
        call LoHero('Nalc', -350.0, 0.0, 'ANhs')
        if lo_scene == 16 then
            set lo_name = "spray4"
            call LoFoe('hfoo', 0.0, 0.0, 1500.0)
            call LoFriends(4, 0.9)
            set lo_frac = 0.95
            set lo_stepv = 0.05
        else
            set lo_name = "spray1"
            if lo_scene == 14 then
                call LoFoe('hfoo', 0.0, 0.0, 1500.0)
            else
                set lo_name = "spray1calm"
            endif
            call LoFriends(1, 0.9)
            set lo_frac = 0.62
            set lo_stepv = 0.01
        endif
    elseif lo_scene <= 18 then
        // Stone Form out of a fight: a Gargoyle alone at 80%, then at 70% of its life.
        set len = 10.0
        set lo_name = "stone" + I2S(250 - 10 * lo_scene) + "calm"
        call LoAdd(n, 'ugar', -300.0, 0.0, I2R(25 - lo_scene) / 10.0)
    elseif lo_scene == 19 then
        // Stone Form in a fight: a Gargoyle shot by a Rifleman, stepped from 44% down 1% every 3 s.
        set lo_name = "stonefight"
        set u = LoAdd(n, 'ugar', -300.0, 0.0, 0.0)
        call GroupAddUnit(lo_step_group, u)
        call LoFoe('hrif', 0.0, 0.0, 50000.0)
        set lo_frac = 0.45
        set lo_stepv = 0.01
    elseif lo_scene <= 22 then
        // Bear Form: one, two and three Druids of the Claw against three Footmen.
        set len = 15.0
        set lo_name = "bear" + I2S(lo_scene - 19) + "v3"
        call LoDruids(lo_scene - 19)
        call LoFoes(3)
    elseif lo_scene == 23 then
        // Bear Form out of a fight: two Druids of the Claw alone.
        set len = 10.0
        set lo_name = "bear2calm"
        call LoDruids(2)
    else
        call L("END")
        call PreloadGenEnd("ai-cast-left-out-2.txt")
        return
    endif
    call LoLog("start")
    call LoStep()
    call TimerStart(lo_steps, 3.0, true, function LoStep)
    call TimerStart(CreateTimer(), len, false, function LoScene)
endfunction

function LoEvent takes player p, playerunitevent e, code c returns nothing
    local trigger t = CreateTrigger()
    call TriggerRegisterPlayerUnitEvent(t, p, e, null)
    call TriggerAddAction(t, c)
endfunction

function main takes nothing returns nothing
    local player n = Player(PLAYER_NEUTRAL_AGGRESSIVE)
    call InitBlizzard()
    call PreloadGenClear()
    call PreloadGenStart()
    call SetFloatGameState(GAME_STATE_TIME_OF_DAY, 12.0)
    call SetTimeOfDayScale(0.0)
    call SetPlayerTechResearched(n, 'Redc', 2)
    call SetPlayerTechResearched(n, 'Rhde', 1)
    call SetPlayerTechResearched(n, 'Rowt', 2)
    call LoEvent(n, EVENT_PLAYER_UNIT_SPELL_EFFECT, function LoCast)
    call LoEvent(n, EVENT_PLAYER_UNIT_ISSUED_ORDER, function LoOrder)
    call LoEvent(n, EVENT_PLAYER_UNIT_ISSUED_TARGET_ORDER, function LoOrder)
    call LoEvent(n, EVENT_PLAYER_UNIT_ISSUED_POINT_ORDER, function LoOrder)
    call TimerStart(CreateTimer(), 3.0, false, function LoScene)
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
