// PROBE (#3216): which filters of UnitCountBuffsEx and UnitRemoveBuffsEx an Immolation answers to.
// A Fire Pandaren, an Infernal, a Demon Hunter with Immolation lit and a Paladin with a Cloak of Flames, one of each for each
// filter. The filter's letters are the natives' seven booleans that are true: Positive, Negative, Magic, pHysical, Timed life,
// Aura, auto Dispel. Rows: who, the filter | UnitCountBuffsEx, whether the buff is there after UnitRemoveBuffsEx.
// Run: tools/oww.py parity fire-filters --ensure --timeout 200 --stock <flat map>
//
// globals
//     unit array frf_u
//     string array frf_name
//     string array frf_filter
//     integer array frf_buff
//     integer frf_n = 0
// endglobals

function FRF_Clear takes nothing returns nothing
    call RemoveUnit(GetEnumUnit())
endfunction

function FRF_B takes boolean b returns string
    if b then
        return "true"
    endif
    return "false"
endfunction

function FRF_End takes nothing returns nothing
    call Preload("PROBE done S end")
    call PreloadGenEnd("fire-filters.txt")
endfunction

function FRF_Has takes string s, string c returns boolean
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

function FRF_Put takes string name, string filter, integer id, integer buff returns nothing
    local real x = -2400.0 + 600.0 * ModuloInteger(frf_n, 9)
    local real y = 1800.0 - 900.0 * (frf_n / 9)
    set frf_u[frf_n] = CreateUnit(Player(0), id, x, y, 0.0)
    call UnitRemoveAbility(frf_u[frf_n], 'Aatk')
    if id == 'Hpal' then
        call UnitAddItemById(frf_u[frf_n], 'clfm')
    elseif id == 'Edem' then
        call SelectHeroSkill(frf_u[frf_n], 'AEim')
        call SetUnitState(frf_u[frf_n], UNIT_STATE_MANA, 300.0)
        call IssueImmediateOrder(frf_u[frf_n], "immolation")
    endif
    set frf_name[frf_n] = name
    set frf_filter[frf_n] = filter
    set frf_buff[frf_n] = buff
    set frf_n = frf_n + 1
endfunction

function FRF_Four takes string filter returns nothing
    call FRF_Put("panda", filter, 'npn1', 'Bpig')
    call FRF_Put("infernal", filter, 'ninf', 'BNpi')
    call FRF_Put("hunter", filter, 'Edem', 'BEim')
    call FRF_Put("cloak", filter, 'Hpal', 'BIcf')
endfunction

function FRF_Rows takes nothing returns nothing
    local integer i = 0
    local string f
    local integer c
    loop
        exitwhen i >= frf_n
        set f = frf_filter[i]
        set c = UnitCountBuffsEx(frf_u[i], FRF_Has(f, "P"), FRF_Has(f, "N"), FRF_Has(f, "M"), FRF_Has(f, "H"), FRF_Has(f, "T"), FRF_Has(f, "A"), FRF_Has(f, "D"))
        call UnitRemoveBuffsEx(frf_u[i], FRF_Has(f, "P"), FRF_Has(f, "N"), FRF_Has(f, "M"), FRF_Has(f, "H"), FRF_Has(f, "T"), FRF_Has(f, "A"), FRF_Has(f, "D"))
        call Preload("PROBE " + frf_name[i] + " " + f + " | " + I2S(c) + " " + I2S(GetUnitAbilityLevel(frf_u[i], frf_buff[i])))
        set i = i + 1
    endloop
    call FRF_End()
endfunction

function FRF_Run takes nothing returns nothing
    call FRF_Four("P")
    call FRF_Four("N")
    call FRF_Four("PNM")
    call FRF_Four("PNH")
    call FRF_Four("PNT")
    call FRF_Four("PNA")
    call FRF_Four("PND")
    call FRF_Four("PNMHTAD")
    call FRF_Four("PMH")
    call TimerStart(CreateTimer(), 1.5, false, function FRF_Rows)
endfunction

function Probe_Start takes nothing returns nothing
    local group g = CreateGroup()
    local trigger t = CreateTrigger()
    call GroupEnumUnitsInRect(g, bj_mapInitialPlayableArea, null)
    call ForGroup(g, function FRF_Clear)
    call DestroyGroup(g)
    call PreloadGenClear()
    call PreloadGenStart()
    call TriggerRegisterTimerEvent(t, 0.5, false)
    call TriggerAddAction(t, function FRF_Run)
endfunction
