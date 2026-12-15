// #2347 on Lost Temple. Import war3mapMisc.txt with [Misc], Dawn=5 and Dusk=19.
// Slow the running clock so the two boundary offsets and each gameplay consumer can be sampled separately.
// globals
//     integer sr_tick = 0
//     unit sr_archer
//     unit sr_creep
// endglobals

function SR_Bit takes boolean value returns string
    if value then
        return "1"
    endif
    return "0"
endfunction

function SR_Tick takes nothing returns nothing
    local real tod = GetFloatGameState(GAME_STATE_TIME_OF_DAY)
    local real x = GetUnitX(sr_archer)
    local real y = GetUnitY(sr_archer)
    local real life = GetUnitState(sr_archer, UNIT_STATE_LIFE)
    local unit fresh = CreateUnit(Player(0), 'earc', -1400, -2000, 0)
    local boolean wide = IsVisibleToPlayer(x + 1056, y, Player(0)) or IsVisibleToPlayer(x - 1056, y, Player(0)) or IsVisibleToPlayer(x, y + 1056, Player(0)) or IsVisibleToPlayer(x, y - 1056, Player(0))
    call Preload("PROBE hour=" + R2SW(tod, 1, 6) + " new=" + SR_Bit(IsUnitInvisible(fresh, Player(1))) + " standing=" + SR_Bit(IsUnitInvisible(sr_archer, Player(1))) + " sight=" + SR_Bit(wide) + " life=" + R2SW(life, 1, 3) + " sleep=" + SR_Bit(UnitIsSleeping(sr_creep)))
    call RemoveUnit(fresh)
    set fresh = null
    set sr_tick = sr_tick + 1
    if sr_tick == 44 then
        call SetFloatGameState(GAME_STATE_TIME_OF_DAY, 4.995)
    elseif sr_tick == 88 then
        call Preload("PROBE done S end")
        call PreloadGenEnd("shadowmeld-running.txt")
        call DestroyTimer(GetExpiredTimer())
    endif
endfunction

function SR_Remove takes nothing returns nothing
    call RemoveUnit(GetEnumUnit())
endfunction

function Probe_Start takes nothing returns nothing
    local group creeps = CreateGroup()
    call GroupEnumUnitsOfPlayer(creeps, Player(PLAYER_NEUTRAL_AGGRESSIVE), null)
    call ForGroup(creeps, function SR_Remove)
    call DestroyGroup(creeps)
    set creeps = null
    call PreloadGenClear()
    call PreloadGenStart()
    call SetFloatGameState(GAME_STATE_TIME_OF_DAY, 18.995)
    call SetTimeOfDayScale(0.05)
    call FogModifierStart(CreateFogModifierRect(Player(1), FOG_OF_WAR_VISIBLE, Rect(-8000, -8000, 8000, 8000), true, false))
    set sr_archer = CreateUnit(Player(0), 'earc', -2600, -2000, 0)
    call SetUnitAcquireRange(sr_archer, 0)
    call SetUnitState(sr_archer, UNIT_STATE_LIFE, 100)
    set sr_creep = CreateUnit(Player(PLAYER_NEUTRAL_AGGRESSIVE), 'nftb', 1755.7, -7052.6, 132.941)
    call TimerStart(CreateTimer(), 0.25, true, function SR_Tick)
endfunction
