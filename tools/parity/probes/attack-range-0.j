// #2939: how near a weapon with a range of 0 has to come. Lost Temple's creeps are removed first; four lanes 700 apart,
// 4 s each: a custom type walks 300 to a paused enemy Footman. Rows: "<type> range <range>: gap <centre distance at the
// first hit> end <centre distance at 4 s> hits <count>". The Footman's collision is 31, the Peasant's 16.
// Run: python3 tools/parity/probes/empty-unit-fields.py tools/parity/probes/attack-range-0.j
// globals
//     integer array ar_type
//     string array ar_name
//     integer array ar_vic
//     integer ar_count = 0
//     integer ar_at = 0
//     unit array ar_a
//     unit array ar_v
//     real array ar_gap
//     integer array ar_hits
//     trigger ar_hit = null
// endglobals

function AR_Type takes integer id, string name returns nothing
    set ar_type[ar_count] = id
    set ar_name[ar_count] = name
    set ar_vic[ar_count] = 'hfoo'
    set ar_count = ar_count + 1
endfunction

function AR_At takes integer id, string name, integer vic returns nothing
    call AR_Type(id, name)
    set ar_vic[ar_count - 1] = vic
endfunction

function AR_Types takes nothing returns nothing
    call AR_Type('h000', "hfoo.ua1r=0")
    call AR_Type('h001', "hfoo.ua1r=1")
    call AR_Type('h002', "hfoo.ua1r=15")
    call AR_Type('h003', "hfoo.ua1r=30")
    call AR_Type('h004', "hfoo.ua1r=45")
    call AR_Type('h005', "hfoo.ua1r=60")
    call AR_Type('h006', "hrif.ua1r=0")
    call AR_Type('h007', "hrif.ua1r=15")
    call AR_Type('h008', "hrif.ua1r=30")
    call AR_Type('h009', "hrif.ua1r=60")
    call AR_Type('h00A', "hpea.ua1r=0")
    call AR_Type('h00B', "hpea.ua1r=30")
    call AR_Type('h00C', "hkni.ua1r=0")
    call AR_Type('h00D', "hkni.ua1r=30")
    call AR_Type('h00E', "hfoo.ua1r=0;umvs=150")
    call AR_Type('h00F', "hfoo.ua1r=0;umvs=400")
    call AR_At('h000', "hfoo at hpea 0", 'hpea')
    call AR_At('h003', "hfoo at hpea 30", 'hpea')
    call AR_At('h00A', "hpea at hpea 0", 'hpea')
    call AR_At('h006', "hrif at hpea 0", 'hpea')
    call AR_At('h000', "hfoo at hgtw 0", 'hgtw')
    call AR_At('h003', "hfoo at hgtw 30", 'hgtw')
    call AR_At('hfoo', "hfoo at hgtw 90", 'hgtw')
    call AR_At('h006', "hrif at hgtw 0", 'hgtw')
endfunction

function AR_X takes integer lane returns real
    return -3700.0 + 700.0 * lane
endfunction

function AR_Gap takes integer lane returns string
    local real x = GetUnitX(ar_v[lane]) - GetUnitX(ar_a[lane])
    local real y = GetUnitY(ar_v[lane]) - GetUnitY(ar_a[lane])
    return R2SW(SquareRoot(x * x + y * y), 1, 1)
endfunction

function AR_Hurt takes nothing returns nothing
    local integer lane = 0
    loop
        exitwhen lane > 3
        if GetTriggerUnit() == ar_v[lane] then
            if ar_hits[lane] == 0 then
                call Preload("PROBE " + ar_name[ar_at + lane] + ": gap " + AR_Gap(lane))
            endif
            set ar_hits[lane] = ar_hits[lane] + 1
        endif
        set lane = lane + 1
    endloop
endfunction

function AR_Next takes nothing returns nothing
    local integer lane = 0
    loop
        exitwhen lane > 3 or ar_at < 0 or ar_at + lane >= ar_count
        call Preload("PROBE " + ar_name[ar_at + lane] + ": end " + AR_Gap(lane) + " hits " + I2S(ar_hits[lane]))
        call RemoveUnit(ar_a[lane])
        call RemoveUnit(ar_v[lane])
        set lane = lane + 1
    endloop
    set ar_at = ar_at + 4
    if ar_at >= ar_count then
        call PauseTimer(GetExpiredTimer())
        call Preload("PROBE done S end")
        call PreloadGenEnd("attack-range-0.txt")
        return
    endif
    set lane = 0
    loop
        exitwhen lane > 3 or ar_at + lane >= ar_count
        set ar_a[lane] = CreateUnit(Player(0), ar_type[ar_at + lane], AR_X(lane), -2880.0, 0.0)
        set ar_v[lane] = CreateUnit(Player(1), ar_vic[ar_at + lane], AR_X(lane) + 300.0, -2880.0, 180.0)
        call PauseUnit(ar_v[lane], true)
        set ar_hits[lane] = 0
        call TriggerRegisterUnitEvent(ar_hit, ar_v[lane], EVENT_UNIT_DAMAGED)
        call IssueTargetOrder(ar_a[lane], "attack", ar_v[lane])
        set lane = lane + 1
    endloop
endfunction

function AR_Remove takes nothing returns nothing
    call RemoveUnit(GetEnumUnit())
endfunction

function Probe_Start takes nothing returns nothing
    local group g = CreateGroup()
    call PreloadGenClear()
    call PreloadGenStart()
    call FogEnable(false)
    call FogMaskEnable(false)
    call GroupEnumUnitsInRange(g, 0.0, 0.0, 20000.0, null)
    call ForGroup(g, function AR_Remove)
    call DestroyGroup(g)
    call AR_Types()
    set ar_hit = CreateTrigger()
    call TriggerAddAction(ar_hit, function AR_Hurt)
    set ar_at = -4
    call TimerStart(CreateTimer(), 4.0, true, function AR_Next)
endfunction
