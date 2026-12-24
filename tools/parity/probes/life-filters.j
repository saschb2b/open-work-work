// PROBE (#3216): which filters of UnitCountBuffsEx and UnitRemoveBuffsEx a timed life and an ordinary buff answer to.
// A Footman with UnitApplyTimedLife ('BTLF'), one with Inner Fire ('Binf', positive, magic) and one with Slow ('Bslo',
// negative, magic), one of each for each filter. The filter's letters are the natives' seven booleans that are true:
// Positive, Negative, Magic, pHysical, Timed life, Aura, auto Dispel; "-" none. Rows: who, the filter | UnitCountBuffsEx,
// whether the buff is there after UnitRemoveBuffsEx.
// Run: tools/oww.py parity life-filters --ensure --timeout 200 --stock <flat map>
//
// globals
//     unit array lff_u
//     string array lff_name
//     string array lff_filter
//     integer array lff_buff
//     integer lff_n = 0
// endglobals

function LFF_Clear takes nothing returns nothing
    call RemoveUnit(GetEnumUnit())
endfunction

function LFF_B takes boolean b returns string
    if b then
        return "true"
    endif
    return "false"
endfunction

function LFF_End takes nothing returns nothing
    call Preload("PROBE done S end")
    call PreloadGenEnd("life-filters.txt")
endfunction

function LFF_Has takes string s, string c returns boolean
    local integer i = 0
    loop
        exitwhen i >= StringLength(s)
        if SubString(s, i, i + 1) == c then
            return true
        endif
        set i = i + 1
    endloop
    return false
endfunction

function LFF_Put takes string name, string filter, integer buff returns nothing
    local real x = -2400.0 + 500.0 * ModuloInteger(lff_n, 10)
    local real y = 1800.0 - 800.0 * (lff_n / 10)
    local unit c
    set lff_u[lff_n] = CreateUnit(Player(0), 'hfoo', x, y, 0.0)
    if name == "life" then
        call UnitApplyTimedLife(lff_u[lff_n], 'BTLF', 60.0)
    elseif name == "fire" then
        set c = CreateUnit(Player(0), 'hmpr', x, y - 200.0, 90.0)
        call SetPlayerTechResearched(Player(0), 'Rhpt', 1)
        call SetUnitState(c, UNIT_STATE_MANA, 200.0)
        call IssueTargetOrder(c, "innerfire", lff_u[lff_n])
    else
        set c = CreateUnit(Player(1), 'hsor', x, y - 200.0, 90.0)
        call SetPlayerTechResearched(Player(1), 'Rhst', 1)
        call SetUnitState(c, UNIT_STATE_MANA, 200.0)
        call IssueTargetOrder(c, "slow", lff_u[lff_n])
    endif
    set lff_name[lff_n] = name
    set lff_filter[lff_n] = filter
    set lff_buff[lff_n] = buff
    set lff_n = lff_n + 1
endfunction

function LFF_Three takes string filter returns nothing
    call LFF_Put("life", filter, 'BTLF')
    call LFF_Put("fire", filter, 'Binf')
    call LFF_Put("slow", filter, 'Bslo')
endfunction

function LFF_Rows takes nothing returns nothing
    local integer i = 0
    local string f
    local integer c
    local integer had
    loop
        exitwhen i >= lff_n
        set f = lff_filter[i]
        set had = GetUnitAbilityLevel(lff_u[i], lff_buff[i])
        set c = UnitCountBuffsEx(lff_u[i], LFF_Has(f, "P"), LFF_Has(f, "N"), LFF_Has(f, "M"), LFF_Has(f, "H"), LFF_Has(f, "T"), LFF_Has(f, "A"), LFF_Has(f, "D"))
        call UnitRemoveBuffsEx(lff_u[i], LFF_Has(f, "P"), LFF_Has(f, "N"), LFF_Has(f, "M"), LFF_Has(f, "H"), LFF_Has(f, "T"), LFF_Has(f, "A"), LFF_Has(f, "D"))
        call Preload("PROBE " + lff_name[i] + " " + f + " | had " + I2S(had) + " " + I2S(c) + " " + I2S(GetUnitAbilityLevel(lff_u[i], lff_buff[i])))
        set i = i + 1
    endloop
    call LFF_End()
endfunction

function LFF_Run takes nothing returns nothing
    call LFF_Three("-")
    call LFF_Three("P")
    call LFF_Three("N")
    call LFF_Three("PN")
    call LFF_Three("PNM")
    call LFF_Three("PNH")
    call LFF_Three("PNMH")
    call LFF_Three("PNT")
    call LFF_Three("PNA")
    call LFF_Three("PND")
    call LFF_Three("T")
    call TimerStart(CreateTimer(), 4.0, false, function LFF_Rows)
endfunction

function Probe_Start takes nothing returns nothing
    local group g = CreateGroup()
    local trigger t = CreateTrigger()
    call GroupEnumUnitsInRect(g, bj_mapInitialPlayableArea, null)
    call ForGroup(g, function LFF_Clear)
    call DestroyGroup(g)
    call PreloadGenClear()
    call PreloadGenStart()
    call TriggerRegisterTimerEvent(t, 0.5, false)
    call TriggerAddAction(t, function LFF_Run)
endfunction
