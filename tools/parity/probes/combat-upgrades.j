// Combat math: weapon, armor, Masonry and other stat upgrades per level in 1.29.2. Players 0..3 research every
// listed upgrade to level 0..3 (SetPlayerTechResearched); the same unit list is made for each player once before
// the research ("pre") and once after ("post"). Damage reads weapon index 0 + index 1 so either base works (1.29.2's
// Blz weapon natives are 1-based, see #1683). Lines:
//   u <pre|post> p<level> <unit> hp=<max life> mp=<max mana> arm=<armor> dmg=<base>+<dice>d<sides> cd=<cooldown>
//   rng=<acquire range> spd=<move speed>
// Splice into (4)LostTemple.w3m: python3 tools/oww.py parity tools/parity/probes/combat-upgrades.j
// globals
//     unit array cup_unit
//     string array cup_name
//     string array cup_tag
//     integer cup_n = 0
// endglobals

function CUP_W takes unit u returns string
    return I2S(BlzGetUnitBaseDamage(u, 0) + BlzGetUnitBaseDamage(u, 1)) + "+" + I2S(BlzGetUnitDiceNumber(u, 0) + BlzGetUnitDiceNumber(u, 1)) + "d" + I2S(BlzGetUnitDiceSides(u, 0) + BlzGetUnitDiceSides(u, 1)) + " cd=" + R2S(BlzGetUnitAttackCooldown(u, 0) + BlzGetUnitAttackCooldown(u, 1))
endfunction

function CUP_Make takes integer p, integer id, string name, string tag returns nothing
    local unit u = CreateUnit(Player(p), id, -4400.0 + 200.0 * ModuloInteger(cup_n, 32), -2400.0 - 200.0 * (cup_n / 32), 270.0)
    call PauseUnit(u, true)
    set cup_unit[cup_n] = u
    set cup_name[cup_n] = name
    set cup_tag[cup_n] = tag + " p" + I2S(p)
    set cup_n = cup_n + 1
    set u = null
endfunction

function CUP_Set takes integer p, string tag returns nothing
    call CUP_Make(p, 'hfoo', "footman", tag)
    call CUP_Make(p, 'hkni', "knight", tag)
    call CUP_Make(p, 'hrif', "rifleman", tag)
    call CUP_Make(p, 'hmtm', "mortar", tag)
    call CUP_Make(p, 'hgyr', "flyingmachine", tag)
    call CUP_Make(p, 'hgry', "gryphon", tag)
    call CUP_Make(p, 'hsor', "sorceress", tag)
    call CUP_Make(p, 'hwtw', "scouttower", tag)
    call CUP_Make(p, 'hgtw', "guardtower", tag)
    call CUP_Make(p, 'hhou', "farm", tag)
    call CUP_Make(p, 'ogru', "grunt", tag)
    call CUP_Make(p, 'ohun', "headhunter", tag)
    call CUP_Make(p, 'ocat', "demolisher", tag)
    call CUP_Make(p, 'otau', "tauren", tag)
    call CUP_Make(p, 'otrb', "burrow", tag)
    call CUP_Make(p, 'owtw', "watchtower", tag)
    call CUP_Make(p, 'ugho', "ghoul", tag)
    call CUP_Make(p, 'ucry', "cryptfiend", tag)
    call CUP_Make(p, 'uabo', "abomination", tag)
    call CUP_Make(p, 'ufro', "frostwyrm", tag)
    call CUP_Make(p, 'earc', "archer", tag)
    call CUP_Make(p, 'esen', "huntress", tag)
    call CUP_Make(p, 'edry', "dryad", tag)
    call CUP_Make(p, 'emtg', "mountaingiant", tag)
    call CUP_Make(p, 'ehip', "hippogryph", tag)
endfunction

