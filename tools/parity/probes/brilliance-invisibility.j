// #1771 on TFT Lost Temple. Compare potion use both in and out of a Pipe's range and beside a provider with no aura.
// globals
//     unit array bia_hero
//     unit array bia_provider
//     item array bia_potion
//     real array bia_base
//     integer bia_stage = 0
// endglobals

function Bia_Bit takes boolean value returns string
    if value then
        return "1"
    endif
    return "0"
endfunction

function Bia_Hero takes integer slot, unit source, real dx, real dy returns nothing
    set bia_hero[slot] = CreateUnit(Player(0), 'Hpal', GetUnitX(source) + dx, GetUnitY(source) + dy, 0)
    call SetUnitX(bia_hero[slot], GetUnitX(source) + dx)
    call SetUnitY(bia_hero[slot], GetUnitY(source) + dy)
    set bia_provider[slot] = source
    if ModuloInteger(slot, 2) == 1 then
        set bia_potion[slot] = UnitAddItemById(bia_hero[slot], 'pinv')
    endif
endfunction

function Bia_Sample takes integer slot returns nothing
    local unit hero = bia_hero[slot]
    local unit source = bia_provider[slot]
    local real dx = GetUnitX(hero) - GetUnitX(source)
    local real dy = GetUnitY(hero) - GetUnitY(source)
    local real mana = GetUnitState(hero, UNIT_STATE_MANA)
    call Preload("PROBE case=" + I2S(slot) + " dist=" + R2SW(SquareRoot(dx*dx + dy*dy), 1, 2) + " invis=" + Bia_Bit(IsUnitInvisible(hero, Player(1))) + " buff=" + I2S(GetUnitAbilityLevel(hero, 'BHab')) + " mana=" + R2SW(mana - bia_base[slot], 1, 4))
endfunction

function Bia_Tick takes nothing returns nothing
    local integer slot = 0
    loop
        exitwhen slot == 6
        if bia_stage == 0 then
            call SetUnitState(bia_hero[slot], UNIT_STATE_MANA, 0)
            if bia_potion[slot] != null then
                call Preload("PROBE potion " + I2S(slot) + "=" + Bia_Bit(UnitUseItem(bia_hero[slot], bia_potion[slot])))
            endif
        elseif bia_stage == 1 then
            set bia_base[slot] = GetUnitState(bia_hero[slot], UNIT_STATE_MANA)
            call Bia_Sample(slot)
        else
            call Bia_Sample(slot)
        endif
        set slot = slot + 1
    endloop
    set bia_stage = bia_stage + 1
    if bia_stage == 1 then
        call TimerStart(GetExpiredTimer(), 3.0, false, function Bia_Tick)
    elseif bia_stage == 2 then
        call TimerStart(GetExpiredTimer(), 10.0, false, function Bia_Tick)
    else
        call Preload("PROBE done S end")
        call PreloadGenEnd("brilliance-invisibility.txt")
        call DestroyTimer(GetExpiredTimer())
    endif
endfunction

function Bia_Remove takes nothing returns nothing
    call RemoveUnit(GetEnumUnit())
endfunction

function Probe_Start takes nothing returns nothing
    local unit source
    local unit control
    local group creeps = CreateGroup()
    call GroupEnumUnitsOfPlayer(creeps, Player(PLAYER_NEUTRAL_AGGRESSIVE), null)
    call ForGroup(creeps, function Bia_Remove)
    call DestroyGroup(creeps)
    call PreloadGenClear()
    call PreloadGenStart()
    call FogModifierStart(CreateFogModifierRect(Player(1), FOG_OF_WAR_VISIBLE, Rect(-8000, -8000, 8000, 8000), true, false))
    set source = CreateUnit(Player(0), 'Hpal', -2400, -2000, 0)
    set control = CreateUnit(Player(0), 'Hpal', 3000, -2000, 0)
    call UnitAddItemById(source, 'kpin')
    call Bia_Hero(0, source, 680, 0)
    call Bia_Hero(1, source, -680, 0)
    call Bia_Hero(2, source, 1400, 0)
    call Bia_Hero(3, source, -1400, 0)
    call Bia_Hero(4, control, -680, 0)
    call Bia_Hero(5, control, 680, 0)
    call TimerStart(CreateTimer(), 1.0, false, function Bia_Tick)
endfunction
