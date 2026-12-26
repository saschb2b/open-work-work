// SCENE for input-probe.py (#3249): how long a player goes on seeing a dead building in the fog. The map is a flat one
// whose Player 0 starts in the middle (plain.w3x).
//   s1  in sight: Player 1's Farm on the left, a Farm in the middle, a Barracks on the right
//   s2  the Farm in the middle is killed in sight
//   s3  the sight goes: its remains are what the player saw last
//   s4  in the fog: the left Farm is killed, the Barracks removed
// The rows say when each of the dead is gone for the scripts.
// globals
//     unit bt_unseen = null
//     unit bt_seen = null
//     unit bt_removed = null
//     fogmodifier bt_sight = null
//     boolean bt_unseen_gone = false
//     boolean bt_seen_gone = false
//     real bt_x = 0.0
//     real bt_y = 0.0
// endglobals

function BT_Watch takes nothing returns nothing
    if ip_stage >= 4 and not bt_unseen_gone and GetUnitTypeId(bt_unseen) == 0 then
        set bt_unseen_gone = true
        call IP_Row("unseen gone")
    endif
    if ip_stage >= 2 and not bt_seen_gone and GetUnitTypeId(bt_seen) == 0 then
        set bt_seen_gone = true
        call IP_Row("seen gone")
    endif
endfunction

function Scene_Stage takes nothing returns nothing
    call SetCameraPosition(bt_x, bt_y)
    set ip_keep = true
    if ip_stage == 1 then
        call FogEnable(true)
        set bt_sight = CreateFogModifierRadius(Player(0), FOG_OF_WAR_VISIBLE, bt_x, bt_y, 1500.0, true, false)
        call FogModifierStart(bt_sight)
        set bt_unseen = IP_Make(Player(1), 'hhou', bt_x - 384.0, bt_y + 64.0, "unseen")
        set bt_seen = IP_Make(Player(1), 'hhou', bt_x, bt_y + 64.0, "seen")
        set bt_removed = IP_Make(Player(1), 'hbar', bt_x + 448.0, bt_y + 64.0, "removed")
    elseif ip_stage == 2 then
        call KillUnit(bt_seen)
    elseif ip_stage == 3 then
        call FogModifierStop(bt_sight)
        call DestroyFogModifier(bt_sight)
    elseif ip_stage == 4 then
        call KillUnit(bt_unseen)
        call RemoveUnit(bt_removed)
    endif
    call IP_Row("stage")
endfunction

function Probe_Start takes nothing returns nothing
    call IP_Clean()
    set bt_x = GetStartLocationX(0)
    set bt_y = GetStartLocationY(0)
    call SetTimeOfDay(12.0)
    call SetTimeOfDayScale(0.0)
    call SetCameraPosition(bt_x, bt_y)
    call TimerStart(CreateTimer(), 0.1, true, function BT_Watch)
    call IP_Begin(90.0)
endfunction
