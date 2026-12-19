// SCENE for input-probe.py (#3175): a Footman beside brown prisoners that Blizzard.j's MakeUnitRescuableToForceBJ marked
// for the player. Two Grunts and a Farm in range turn red; the Grunt at the far right is out of reach, also of those, and stays brown.
// globals
// endglobals

function Rsc_Keep takes unit u returns nothing
    set ip_made[ip_mades] = u
    set ip_mades = ip_mades + 1
endfunction

function Rsc_Prisoner takes integer id, real x, real y returns nothing
    local unit u = CreateUnit(Player(11), id, x, y, 270.0)
    call Rsc_Keep(u)
    call MakeUnitRescuableToForceBJ(u, true, bj_FORCE_PLAYER[0])
    set u = null
endfunction

function Rsc_Show takes nothing returns nothing
    local integer i = 0
    loop
        exitwhen i >= ip_mades
        call IP_Row("OWNER " + UnitId2String(GetUnitTypeId(ip_made[i])) + " " + I2S(GetPlayerId(GetOwningPlayer(ip_made[i]))))
        set i = i + 1
    endloop
endfunction

function Scene_Stage takes nothing returns nothing
    local real x = GetStartLocationX(0)
    local real y = GetStartLocationY(0)
    call SetPlayerAlliance(Player(0), Player(11), ALLIANCE_PASSIVE, true)
    call SetPlayerAlliance(Player(11), Player(0), ALLIANCE_PASSIVE, true)
    call SetCameraField(CAMERA_FIELD_TARGET_DISTANCE, 1200.0, 0.0)
    call SetCameraPosition(x, y)
    call ClearTextMessages()
    call TriggerSleepAction(1.0)
    call IP_Make(Player(0), 'hfoo', x - 350.0, y - 60.0, "footman")
    call Rsc_Prisoner('ogru', x - 450.0, y + 60.0)
    call Rsc_Prisoner('ogru', x - 250.0, y + 60.0)
    call Rsc_Prisoner('hhou', x - 64.0, y + 64.0)
    call Rsc_Prisoner('ogru', x + 440.0, y + 60.0)
    call TriggerSleepAction(3.0)
    call Rsc_Show()
    call IP_Row("GO")
endfunction

function Probe_Start takes nothing returns nothing
    call IP_Clean()
    call PanCameraToTimed(GetStartLocationX(0), GetStartLocationY(0), 0.0)
    call IP_Begin(40.0)
endfunction
