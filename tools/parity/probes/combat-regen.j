// Life and mana regeneration rates in 1.29.2: heroes (paused and not), casters (Priest, Sorceress, Dryad,
// Necromancer, Shaman), and blight-regenerating units on Blight made 5 s before. At 5 s every unit's life (and
// mana) is set to 1 (Heroes: mana 0 too), then read every 5 s for 20 s. Lines:
//   r <t> <unit> hp=<life> mp=<mana>
// Splice into (4)LostTemple.w3m: python3 tools/oww.py parity tools/parity/probes/combat-regen.j
// globals
//     unit array crg_unit
//     string array crg_name
//     integer crg_n = 0
//     integer crg_t = 0
// endglobals

function CRG_Add takes integer id, string name, real x, real y, boolean paused returns nothing
    local unit u = CreateUnit(Player(0), id, x, y, 270.0)
    call PauseUnit(u, paused)
    set crg_unit[crg_n] = u
    set crg_name[crg_n] = name
    set crg_n = crg_n + 1
    set u = null
endfunction

function CRG_Tick takes nothing returns nothing
    local integer i = 0
    set crg_t = crg_t + 5
    loop
        exitwhen i >= crg_n
        if crg_t == 5 then
            call SetUnitState(crg_unit[i], UNIT_STATE_LIFE, 1.0)
            call SetUnitState(crg_unit[i], UNIT_STATE_MANA, 1.0)
        endif
        call Preload("PROBE r " + I2S(crg_t) + " " + crg_name[i] + " hp=" + R2S(GetUnitState(crg_unit[i], UNIT_STATE_LIFE)) + " mp=" + R2S(GetUnitState(crg_unit[i], UNIT_STATE_MANA)))
        set i = i + 1
    endloop
    if crg_t >= 25 then
        call Preload("PROBE done S end")
        call PreloadGenEnd("combat-regen.txt")
        call PauseTimer(GetExpiredTimer())
    endif
endfunction

function Probe_Start takes nothing returns nothing
    local group g = CreateGroup()
    local unit u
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
    call SetTimeOfDay(12.0)
    call SuspendTimeOfDay(true)
    call SetBlight(Player(0), 1200.0, -3200.0, 600.0, true)
    call CRG_Add('Hamg', "archmage", -4000.0, -3000.0, true)
    call CRG_Add('Hamg', "archmage-free", -3700.0, -3000.0, false)
    call CRG_Add('Ulic', "lich-free", -3400.0, -3000.0, false)
    call CRG_Add('Otch', "tauren-free", -3100.0, -3000.0, false)
    call CRG_Add('hmpr', "priest", -2800.0, -3000.0, false)
    call CRG_Add('hsor', "sorceress", -2500.0, -3000.0, false)
    call CRG_Add('edry', "dryad", -2200.0, -3000.0, false)
    call CRG_Add('unec', "necromancer", -1900.0, -3000.0, false)
    call CRG_Add('oshm', "shaman", -1600.0, -3000.0, false)
    call CRG_Add('hfoo', "footman", -1300.0, -3000.0, false)
    call CRG_Add('ugho', "ghoul-off", -1000.0, -3000.0, false)
    call CRG_Add('ugho', "ghoul-on", 1100.0, -3200.0, false)
    call CRG_Add('unec', "necromancer-on", 1300.0, -3200.0, false)
    call CRG_Add('Ulic', "lich-on", 1200.0, -3000.0, false)
    call CRG_Add('earc', "archer-day", -700.0, -3000.0, false)
    call TimerStart(CreateTimer(), 5.0, true, function CRG_Tick)
endfunction
