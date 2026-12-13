// #1096, (2)BootyBay. Never start or destroy the state modifiers. Query immediately, at 1 s and at 5 s.
globals
    fogmodifier array keep
    string initial
    string one
endglobals

function Cell takes real x, real y returns string
    if IsVisibleToPlayer(x,y,Player(0)) then
        return "V"
    elseif IsFoggedToPlayer(x,y,Player(0)) then
        return "F"
    endif
    return "M"
endfunction

function Row takes real y, fogstate state, integer base returns nothing
    local player p = Player(0)
    set keep[base] = CreateFogModifierRect(p,state,Rect(-3328,y-256,-2816,y+256),false,false)
    set keep[base+1] = CreateFogModifierRadius(p,state,-2048,y,256,false,false)
    set keep[base+2] = CreateFogModifierRadiusLoc(p,state,Location(-1024,y),256,false,false)
    set keep[base+3] = CreateFogModifierRect(p,state,Rect(-256,y-256,256,y+256),true,true)
    set keep[base+4] = CreateFogModifierRadius(p,state,1024,y,256,true,true)
    set keep[base+5] = CreateFogModifierRadiusLoc(p,state,Location(2048,y),256,true,true)
endfunction

function ReadRow takes real y returns string
    return Cell(-3072,y)+Cell(-2048,y)+Cell(-1024,y)+Cell(0,y)+Cell(1024,y)+Cell(2048,y)
endfunction

function ReadAll takes nothing returns string
    local integer i = 0
    local string small = ""
    local string wide = ""
    local string corner = ""
    loop
        exitwhen i == 16
        set small = small + Cell(-4096+528*i,1024)
        set corner = corner + Cell(-4096+528*i-64,960)
        set wide = wide + Cell(-4096+528*i,2048)
        set i = i+1
    endloop
    return ReadRow(-2048)+" "+ReadRow(-1024)+" "+ReadRow(0)+" small "+small+" corner "+corner+" wide "+wide
endfunction

function First takes nothing returns nothing
    set one = ReadAll()
endfunction

function Report takes nothing returns nothing
    call PreloadGenClear()
    call PreloadGenStart()
    call Preload("PR immediate "+initial)
    call Preload("PR one "+one)
    call Preload("PR five "+ReadAll())
    call PreloadGenEnd("modifier-create.txt")
endfunction

function main takes nothing returns nothing
    local integer i = 0
    local real x
    call SetCameraBounds(-9728,-5120,9728,3584,-9728,3584,9728,-5120)
    call InitBlizzard()
    call SetFogStateRect(Player(0),FOG_OF_WAR_VISIBLE,Rect(-3840,-1408,2816,-640),false)
    call Row(-2048,FOG_OF_WAR_FOGGED,0)
    call Row(-1024,FOG_OF_WAR_MASKED,6)
    call Row(0,FOG_OF_WAR_VISIBLE,12)
    loop
        exitwhen i == 16
        set x = -4096+528*i
        set keep[18+i] = CreateFogModifierRect(Player(0),FOG_OF_WAR_VISIBLE,Rect(x-51,922,x+51,1126),true,false)
        call DestroyFogModifier(CreateFogModifierRect(Player(0),FOG_OF_WAR_VISIBLE,Rect(x-128,1792,x+128,2304),true,false))
        set i = i+1
    endloop
    set initial = ReadAll()
    call TimerStart(CreateTimer(),1,false,function First)
    call TimerStart(CreateTimer(),5,false,function Report)
endfunction

function config takes nothing returns nothing
    call SetPlayers(2)
    call SetTeams(2)
    call SetGamePlacement(MAP_PLACEMENT_TEAMS_TOGETHER)
    call DefineStartLocation(0,1800,1800)
    call DefineStartLocation(1,-1800,1800)
    call SetPlayerStartLocation(Player(0),0)
    call SetPlayerStartLocation(Player(1),1)
    call SetPlayerColor(Player(0),ConvertPlayerColor(0))
    call SetPlayerColor(Player(1),ConvertPlayerColor(1))
    call SetPlayerRacePreference(Player(0),RACE_PREF_HUMAN)
    call SetPlayerRacePreference(Player(1),RACE_PREF_HUMAN)
    call SetPlayerController(Player(0),MAP_CONTROL_USER)
    call SetPlayerController(Player(1),MAP_CONTROL_COMPUTER)
    call SetPlayerTeam(Player(0),0)
    call SetPlayerTeam(Player(1),1)
    call SetPlayerSlotAvailable(Player(0),MAP_CONTROL_USER)
    call SetPlayerSlotAvailable(Player(1),MAP_CONTROL_COMPUTER)
endfunction
