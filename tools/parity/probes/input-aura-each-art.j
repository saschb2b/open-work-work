// SCENE for input-probe.py (#3108): the art and the buff of every aura, on its carrier and on one unit in range.
// Four players who are no allies hold one pair each, so no aura reaches another pair: Player 0 upper left, 1 upper
// right, 2 lower left, 3 lower right; the carrier stands left of the unit in range. Chat line sN; the script takes a
// series of pictures, because some models pulse.
//   s1  Footman + Aakb (War Drums), + ACac (Command Aura), Paladin with Warsong Battle Drums (AIcd), Footman + AOae
//   s2  Footman + ACah (Thorns), + ACat (Trueshot, a Rifleman in range), + ACba (Brilliance, a Priest), + ACav
//   s3  Footman + ACua (Unholy), + ACvp (Vampiric), + Aabr (Blight) beside a hurt Ghoul, + Aabr beside a whole one
//   s4  Kodo Beast, Gnoll Overseer (ACac), Paladin with Ancient Janggo (AIae), Paladin with Legion Doom-Horn (AIau)
//   s5  Paladins with Alleria's Flute (AIar), Khadgar's Pipe (AIba), Scourge Bone Chimes (AIav), Lion Horn (AIad)
//   s6  one Footman under ACac, Aakb and AOae of three carriers; one under two ACac; a lone ACac; a lone Aakb
//   s7  2 seconds after s6's carriers lost the ability
//   s8  Player 0's Footman + Aasl (Slow Aura) between his own Footman, Player 1's and Player 1's Gryphon Rider;
//       Tornado of Player 2 beside his own Footman and one of Player 3
//   s9  Player 0's Footman + Aoar (regeneration) beside a hurt Footman, Player 1's hurt Ghoul + Aabr, a Tornado beside
//       its own Footman, Player 3's Footman + AHad (1.5 armor) beside one + ACav (3 armor)
//   s10 the buff icons: a selected Footman under ACac, Aakb and an enemy's Aasl; s11 a selected hurt Ghoul under Aabr
// BUFF rows name the aura buffs each unit has (GetUnitAbilityLevel), 2.2 seconds after the stage.
// globals
//     real ae_x = 0.0
//     real ae_y = 0.0
//     unit array ae_u
//     integer ae_n = 0
//     integer array ae_buff
//     string array ae_word
// endglobals

// `slot` 0 to 3 is the pair, `place` 0 its carrier and 1 the unit in range (2 and 3 above them).
function AE_Put takes integer slot, integer place, player p, integer id, integer abil returns unit
    local real x = ae_x - 520.0 + 620.0 * ModuloInteger(slot, 2) + 220.0 * ModuloInteger(place, 2)
    local real y = ae_y + 200.0 - 420.0 * (slot / 2) + 170.0 * (place / 2)
    local unit u = IP_Make(p, id, x, y, I2S(slot) + "." + I2S(place))
    call UnitAddAbility(u, 'Avul') // no fight, and all of them keep their attack, which half of the auras ask for
    if abil != 0 then
        call UnitAddAbility(u, abil)
    endif
    set ae_u[ae_n] = u
    set ae_n = ae_n + 1
    return u
endfunction

function AE_Pair takes integer slot, integer id, integer abil, integer mate returns nothing
    call AE_Put(slot, 0, Player(slot), id, abil)
    call AE_Put(slot, 1, Player(slot), mate, 0)
endfunction

function AE_Bearer takes integer slot, integer itemId, integer mate returns nothing
    local unit u = AE_Put(slot, 0, Player(slot), 'Hpal', 0)
    call UnitAddItemById(u, itemId)
    call AE_Put(slot, 1, Player(slot), mate, 0)
endfunction

function AE_Buffs takes nothing returns nothing
    local integer i = 0
    local integer b
    local string s
    loop
        exitwhen i == ae_n
        set s = ""
        set b = 0
        loop
            exitwhen b == 13
            if GetUnitAbilityLevel(ae_u[i], ae_buff[b]) > 0 then
                set s = s + " " + ae_word[b]
            endif
            set b = b + 1
        endloop
        call IP_Row("BUFF " + I2S(ip_stage) + " " + IP_Name(ae_u[i]) + s)
        set i = i + 1
    endloop
endfunction

function AE_Name takes integer i, integer id, string word returns nothing
    set ae_buff[i] = id
    set ae_word[i] = word
endfunction