function CUP_Research takes integer p, integer lvl returns nothing
    local player q = Player(p)
    call SetPlayerTechResearched(q, 'Rhme', lvl)
    call SetPlayerTechResearched(q, 'Rhra', lvl)
    call SetPlayerTechResearched(q, 'Rhar', lvl)
    call SetPlayerTechResearched(q, 'Rhla', lvl)
    call SetPlayerTechResearched(q, 'Rhac', lvl)
    call SetPlayerTechResearched(q, 'Rhan', lvl)
    call SetPlayerTechResearched(q, 'Rome', lvl)
    call SetPlayerTechResearched(q, 'Rora', lvl)
    call SetPlayerTechResearched(q, 'Roar', lvl)
    call SetPlayerTechResearched(q, 'Rorb', lvl)
    call SetPlayerTechResearched(q, 'Rume', lvl)
    call SetPlayerTechResearched(q, 'Rura', lvl)
    call SetPlayerTechResearched(q, 'Ruar', lvl)
    call SetPlayerTechResearched(q, 'Rucr', lvl)
    call SetPlayerTechResearched(q, 'Resm', lvl)
    call SetPlayerTechResearched(q, 'Resw', lvl)
    call SetPlayerTechResearched(q, 'Rema', lvl)
    call SetPlayerTechResearched(q, 'Rerh', lvl)
    call SetPlayerTechResearched(q, 'Rhpt', lvl)
    call SetPlayerTechResearched(q, 'Rhst', lvl)
    call SetPlayerTechResearched(q, 'Rowt', lvl)
    call SetPlayerTechResearched(q, 'Rost', lvl)
    call SetPlayerTechResearched(q, 'Ruba', lvl)
    call SetPlayerTechResearched(q, 'Rune', lvl)
    call SetPlayerTechResearched(q, 'Redc', lvl)
    call SetPlayerTechResearched(q, 'Redt', lvl)
    call SetPlayerTechResearched(q, 'Rows', lvl)
    call SetPlayerTechResearched(q, 'Rhfs', lvl)
    call SetPlayerTechResearched(q, 'Rhgb', lvl)
    call SetPlayerTechResearched(q, 'Rehs', lvl)
    call SetPlayerTechResearched(q, 'Reib', lvl)
    call SetPlayerTechResearched(q, 'Remk', lvl)
    call SetPlayerTechResearched(q, 'Rguv', lvl)
    set q = null
endfunction

function CUP_Log takes nothing returns nothing
    local integer i = 0
    local unit u
    loop
        exitwhen i >= cup_n
        set u = cup_unit[i]
        call Preload("PROBE u " + cup_tag[i] + " " + cup_name[i] + " hp=" + R2S(GetUnitState(u, UNIT_STATE_MAX_LIFE)) + " mp=" + R2S(GetUnitState(u, UNIT_STATE_MAX_MANA)) + " arm=" + R2S(BlzGetUnitArmor(u)) + " dmg=" + CUP_W(u) + " rng=" + R2S(GetUnitAcquireRange(u)) + " spd=" + R2S(GetUnitMoveSpeed(u)))
        set i = i + 1
    endloop
    set u = null
    call Preload("PROBE done S end")
    call PreloadGenEnd("combat-upgrades.txt")
endfunction

function CUP_Post takes nothing returns nothing
    local integer p = 0
    loop
        exitwhen p > 3
        call CUP_Set(p, "post")
        set p = p + 1
    endloop
    call TimerStart(CreateTimer(), 1.0, false, function CUP_Log)
endfunction

function Probe_Start takes nothing returns nothing
    local group g = CreateGroup()
    local unit u
    local integer p = 0
    call GroupEnumUnitsInRect(g, GetWorldBounds(), null)
    loop
        set u = FirstOfGroup(g)
        exitwhen u == null
        call GroupRemoveUnit(g, u)
        call RemoveUnit(u)
    endloop
    call DestroyGroup(g)
    set u = null
    call PreloadGenClear()
    call PreloadGenStart()
    loop
        exitwhen p > 3
        call CUP_Set(p, "pre")
        call CUP_Research(p, p)
        set p = p + 1
    endloop
    call TimerStart(CreateTimer(), 1.0, false, function CUP_Post)
endfunction
