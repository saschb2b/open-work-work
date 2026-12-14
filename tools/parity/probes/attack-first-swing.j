// When the first swing of an Attack order starts in 1.29.2, for units already standing (made 2 s before) and units
// made in the same instant as the order, facing their in-range paused target. Rifleman (instant, 400 away), Archer
// (missile, 400), Footman (melee, 100); five of each per case. Lines:
//   a <t since the order> <case> <unit><i>
// Splice into (4)LostTemple.w3m: python3 tools/oww.py parity tools/parity/probes/attack-first-swing.j --record
// globals
//     unit array afs_att
//     string array afs_name
//     integer afs_n = 0
//     timer afs_clock = null
//     boolean array afs_seen
// endglobals

function AFS_OnSwing takes nothing returns nothing
    local integer i = 0
    loop
        exitwhen i >= afs_n
        if afs_att[i] == GetAttacker() and not afs_seen[i] then
            set afs_seen[i] = true
            call Preload("PROBE a " + R2S(TimerGetElapsed(afs_clock)) + " " + afs_name[i])
        endif
        set i = i + 1
    endloop
endfunction

function AFS_Make takes integer id, string name, real x, real y, real dist returns nothing
    local unit t = CreateUnit(Player(1), 'hfoo', x, y - dist, 90.0)
    call PauseUnit(t, true)
    call BlzSetUnitMaxHP(t, 100000)
    call SetUnitState(t, UNIT_STATE_LIFE, 100000.0)
    set afs_att[afs_n] = CreateUnit(Player(0), id, x, y, 270.0)
    call SetUnitUserData(afs_att[afs_n], GetHandleId(t))
    set afs_name[afs_n] = name
    set afs_n = afs_n + 1
    call SaveUnitHandle(bj_lastCreatedHashtable, 0, afs_n - 1, t)
    set t = null
endfunction

function AFS_Row takes string tag, real y returns nothing
    local integer k = 0
    loop
        exitwhen k >= 5
        call AFS_Make('hrif', tag + " rifle" + I2S(k), -4300.0 + 250.0 * k, y, 400.0)
        call AFS_Make('earc', tag + " archer" + I2S(k), -3000.0 + 250.0 * k, y, 400.0)
        call AFS_Make('hfoo', tag + " foot" + I2S(k), -1700.0 + 250.0 * k, y, 100.0)
        set k = k + 1
    endloop
endfunction

function AFS_Order takes integer from returns nothing
    local integer i = from
    loop
        exitwhen i >= afs_n
        call IssueTargetOrder(afs_att[i], "attack", LoadUnitHandle(bj_lastCreatedHashtable, 0, i))
        set i = i + 1
    endloop
endfunction

function AFS_End takes nothing returns nothing
    call Preload("PROBE done S end")
    call PreloadGenEnd("attack-first-swing.txt")
endfunction

function AFS_Go takes nothing returns nothing
    local integer from = afs_n
    call TimerStart(afs_clock, 1000.0, false, null)
    call AFS_Order(0)
    call AFS_Row("new", -3400.0)
    call AFS_Order(from)
    call TimerStart(CreateTimer(), 4.0, false, function AFS_End)
endfunction

function Probe_Start takes nothing returns nothing
    local group g = CreateGroup()
    local unit u
    local trigger tr = CreateTrigger()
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
    set bj_lastCreatedHashtable = InitHashtable()
    set afs_clock = CreateTimer()
    call TriggerRegisterPlayerUnitEvent(tr, Player(0), EVENT_PLAYER_UNIT_ATTACKED, null)
    call TriggerRegisterPlayerUnitEvent(tr, Player(1), EVENT_PLAYER_UNIT_ATTACKED, null)
    call TriggerAddAction(tr, function AFS_OnSwing)
    call AFS_Row("old", -2700.0)
    call TimerStart(CreateTimer(), 2.0, false, function AFS_Go)
endfunction
