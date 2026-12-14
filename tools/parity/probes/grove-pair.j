// #1189. Lost Temple with its grove south-east of (1600,-6400) cleared, then exactly two Lordaeron Summer trees, one
// diagonal behind the other, from the grid origin (1536,-6400): pair B at (+256,+256) and (+384,+384), pair C half a
// tile east of B, D half a tile north, E both. 18 one-second scenes, midnight then noon: no trees, then each pair
// and its near tree alone, in that order. A paused Peasant stands at (1600,-6400); after a second each scene samples
// IsVisibleToPlayer every 64 units over (-128..+1024, -128..+1024) from the origin, one row per y, top row first.
// Pack: maptool -script "Maps/(4)LostTemple.w3m" -data War3.mpq -data War3x.mpq -j grove-pair.j -save grove-pair.w3m;
// run with tools/oww.py retail grove-pair.w3m --result grove-pair.txt. Lines "PAIR scene row bits".
globals
    integer step = 0
    unit scout
    string array rows
    destructable array trees
endglobals

function Clear takes nothing returns nothing
    call RemoveDestructable(GetEnumDestructable())
endfunction

function Grid takes nothing returns nothing
    local integer x
    local integer y = 16
    local string row
    loop
        set row = ""
        set x = -2
        loop
            if IsVisibleToPlayer(1536+x*64,-6400+y*64,Player(0)) then
                set row = row+"X"
            else
                set row = row+"."
            endif
            set x = x+1
            exitwhen x > 16
        endloop
        set rows[19*(step-1)+16-y] = row
        set y = y-1
        exitwhen y < -2
    endloop
endfunction

function Plant takes integer scene returns nothing
    local integer k = (scene-1)/2
    local real dx = 64*ModuloInteger(k,2)
    local real dy = 64*(k/2)
    if scene == 0 then
        return
    endif
    set trees[0] = CreateDestructable('LTlt',1792+dx,-6144+dy,270,1,0)
    if ModuloInteger(scene,2) == 1 then
        set trees[1] = CreateDestructable('LTlt',1920+dx,-6016+dy,270,1,0)
    endif
endfunction

function Step takes nothing returns nothing
    local integer i = 0
    if step > 0 then
        call Grid()
        call RemoveUnit(scout)
        call RemoveDestructable(trees[0])
        call RemoveDestructable(trees[1])
        set trees[0] = null
        set trees[1] = null
    endif
    if step == 18 then
        call PreloadGenClear()
        call PreloadGenStart()
        loop
            call Preload("PAIR "+I2S(i/19)+" "+I2S(ModuloInteger(i,19))+" "+rows[i])
            set i = i+1
            exitwhen i == step*19
        endloop
        call PreloadGenEnd("grove-pair.txt")
        call DestroyTimer(GetExpiredTimer())
    else
        call SetFloatGameState(GAME_STATE_TIME_OF_DAY,(step/9)*12)
        call Plant(ModuloInteger(step,9))
        set scout = CreateUnit(Player(0),'hpea',1600,-6400,270)
        call PauseUnit(scout,true)
    endif
    set step = step+1
endfunction

function main takes nothing returns nothing
    call SetCameraBounds(-7424,-7936,7424,7424,-7424,7424,7424,-7936)
    call InitBlizzard()
    call SuspendTimeOfDay(true)
    call EnumDestructablesInRect(Rect(1280,-7040,2816,-5120),null,function Clear)
    call TimerStart(CreateTimer(),1,true,function Step)
endfunction

function config takes nothing returns nothing
    call SetPlayers(1)
    call SetTeams(1)
    call SetGamePlacement(MAP_PLACEMENT_TEAMS_TOGETHER)
    call DefineStartLocation(0, 0.0, 0.0)
    call SetPlayerStartLocation(Player(0), 0)
    call SetPlayerColor(Player(0), ConvertPlayerColor(0))
    call SetPlayerRacePreference(Player(0), RACE_PREF_HUMAN)
    call SetPlayerRaceSelectable(Player(0), true)
    call SetPlayerController(Player(0), MAP_CONTROL_USER)
    call SetPlayerTeam(Player(0), 0)
    call SetPlayerSlotAvailable(Player(0), MAP_CONTROL_USER)
    call InitGenericPlayerSlots()
endfunction
