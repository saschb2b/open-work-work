// #2309. Even Priests are human, odd are computer without a script. All get healoff,
// the second pair then casts Inner Fire. A second healoff checks the switch after healing.
// globals
//     unit array ap_p
//     unit array ap_u
// endglobals
function AP_End takes nothing returns nothing
    local integer i = 0
    loop
        exitwhen i == 4
        call Preload("PROBE "+I2S(i)+" life "+I2S(R2I(GetWidgetLife(ap_u[i])))+" order "+I2S(GetUnitCurrentOrder(ap_p[i])))
        if IssueImmediateOrder(ap_p[i],"healoff") then
            call Preload("PROBE second off "+I2S(i))
        endif
        set i = i+1
    endloop
    call Preload("PROBE done S end")
    call PreloadGenEnd("auto-priest.txt")
endfunction
function AP_Off takes nothing returns nothing
    local integer i = 0
    loop
        exitwhen i == 4
        if IssueImmediateOrder(ap_p[i],"healoff") then
            call Preload("PROBE off "+I2S(i))
        endif
        call SetWidgetLife(ap_u[i],250)
        if i >= 2 then
            call IssueTargetOrder(ap_p[i],"innerfire",ap_u[i])
        endif
        set i = i+1
    endloop
endfunction
function Probe_Start takes nothing returns nothing
    local integer i = 0
    local player p
    local real x
    call PreloadGenClear()
    call PreloadGenStart()
    loop
        exitwhen i == 4
        set p = Player(ModuloInteger(i,2))
        set x = -3000 + 2000*i
        call SetPlayerTechResearched(p,'Rhpt',2)
        set ap_p[i] = CreateUnit(p,'hmpr',x,-2400,0)
        set ap_u[i] = CreateUnit(p,'hwat',x+180,-2400,0)
        call PauseUnit(ap_u[i],true)
        set i = i+1
    endloop
    call TimerStart(CreateTimer(),0.2,false,function AP_Off)
    call TimerStart(CreateTimer(),6,false,function AP_End)
endfunction
