// SCENE for input-probe.py (#3047): the button of a Hero trapped in a Soul Gem. Chat line sN.
//   s1   Player 0's Paladin, Archmage and Mountain King; Player 1, his enemy, has a Death Knight with two Soul Gems
//   s2   he uses the first on the Archmage. In 1.29.2 the computer's Death Knight has already used one by himself, on
//        the Mountain King, and this is refused       s3   he uses the second on the Paladin       s4   he dies
// globals
//     unit array so_hero
// endglobals

function SO_Row takes string what, boolean ok returns nothing
    if ok then
        call IP_Row(what + " taken")
    else
        call IP_Row(what + " refused")
    endif
endfunction

function Scene_Stage takes nothing returns nothing
    local integer n = ip_stage
    local real x = GetStartLocationX(0)
    local real y = GetStartLocationY(0)
    set ip_keep = true
    if n == 1 then
        set so_hero[0] = IP_Make(Player(0), 'Hpal', x - 300.0, y, "paladin")
        set so_hero[1] = IP_Make(Player(0), 'Hamg', x, y, "archmage")
        set so_hero[2] = IP_Make(Player(0), 'Hmkg', x + 300.0, y, "mountainking")
        set so_hero[3] = IP_Make(Player(1), 'Udea', x, y + 150.0, "deathknight")
        call UnitAddItemById(so_hero[3], 'gsou')
        call UnitAddItemById(so_hero[3], 'gsou')
    elseif n == 2 then
        if IsUnitEnemy(so_hero[1], Player(1)) then
            call IP_Row("enemy")
        endif
        call IP_Row("item " + UnitId2String(GetItemTypeId(UnitItemInSlot(so_hero[3], 0))) + I2S(GetItemTypeId(UnitItemInSlot(so_hero[3], 0))))
        call SO_Row("gem", UnitUseItemTarget(so_hero[3], UnitItemInSlot(so_hero[3], 0), so_hero[1]))
    elseif n == 3 then
        call SO_Row("gem2", UnitUseItemTarget(so_hero[3], UnitItemInSlot(so_hero[3], 1), so_hero[0]))
    elseif n == 4 then
        call SO_Row("hidden", IsUnitHidden(so_hero[1]))
        call SO_Row("loaded", IsUnitLoaded(so_hero[1]))
        call IP_Row("at " + R2S(GetUnitX(so_hero[1])) + " " + R2S(GetUnitState(so_hero[1], UNIT_STATE_LIFE)))
        call KillUnit(so_hero[3])
    endif
endfunction

function Probe_Start takes nothing returns nothing
    call IP_Clean()
    call SetPlayerAlliance(Player(0), Player(1), ALLIANCE_PASSIVE, false)
    call SetPlayerAlliance(Player(1), Player(0), ALLIANCE_PASSIVE, false)
    call SetTimeOfDay(12.0)
    call SuspendTimeOfDay(true)
    call SetCameraPosition(GetStartLocationX(0), GetStartLocationY(0))
    call IP_Begin(30.0)
endfunction