function Scene_Stage takes nothing returns nothing
    local integer n = ip_stage
    set ip_keep = n == 6
    call ClearTextMessages()
    if n != 7 then
        set ae_n = 0
    endif
    if n == 1 then
        call AE_Pair(0, 'hfoo', 'Aakb', 'hfoo')
        call AE_Pair(1, 'hfoo', 'ACac', 'hfoo')
        call AE_Bearer(2, 'ward', 'hfoo')
        call AE_Pair(3, 'hfoo', 'AOae', 'hfoo')
    elseif n == 2 then
        call AE_Pair(0, 'hfoo', 'ACah', 'hfoo')
        call AE_Pair(1, 'hfoo', 'ACat', 'hrif')
        call AE_Pair(2, 'hfoo', 'ACba', 'hmpr')
        call AE_Pair(3, 'hfoo', 'ACav', 'hfoo')
    elseif n == 3 then
        call AE_Pair(0, 'hfoo', 'ACua', 'hfoo')
        call AE_Pair(1, 'hfoo', 'ACvp', 'hfoo')
        call AE_Pair(2, 'hfoo', 'Aabr', 'ugho')
        call SetWidgetLife(ae_u[5], 50.0)
        call AE_Pair(3, 'hfoo', 'Aabr', 'ugho')
    elseif n == 4 then
        call AE_Pair(0, 'okod', 0, 'hfoo')
        call AE_Pair(1, 'ngnv', 0, 'hfoo')
        call AE_Bearer(2, 'ajen', 'hfoo')
        call AE_Bearer(3, 'lgdh', 'hfoo')
    elseif n == 5 then
        call AE_Bearer(0, 'afac', 'hrif')
        call AE_Bearer(1, 'kpin', 'hmpr')
        call AE_Bearer(2, 'sbch', 'hfoo')
        call AE_Bearer(3, 'lhst', 'hfoo')
    elseif n == 6 then
        call AE_Put(0, 0, Player(0), 'hfoo', 'ACac')
        call AE_Put(0, 2, Player(0), 'hfoo', 'Aakb')
        call AE_Put(0, 3, Player(0), 'hfoo', 'AOae')
        call AE_Put(1, 0, Player(1), 'hfoo', 'ACac')
        call AE_Put(1, 2, Player(1), 'hfoo', 'ACac')
        call AE_Put(2, 0, Player(2), 'hfoo', 'ACac')
        call AE_Put(3, 0, Player(3), 'hfoo', 'Aakb')
        call AE_Put(0, 1, Player(0), 'hfoo', 0)
        call AE_Put(1, 1, Player(1), 'hfoo', 0)
    elseif n == 7 then
        call UnitRemoveAbility(ae_u[0], 'ACac')
        call UnitRemoveAbility(ae_u[1], 'Aakb')
        call UnitRemoveAbility(ae_u[2], 'AOae')
        call UnitRemoveAbility(ae_u[3], 'ACac')
        call UnitRemoveAbility(ae_u[4], 'ACac')
        call UnitRemoveAbility(ae_u[5], 'ACac')
        call UnitRemoveAbility(ae_u[6], 'Aakb')
    elseif n == 8 then
        call AE_Put(0, 0, Player(0), 'hfoo', 'Aasl')
        call AE_Put(0, 1, Player(0), 'hfoo', 0)
        call AE_Put(1, 0, Player(1), 'hfoo', 0)
        call AE_Put(1, 1, Player(1), 'hgry', 0)
    elseif n == 9 then
        call AE_Pair(0, 'hfoo', 'Aoar', 'hfoo')
        call SetWidgetLife(ae_u[1], 50.0)
        call AE_Put(1, 0, Player(1), 'ugho', 'Aabr')
        call SetWidgetLife(ae_u[2], 50.0)
        call AE_Put(2, 0, Player(2), 'ntor', 0)
        call AE_Put(2, 1, Player(2), 'hfoo', 0)
        call AE_Put(3, 0, Player(3), 'hfoo', 'AHad')
        call AE_Put(3, 1, Player(3), 'hfoo', 'ACav')
    elseif n == 10 then
        call AE_Put(0, 0, Player(0), 'hfoo', 'ACac')
        call AE_Put(0, 2, Player(0), 'hfoo', 'Aakb')
        call AE_Put(0, 3, Player(1), 'hfoo', 'Aasl')
        call SelectUnit(AE_Put(0, 1, Player(0), 'hfoo', 0), true)
    elseif n == 11 then
        call AE_Pair(0, 'hfoo', 'Aabr', 'ugho')
        call SetWidgetLife(ae_u[1], 50.0)
        call SelectUnit(ae_u[1], true)
    endif
    call SetCameraPosition(ae_x, ae_y)
    call TimerStart(CreateTimer(), 2.2, false, function AE_Buffs)
endfunction

function Probe_Start takes nothing returns nothing
    call IP_Clean()
    set ae_x = GetStartLocationX(0)
    set ae_y = GetStartLocationY(0)
    call AE_Name(0, 'BOac', "BOac")
    call AE_Name(1, 'Bakb', "Bakb")
    call AE_Name(2, 'BOae', "BOae")
    call AE_Name(3, 'BEah', "BEah")
    call AE_Name(4, 'BEar', "BEar")
    call AE_Name(5, 'BHab', "BHab")
    call AE_Name(6, 'BHad', "BHad")
    call AE_Name(7, 'BUau', "BUau")
    call AE_Name(8, 'BUav', "BUav")
    call AE_Name(9, 'Babr', "Babr")
    call AE_Name(10, 'Boar', "Boar")
    call AE_Name(11, 'Barm', "Barm")
    call AE_Name(12, 'Basl', "Basl")
    call SetTimeOfDay(12.0)
    call SuspendTimeOfDay(true)
    call SetCameraPosition(ae_x, ae_y)
    call SetCameraField(CAMERA_FIELD_TARGET_DISTANCE, 1250.0, 0.0)
    call IP_Begin(74.0)
endfunction
