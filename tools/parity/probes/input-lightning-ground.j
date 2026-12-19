// SCENE for input-probe.py (#3165), on the stock map:
//   s1, s2  AddLightning (pale blue) on high and on low ground beside AddLightningEx from 0 (red) and from the ground's height (green), all
//           on one line, so the bolt that AddLightning matches hides under it
//   s3      a Footman and an Archer with Lightning Attack (Alit) hit a Knight; a bolt on high marks each damage event of
//           theirs for a tenth of a second (the Archer's behind the Footman's)
//   s4      a Chimaera and a Thunder Lizard, which have it of their own, hit a Knight
//   s5      a Chimaera hits a Farm
// The rows give the height of the ground.
// globals
//     lightning array lg_bolts
//     real lg_x = 0.0
//     real lg_y = 0.0
// endglobals
function LG_Height takes real x, real y returns real
    local location l = Location(x, y)
    local real z = GetLocationZ(l)
    call RemoveLocation(l)
    set l = null
    return z
endfunction

// The nearest place whose ground is flat for 600 to the right and lies above 100 (or below -60).
function LG_Find takes boolean high returns nothing
    local real x = -4000.0
    local real y
    local real z
    loop
        exitwhen x > 4000.0
        set y = -4000.0
        loop
            exitwhen y > 4000.0
            set z = LG_Height(x, y)
            if RAbsBJ(LG_Height(x + 600.0, y) - z) < 4.0 and RAbsBJ(LG_Height(x + 300.0, y) - z) < 4.0 and ((high and z > 100.0) or (not high and z < -60.0)) then
                set lg_x = x
                set lg_y = y
                return
            endif
            set y = y + 128.0
        endloop
        set x = x + 128.0
    endloop
    call IP_Row("no such ground")
endfunction

function LG_Bolts takes nothing returns nothing
    local real z = LG_Height(lg_x, lg_y)
    call IP_Row("GROUND " + R2S(lg_x) + " " + R2S(lg_y) + " " + R2S(z))
    set lg_bolts[0] = AddLightning("CLPB", false, lg_x, lg_y, lg_x + 600.0, lg_y)
    set lg_bolts[1] = AddLightningEx("AFOD", false, lg_x, lg_y, 0.0, lg_x + 600.0, lg_y, 0.0)
    set lg_bolts[2] = AddLightningEx("MBUR", false, lg_x, lg_y, z, lg_x + 600.0, lg_y, z)
    call SetCameraField(CAMERA_FIELD_ANGLE_OF_ATTACK, 320.0, 0.0)
    call SetCameraPosition(lg_x + 300.0, lg_y)
endfunction

function LG_MarkerOff takes nothing returns nothing
    call DestroyLightning(lg_bolts[3])
    call DestroyTimer(GetExpiredTimer())
endfunction

function LG_Damaged takes nothing returns nothing
    local real y = 250.0
    if GetUnitTypeId(GetEventDamageSource()) == 'earc' or GetUnitTypeId(GetEventDamageSource()) == 'echm' then
        set y = 400.0
    endif
    call IP_Row("DAMAGE " + IP_Name(GetEventDamageSource()) + " " + R2S(GetEventDamage()))
    call DestroyLightning(lg_bolts[3])
    set lg_bolts[3] = AddLightning("CLPB", false, -400.0, y, 0.0, y)
    call TimerStart(CreateTimer(), 0.1, false, function LG_MarkerOff)
endfunction

function Scene_Stage takes nothing returns nothing
    local unit a
    local unit b
    local unit t
    local trigger damaged
    if ip_stage < 3 then
        call LG_Find(ip_stage == 1)
        call LG_Bolts()
        return
    endif
    set damaged = CreateTrigger()
    if ip_stage == 3 then
        set a = IP_Make(Player(0), 'hfoo', -60.0, 0.0, "footman")
        set b = IP_Make(Player(0), 'earc', -400.0, 0.0, "archer")
        call UnitAddAbility(a, 'Alit')
        call UnitAddAbility(b, 'Alit')
    elseif ip_stage == 4 then
        set a = IP_Make(Player(0), 'nthl', -200.0, -100.0, "lizard")
        set b = IP_Make(Player(0), 'echm', -400.0, 100.0, "chimaera")
    else
        set b = IP_Make(Player(0), 'echm', -400.0, 0.0, "chimaera")
    endif
    if ip_stage == 5 then
        set t = IP_Make(Player(PLAYER_NEUTRAL_AGGRESSIVE), 'hhou', 60.0, 0.0, "farm")
    else
        set t = IP_Make(Player(PLAYER_NEUTRAL_AGGRESSIVE), 'hkni', 60.0, 0.0, "knight")
    endif
    call TriggerRegisterUnitEvent(damaged, t, EVENT_UNIT_DAMAGED)
    call TriggerAddAction(damaged, function LG_Damaged)
    call PauseUnit(t, true)
    call SetCameraField(CAMERA_FIELD_ANGLE_OF_ATTACK, 320.0, 0.0)
    call SetCameraPosition(0.0, 0.0)
    call IssueTargetOrder(a, "attack", t)
    call IssueTargetOrder(b, "attack", t)
endfunction

function Probe_Start takes nothing returns nothing
    call IP_Clean()
    call SuspendTimeOfDay(true)
    call SetTimeOfDay(12.0)
    call IP_Begin(60.0)
endfunction
