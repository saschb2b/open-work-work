// #1098. Splice into (4)LostTemple. Replay the original golem, then the two troll
// positions seen before move-shore.j scene 7, then an empty camp. No movement orders.
// globals
// integer scene = 0
// endglobals
function Wipe takes nothing returns nothing
    if not IsUnitType(GetEnumUnit(), UNIT_TYPE_STRUCTURE) then
        call RemoveUnit(GetEnumUnit())
    endif
endfunction

function Place takes nothing returns nothing
    local player owner = Player(PLAYER_NEUTRAL_AGGRESSIVE)
    local unit blocker = null
    local unit peasant
    if scene == 0 then
        set blocker = CreateUnit(owner, 'ngst', 1538.6, -7131.2, 0.)
    elseif scene == 1 then
        set blocker = CreateUnit(owner, 'nftb', 1550., -7126., 0.)
    elseif scene == 2 then
        set blocker = CreateUnit(owner, 'nftb', 1446., -7310., 0.)
    endif
    if blocker != null then
        call PauseUnit(blocker, true)
        call Preload("PROBE blocker " + I2S(scene) + " " + R2S(GetUnitX(blocker)) + " " + R2S(GetUnitY(blocker)))
    endif
    set peasant = CreateUnit(Player(0), 'hpea', 1600., -7072., 0.)
    call Preload("PROBE placed " + I2S(scene) + " " + R2S(GetUnitX(peasant)) + " " + R2S(GetUnitY(peasant)))
    call RemoveUnit(peasant)
    if blocker != null then
        call RemoveUnit(blocker)
    endif
    set peasant = null
    set blocker = null
    set scene = scene + 1
    if scene >= 4 then
        call PauseTimer(GetExpiredTimer())
        call Preload("PROBE done S end")
        call PreloadGenEnd("shore-placement.txt")
    endif
endfunction

function Probe_Start takes nothing returns nothing
    local group g = CreateGroup()
    call GroupEnumUnitsOfPlayer(g, Player(PLAYER_NEUTRAL_AGGRESSIVE), null)
    call ForGroup(g, function Wipe)
    call DestroyGroup(g)
    call PreloadGenClear()
    call PreloadGenStart()
    call TimerStart(CreateTimer(), 0.5, true, function Place)
endfunction
