// Space after a scripted position, ordinary and flashy pings, an attack, then a replacement position (#2475).
// globals
// real qx
// real qy
// endglobals
function Scene_Stage takes nothing returns nothing
    local unit victim
    local unit enemy
    call SetCameraPosition(qx,qy)
    if ip_stage == 1 then
        call SetCameraQuickPosition(qx+700.,qy+300.)
    elseif ip_stage == 2 then
        call PingMinimap(qx+1000.,qy+1100.,3.)
        call PingMinimapEx(qx+1300.,qy+900.,3.,40,80,255,true)
    elseif ip_stage == 3 then
        set victim = IP_Make(Player(0),'hfoo',qx+3248.,qy+1248.,"victim")
        set enemy = IP_Make(Player(2),'hfoo',qx+3320.,qy+1248.,"enemy")
        call IssueTargetOrder(enemy,"attack",victim)
    elseif ip_stage == 4 then
        call SetCameraQuickPosition(qx-600.,qy+500.)
    endif
endfunction
function Probe_Start takes nothing returns nothing
    call IP_Clean()
    set ip_keep = true
    set qx = GetStartLocationX(0)
    set qy = GetStartLocationY(0)
    call SetCameraPosition(qx,qy)
    call IP_Begin(90.)
endfunction
