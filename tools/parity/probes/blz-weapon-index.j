// 1.29.2's Blz weapon natives: which weapon index (0 or 1) BlzGet/SetUnitBaseDamage, DiceNumber, DiceSides and
// AttackCooldown answer for, on a Footman (one weapon) and a Paladin (hero, primary attribute damage). Lines:
//   w <unit> <step> <index> base=<> dice=<> sides=<> cd=<>
// Splice into (4)LostTemple.w3m: python3 tools/oww.py parity tools/parity/probes/blz-weapon-index.j
// globals
//     unit bwi_foot = null
//     unit bwi_pal = null
// endglobals

function BWI_Log takes unit u, string name, string step returns nothing
    local integer i = 0
    loop
        exitwhen i > 2
        call Preload("PROBE w " + name + " " + step + " " + I2S(i) + " base=" + I2S(BlzGetUnitBaseDamage(u, i)) + " dice=" + I2S(BlzGetUnitDiceNumber(u, i)) + " sides=" + I2S(BlzGetUnitDiceSides(u, i)) + " cd=" + R2S(BlzGetUnitAttackCooldown(u, i)))
        set i = i + 1
    endloop
endfunction

function Probe_Start takes nothing returns nothing
    call PreloadGenClear()
    call PreloadGenStart()
    set bwi_foot = CreateUnit(Player(0), 'hfoo', -3000.0, -3000.0, 0.0)
    set bwi_pal = CreateUnit(Player(0), 'Hpal', -3000.0, -3300.0, 0.0)
    call BWI_Log(bwi_foot, "footman", "start")
    call BWI_Log(bwi_pal, "paladin", "start")
    call BlzSetUnitBaseDamage(bwi_foot, 50, 0)
    call BlzSetUnitAttackCooldown(bwi_foot, 3.0, 0)
    call BWI_Log(bwi_foot, "footman", "set0")
    call BlzSetUnitBaseDamage(bwi_foot, 60, 1)
    call BlzSetUnitDiceSides(bwi_foot, 5, 1)
    call BlzSetUnitAttackCooldown(bwi_foot, 4.0, 1)
    call BWI_Log(bwi_foot, "footman", "set1")
    call Preload("PROBE done S end")
    call PreloadGenEnd("blz-weapon-index.txt")
endfunction
