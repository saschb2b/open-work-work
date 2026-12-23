// PROBE (#3216): which removals of buffs take a timed life away.
// Footmen with a timed life of 4 s, one for each removal, 1 s later. "simple": UnitRemoveBuffs, else UnitRemoveBuffsEx; the
// letters are the natives' booleans that are true: Positive, Negative, Magic, pHysical, Timed life, Aura, auto Dispel. Rows:
// the removal | UnitCountBuffsEx for Timed life alone before it, whether BTLF is there after it, whether the unit lives at 6 s.
// Run: tools/oww.py parity life-removal --ensure --timeout 200 --stock <flat map>
//
// globals
//     unit array lrm_u
//     string array lrm_filter
//     string array lrm_log
//     integer lrm_n = 0
// endglobals

function LRM_Clear takes nothing returns nothing
    call RemoveUnit(GetEnumUnit())
endfunction

function LRM_B takes boolean b returns string
    if b then
        return "true"
    endif
    return "false"
endfunction

function LRM_End takes nothing returns nothing
    call Preload("PROBE done S end")
    call PreloadGenEnd("life-removal.txt")
endfunction

function LRM_Has takes string s, string c returns boolean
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

function LRM_Put takes string filter returns nothing
    set lrm_u[lrm_n] = CreateUnit(Player(0), 'hfoo', -2400.0 + 500.0 * ModuloInteger(lrm_n, 10), 1800.0 - 800.0 * (lrm_n / 10), 0.0)
    call UnitApplyTimedLife(lrm_u[lrm_n], 'BTLF', 4.0)
    set lrm_filter[lrm_n] = filter
    set lrm_n = lrm_n + 1
endfunction

function LRM_Take takes nothing returns nothing
    local integer i = 0
    local string f
    loop
        exitwhen i >= lrm_n
        set f = lrm_filter[i]
        set lrm_log[i] = I2S(UnitCountBuffsEx(lrm_u[i], false, false, false, false, true, false, false))
        if SubString(f, 0, 6) == "simple" then
            call UnitRemoveBuffs(lrm_u[i], LRM_Has(f, "P"), LRM_Has(f, "N"))
        else
            call UnitRemoveBuffsEx(lrm_u[i], LRM_Has(f, "P"), LRM_Has(f, "N"), LRM_Has(f, "M"), LRM_Has(f, "H"), LRM_Has(f, "T"), LRM_Has(f, "A"), LRM_Has(f, "D"))
        endif
        set lrm_log[i] = lrm_log[i] + " " + I2S(GetUnitAbilityLevel(lrm_u[i], 'BTLF'))
        set i = i + 1
    endloop
endfunction

function LRM_Rows takes nothing returns nothing
    local integer i = 0
    loop
        exitwhen i >= lrm_n
        if GetWidgetLife(lrm_u[i]) > 0.5 then
            set lrm_log[i] = lrm_log[i] + " alive"
        else
            set lrm_log[i] = lrm_log[i] + " dead"
        endif
        call Preload("PROBE " + lrm_filter[i] + " | " + lrm_log[i])
        set i = i + 1
    endloop
    call LRM_End()
endfunction

function LRM_Run takes nothing returns nothing
    call LRM_Put("simple")
    call LRM_Put("simple P")
    call LRM_Put("simple N")
    call LRM_Put("simple PN")
    call LRM_Put("T")
    call LRM_Put("PT")
    call LRM_Put("NT")
    call LRM_Put("PNT")
    call LRM_Put("PNA")
    call LRM_Put("PNTA")
    call LRM_Put("PNMT")
    call LRM_Put("PNHT")
    call LRM_Put("PNTD")
    call TimerStart(CreateTimer(), 1.0, false, function LRM_Take)
    call TimerStart(CreateTimer(), 6.0, false, function LRM_Rows)
endfunction

function Probe_Start takes nothing returns nothing
    local group g = CreateGroup()
    local trigger t = CreateTrigger()
    call GroupEnumUnitsInRect(g, bj_mapInitialPlayableArea, null)
    call ForGroup(g, function LRM_Clear)
    call DestroyGroup(g)
    call PreloadGenClear()
    call PreloadGenStart()
    call TriggerRegisterTimerEvent(t, 0.5, false)
    call TriggerAddAction(t, function LRM_Run)
endfunction
