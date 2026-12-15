// Shared half of the input probes (tools/parity/probes/input-probe.py splices it in front of a scene's own probe).
// A scene sets up units, calls IP_Begin(seconds) at the end of its Probe_Start, and the clicks and keys come from the
// input script, played by input-probe.py on both engines. This half only watches and writes rows, each a game second
// (clock started at Probe_Start) and a word:
//   SEL name,name,...   player 0's selection (GroupEnumUnitsSelected order) whenever it changes
//   CAM x y             the camera target (rounded to 16) when it moves; the first row is the start
//   ORD name order x y  a watched unit's order id (the string) and position (rounded to 16) when the order changes
//   RES gold lumber used/cap  player 0's resources whenever one changes
//   plus whatever the scene logs through IP_Row.
// The rows are rewritten into input-live.txt after each change, so a run that is cut short still has them; at the
// end it writes the same into input-trace.txt (PROBE done S end last). input-ready.txt is written at IP_Begin: the
// retail driver (input-driver.py) waits for it before its first click.
// globals
//     timer ip_clock = null
//     string array ip_rows
//     integer ip_count = 0
//     string array ip_name
//     integer ip_names = 0
//     string ip_sel = "?"
//     integer ip_camx = -99999
//     integer ip_camy = -99999
//     unit array ip_watch
//     string array ip_order
//     integer ip_watched = 0
//     string ip_res = ""
//     real ip_end = 30.0
//     integer ip_stage = 0
//     boolean ip_keep = false
//     unit array ip_made
//     integer ip_mades = 0
//     destructable array ip_trees
//     integer ip_treec = 0
//     item array ip_items
//     integer ip_itemc = 0
// endglobals

function IP_WriteRows takes string name returns nothing
    local integer i = 0
    call PreloadGenClear()
    call PreloadGenStart()
    loop
        exitwhen i >= ip_count
        call Preload("PROBE " + ip_rows[i])
        set i = i + 1
    endloop
    call Preload("PROBE done S end")
    call PreloadGenEnd(name)
endfunction

// Selection and camera changes give each player a different ip_count. Enter the host's context before the
// loop so another player's shorter trace cannot end the host's file early (#2469).
function IP_Flush takes string name returns nothing
    if GetLocalPlayer() == Player(0) then
        call IP_WriteRows(name)
    endif
endfunction

function IP_Row takes string what returns nothing
    local string t = "0.00"
    if ip_clock != null then
        set t = R2SW(TimerGetElapsed(ip_clock), 1, 2)
    endif
    set ip_rows[ip_count] = t + " " + what
    set ip_count = ip_count + 1
    call IP_Flush("input-live.txt")
endfunction

function IP_Tag takes unit u, string name returns unit
    set ip_names = ip_names + 1
    set ip_name[ip_names] = name
    call SetUnitUserData(u, ip_names)
    return u
endfunction

function IP_Name takes unit u returns string
    if u == null then
        return "null"
    endif
    if GetUnitUserData(u) == 0 then
        return "?" + I2S(GetUnitTypeId(u))
    endif
    return ip_name[GetUnitUserData(u)]
endfunction

function IP_Make takes player p, integer id, real x, real y, string name returns unit
    local unit u = CreateUnit(p, id, x, y, 270.0)
    call SetUnitAcquireRange(u, 0.0)
    set ip_made[ip_mades] = u
    set ip_mades = ip_mades + 1
    return IP_Tag(u, name)
endfunction

function IP_Tree takes real x, real y returns destructable
    set ip_trees[ip_treec] = CreateDestructable('LTlt', x, y, 270.0, 1.0, 0)
    set ip_treec = ip_treec + 1
    return ip_trees[ip_treec - 1]
endfunction

function IP_Item takes integer id, real x, real y returns item
    set ip_items[ip_itemc] = CreateItem(id, x, y)
    set ip_itemc = ip_itemc + 1
    return ip_items[ip_itemc - 1]
endfunction

// Removes what IP_Make, IP_Tree and IP_Item made, forgets the watched units and clears the selection.
function IP_Reset takes nothing returns nothing
    call ClearSelection()
    loop
        exitwhen ip_mades == 0
        set ip_mades = ip_mades - 1
        call RemoveUnit(ip_made[ip_mades])
    endloop
    loop
        exitwhen ip_treec == 0
        set ip_treec = ip_treec - 1
        call RemoveDestructable(ip_trees[ip_treec])
    endloop
    loop
        exitwhen ip_itemc == 0
        set ip_itemc = ip_itemc - 1
        call RemoveItem(ip_items[ip_itemc])
    endloop
    set ip_watched = 0
