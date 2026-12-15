// Run on a flat map with input-anchors.txt. Each even stage moves the same actor off the cell corner.
// globals
//     unit actor = null
// endglobals
function Scene_Stage takes nothing returns nothing
    local integer id = 'hfoo'
    if ip_stage == 3 then
        set id = 'hmpr'
    elseif ip_stage == 5 then
        set id = 'earc'
    endif
    if ModuloInteger(ip_stage,2) == 1 then
        if actor != null then
            call RemoveUnit(actor)
        endif
        set actor = CreateUnit(Player(0),id,0,0,270)
        call SetCameraPosition(0,0)
    else
        call SetUnitPosition(actor,261,5)
        call SetCameraPosition(261,5)
    endif
    call SelectUnit(actor,true)
    call DisplayTimedTextToPlayer(Player(0),0,0,3,GetUnitName(actor)+" "+R2S(GetUnitX(actor))+" "+R2S(GetUnitY(actor)))
endfunction
function Probe_Start takes nothing returns nothing
    call IP_Clean()
    set ip_keep = true
    call IP_Begin(180)
endfunction
