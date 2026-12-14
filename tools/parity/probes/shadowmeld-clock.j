// #2039 and #2347: hold the clock at each hour on Lost Temple. Sample a new Archer right after CreateUnit,
// an Archer that has already spent time at night, its wide sight and night regeneration, and natural creep sleep.
// The fog modifier belongs to the enemy viewer; the Archer's owner provides the sight sample.
// globals
//     integer sc_step = 0
//     real array sc_hour
//     unit sc_archer
//     unit sc_creep
// endglobals

function SC_Bit takes boolean value returns string
    if value then
        return "1"
    endif
    return "0"
endfunction

function SC_WideSight takes nothing returns boolean
    local real x = GetUnitX(sc_archer)
    local real y = GetUnitY(sc_archer)
    local player owner = Player(0)
    return IsVisibleToPlayer(x + 1056.0, y, owner) or IsVisibleToPlayer(x - 1056.0, y, owner) or IsVisibleToPlayer(x, y + 1056.0, owner) or IsVisibleToPlayer(x, y - 1056.0, owner)
endfunction

function SC_Advance takes nothing returns nothing
    local unit fresh
    local real tod = GetFloatGameState(GAME_STATE_TIME_OF_DAY)
    if sc_step > 0 then
        set fresh = CreateUnit(Player(0), 'earc', -1400.0, -2000.0, 0)
        call Preload("PROBE hour=" + R2SW(tod, 1, 5) + " new=" + SC_Bit(IsUnitInvisible(fresh, Player(1))) + " hide=" + SC_Bit(IssueImmediateOrder(fresh, "ambush")) + " standing=" + SC_Bit(IsUnitInvisible(sc_archer, Player(1))) + " wideSight=" + SC_Bit(SC_WideSight()) + " regen=" + SC_Bit(GetUnitState(sc_archer, UNIT_STATE_LIFE) > 101) + " sleep=" + SC_Bit(UnitIsSleeping(sc_creep)))
        call RemoveUnit(fresh)
        set fresh = null
    endif
    if sc_step == 15 then
        call Preload("PROBE done S end")
        call PreloadGenEnd("shadowmeld-clock.txt")
        call DestroyTimer(GetExpiredTimer())
        return
    endif
    call SetUnitState(sc_archer, UNIT_STATE_LIFE, 100)
    call SetFloatGameState(GAME_STATE_TIME_OF_DAY, sc_hour[sc_step])
    set sc_step = sc_step + 1
endfunction

function SC_Remove takes nothing returns nothing
    call RemoveUnit(GetEnumUnit())
endfunction

function Probe_Start takes nothing returns nothing
    local group creeps = CreateGroup()
    call GroupEnumUnitsOfPlayer(creeps, Player(PLAYER_NEUTRAL_AGGRESSIVE), null)
    call ForGroup(creeps, function SC_Remove)
    call DestroyGroup(creeps)
    set creeps = null
    call PreloadGenClear()
    call PreloadGenStart()
    call SuspendTimeOfDay(true)
    call FogModifierStart(CreateFogModifierRect(Player(1), FOG_OF_WAR_VISIBLE, Rect(-8000, -8000, 8000, 8000), true, false))
    set sc_archer = CreateUnit(Player(0), 'earc', -2600.0, -2000.0, 0)
    call SetUnitAcquireRange(sc_archer, 0.0)
    set sc_creep = CreateUnit(Player(PLAYER_NEUTRAL_AGGRESSIVE), 'nftb', 1755.7, -7052.6, 132.941)
    set sc_hour[0] = 0.0
    set sc_hour[1] = 5.990
    set sc_hour[2] = 6.000
    set sc_hour[3] = 6.005
    set sc_hour[4] = 6.009
    set sc_hour[5] = 6.010
    set sc_hour[6] = 6.011
    set sc_hour[7] = 12.0
    set sc_hour[8] = 17.990
    set sc_hour[9] = 18.000
    set sc_hour[10] = 18.005
    set sc_hour[11] = 18.009
    set sc_hour[12] = 18.010
    set sc_hour[13] = 18.011
    set sc_hour[14] = 18.020
    call TimerStart(CreateTimer(), 3.2, true, function SC_Advance)
endfunction