endfunction

function IP_Round takes real v returns string
    return I2S(R2I(v / 16.0 + 0.5) * 16)
endfunction

function IP_Watch takes unit u returns nothing
    set ip_watch[ip_watched] = u
    set ip_order[ip_watched] = "?"
    set ip_watched = ip_watched + 1
endfunction

function IP_Poll takes nothing returns nothing
    local group g = CreateGroup()
    local unit u
    local string sel = ""
    local string o
    local string now
    local integer i = 0
    local integer cx = R2I(GetCameraTargetPositionX() / 16.0 + 0.5) * 16
    local integer cy = R2I(GetCameraTargetPositionY() / 16.0 + 0.5) * 16
    call GroupEnumUnitsSelected(g, Player(0), null)
    loop
        set u = FirstOfGroup(g)
        exitwhen u == null
        set sel = sel + IP_Name(u) + ","
        call GroupRemoveUnit(g, u)
    endloop
    call DestroyGroup(g)
    if sel != ip_sel then
        set ip_sel = sel
        call IP_Row("SEL " + sel)
    endif
    if cx != ip_camx or cy != ip_camy then
        set ip_camx = cx
        set ip_camy = cy
        call IP_Row("CAM " + I2S(cx) + " " + I2S(cy))
    endif
    loop
        exitwhen i >= ip_watched
        set u = ip_watch[i]
        set o = OrderId2String(GetUnitCurrentOrder(u))
        if o == null or o == "" then
            set o = I2S(GetUnitCurrentOrder(u))
        endif
        if GetUnitCurrentOrder(u) == 0 then
            set o = "none"
        endif
        if o != ip_order[i] then
            set ip_order[i] = o
            call IP_Row("ORD " + IP_Name(u) + " " + o + " " + IP_Round(GetUnitX(u)) + " " + IP_Round(GetUnitY(u)))
        endif
        set i = i + 1
    endloop
    set now = I2S(GetPlayerState(Player(0), PLAYER_STATE_RESOURCE_GOLD)) + " " + I2S(GetPlayerState(Player(0), PLAYER_STATE_RESOURCE_LUMBER)) + " " + I2S(GetPlayerState(Player(0), PLAYER_STATE_RESOURCE_FOOD_USED)) + "/" + I2S(GetPlayerState(Player(0), PLAYER_STATE_RESOURCE_FOOD_CAP))
    if now != ip_res then
        set ip_res = now
        call IP_Row("RES " + now)
    endif
endfunction

function IP_Done takes nothing returns nothing
    call IP_Row("end")
    call IP_Flush("input-trace.txt")
endfunction

function IP_Remove takes nothing returns nothing
    call RemoveUnit(GetEnumUnit())
endfunction

// Every unit the stock map made (creeps, mines, shops, start units) is removed: a scene brings what it needs.
function IP_Clean takes nothing returns nothing
    local group g = CreateGroup()
    call GroupEnumUnitsInRect(g, bj_mapInitialPlayableArea, null)
    call ForGroup(g, function IP_Remove)
    call DestroyGroup(g)
endfunction

// A chat line "sN" (`console sN` in the script) runs the scene's Scene_Stage with ip_stage = N, after IP_Reset.
function IP_Chat takes nothing returns nothing
    local string t = GetEventPlayerChatString()
    set ip_stage = S2I(SubString(t, 1, StringLength(t)))
    if not ip_keep then
        call IP_Reset()
    endif
    call IP_Row("STAGE " + I2S(ip_stage))
    call ExecuteFunc("Scene_Stage")
endfunction

function IP_Begin takes real seconds returns nothing
    local trigger t = CreateTrigger()
    local integer n = 1
    loop
        exitwhen n > 150
        call TriggerRegisterPlayerChatEvent(t, Player(0), "s" + I2S(n), true)
        set n = n + 1
    endloop
    call TriggerAddAction(t, function IP_Chat)
    set ip_end = seconds
    set ip_clock = CreateTimer()
    call TimerStart(ip_clock, 100000.0, false, null)
    call FogEnable(false)
    call FogMaskEnable(false)
    call TimerStart(CreateTimer(), 0.05, true, function IP_Poll)
    call TimerStart(CreateTimer(), seconds, false, function IP_Done)
    call IP_Row("begin")
    call IP_Flush("input-ready.txt")
endfunction
