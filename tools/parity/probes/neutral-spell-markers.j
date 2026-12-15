// #1786. Sample the wave without Haze and both ends of a full Life Drain.
// globals
// unit nm_b = null
// unit nm_d = null
// unit nm_f = null
// unit nm_t = null
// integer nm_i = 0
// string nm_last = ""
// endglobals

function Nm_Clear takes nothing returns nothing
    call RemoveUnit(GetEnumUnit())
endfunction

function Nm_Tick takes nothing returns nothing
    local string row = I2S(GetUnitAbilityLevel(nm_f, 'BNbf')) + " " + I2S(GetUnitAbilityLevel(nm_d, 'Bdcl')) + " " + I2S(GetUnitAbilityLevel(nm_t, 'Bdtl'))
    if row != nm_last then
        call Preload("PROBE " + I2S(nm_i) + " " + row)
        set nm_last = row
    endif
    if nm_i == 0 then
        call IssueTargetOrder(nm_d, "drain", nm_t)
        call IssuePointOrder(nm_b, "breathoffire", 1200., -1200.)
    elseif nm_i == 1000 then
        call PauseTimer(GetExpiredTimer())
        call Preload("PROBE done S end")
        call PreloadGenEnd("neutral-spell-markers.txt")
    endif
    set nm_i = nm_i + 1
endfunction

function Probe_Start takes nothing returns nothing
    local group g = CreateGroup()
    call PreloadGenClear()
    call PreloadGenStart()
    call GroupEnumUnitsInRect(g, GetWorldBounds(), null)
    call ForGroup(g, function Nm_Clear)
    call DestroyGroup(g)
    call FogEnable(false)
    call FogMaskEnable(false)
    set nm_b = CreateUnit(Player(0), 'Npbm', 700., -1200., 0.)
    set nm_d = CreateUnit(Player(0), 'Nbrn', -3700., -1200., 0.)
    call SelectHeroSkill(nm_b, 'ANbf')
    call SelectHeroSkill(nm_d, 'ANdr')
    set nm_f = CreateUnit(Player(PLAYER_NEUTRAL_AGGRESSIVE), 'hfoo', 950., -1200., 180.)
    set nm_t = CreateUnit(Player(PLAYER_NEUTRAL_AGGRESSIVE), 'hfoo', -3450., -1200., 180.)
    call PauseUnit(nm_f, true)
    call PauseUnit(nm_t, true)
    call TimerStart(CreateTimer(), 0.01, true, function Nm_Tick)
endfunction
