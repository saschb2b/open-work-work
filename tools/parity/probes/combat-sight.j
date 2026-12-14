// Sight ranges by unit type, day and night, in 1.29.2. One Player 0 unit at a time stands at (-3600, -3100) on Lost
// Temple's flat southern field (other units removed); 0.5 s later the farthest point east still visible to Player 0
// (IsVisibleToPlayer every 16 out to 2000) is logged, then the unit is removed. All types by day, then all by night.
// Lines: s <day|night> <unit> <range east>
// Splice into (4)LostTemple.w3m: python3 tools/oww.py parity tools/parity/probes/combat-sight.j --record
// globals
//     integer array csi_id
//     string array csi_name
//     integer csi_n = 0
//     integer csi_i = 0
//     unit csi_u = null
// endglobals

function CSI_Add takes integer id, string name returns nothing
    set csi_id[csi_n] = id
    set csi_name[csi_n] = name
    set csi_n = csi_n + 1
endfunction

function CSI_Range takes nothing returns integer
    local integer d = 0
    loop
        exitwhen d > 2000 or not IsVisibleToPlayer(-3600.0 + d, -3100.0, Player(0))
        set d = d + 16
    endloop
    return d
endfunction

function CSI_Step takes nothing returns nothing
    local integer k = ModuloInteger(csi_i, csi_n)
    local string tod = "day"
    if csi_i >= csi_n then
        set tod = "night"
    endif
    if csi_u != null then
        call Preload("PROBE s " + tod + " " + csi_name[k] + " " + I2S(CSI_Range()))
        call RemoveUnit(csi_u)
        set csi_u = null
        set csi_i = csi_i + 1
        if csi_i == csi_n then
            call SetTimeOfDay(0.0)
        endif
        if csi_i >= 2 * csi_n then
            call PauseTimer(GetExpiredTimer())
            call Preload("PROBE done S end")
            call PreloadGenEnd("combat-sight.txt")
        endif
        return
    endif
    set csi_u = CreateUnit(Player(0), csi_id[k], -3600.0, -3100.0, 0.0)
    call PauseUnit(csi_u, true)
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
    call CSI_Add('hpea', "peasant")
    call CSI_Add('hfoo', "footman")
    call CSI_Add('hkni', "knight")
    call CSI_Add('hrif', "rifleman")
    call CSI_Add('hgyr', "flyingmachine")
    call CSI_Add('hgry', "gryphon")
    call CSI_Add('hwtw', "scouttower")
    call CSI_Add('htow', "townhall")
    call CSI_Add('ugho', "ghoul")
    call CSI_Add('ucry', "cryptfiend")
    call CSI_Add('ufro', "frostwyrm")
    call CSI_Add('uobs', "obsidianstatue")
    call CSI_Add('earc', "archer")
    call CSI_Add('esen', "huntress")
    call CSI_Add('ewsp', "wisp")
    call CSI_Add('ehip', "hippogryph")
    call CSI_Add('etol', "treeoflife")
    call CSI_Add('ogru', "grunt")
    call CSI_Add('ohun', "headhunter")
    call CSI_Add('owyv', "wyvern")
    call CSI_Add('Hpal', "paladin")
    call CSI_Add('Obla', "blademaster")
    call CSI_Add('Edem', "demonhunter")
    call CSI_Add('Udea', "deathknight")
    call CSI_Add('nshe', "sheep")
    call TimerStart(CreateTimer(), 0.5, true, function CSI_Step)
endfunction
