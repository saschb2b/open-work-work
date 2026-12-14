// Creep item drops on Lost Temple (#1727): at 1 s every neutral hostile unit is killed (KillUnit), at 3 s every item
// on the map is listed. The map's drop tables pick a random item of a class and level, so compare each creep's drop by
// level and class, not by type. Rows: "c <x> <y> <type> lvl=<n>" for each killed creep, "i <x> <y> lvl=<n>
// class=<n> charges=<n> pawnable=<0|1> powerup=<0|1>" for each item, sorted by position by the reader.
// globals
//     integer probe_n = 0
// endglobals

function Probe_Item takes nothing returns nothing
    local item it = GetEnumItem()
    call Preload("PROBE i " + I2S(R2I(GetItemX(it))) + " " + I2S(R2I(GetItemY(it))) + " lvl=" + I2S(GetItemLevel(it)) + " class=" + I2S(GetHandleId(GetItemType(it))) + " charges=" + I2S(GetItemCharges(it)) + " pawnable=" + I2S(IntegerTertiaryOp(IsItemPawnable(it), 1, 0)) + " powerup=" + I2S(IntegerTertiaryOp(IsItemPowerup(it), 1, 0)))
    set it = null
endfunction

function Probe_List takes nothing returns nothing
    call EnumItemsInRect(GetWorldBounds(), null, function Probe_Item)
    call Preload("PROBE done S end")
    call PreloadGenEnd("creep-drops.txt")
endfunction

function Probe_Kill takes nothing returns nothing
    local group g = CreateGroup()
    local unit u
    call GroupEnumUnitsOfPlayer(g, Player(PLAYER_NEUTRAL_AGGRESSIVE), null)
    loop
        set u = FirstOfGroup(g)
        exitwhen u == null
        call GroupRemoveUnit(g, u)
        call Preload("PROBE c " + I2S(R2I(GetUnitX(u))) + " " + I2S(R2I(GetUnitY(u))) + " " + UnitId2String(GetUnitTypeId(u)) + " lvl=" + I2S(GetUnitLevel(u)))
        call KillUnit(u)
    endloop
    call DestroyGroup(g)
    call TimerStart(GetExpiredTimer(), 2.0, false, function Probe_List)
endfunction

function Probe_Start takes nothing returns nothing
    call PreloadGenClear()
    call PreloadGenStart()
    call EnumItemsInRect(GetWorldBounds(), null, function Probe_Item)
    call TimerStart(CreateTimer(), 1.0, false, function Probe_Kill)
endfunction
