// globals
// endglobals
function TS takes string tag returns nothing
    call Preload("PROBE "+tag+" "+I2S(GetTournamentScore(Player(0)))+" "+I2S(GetTournamentScore(Player(1))))
endfunction
function TS_End takes nothing returns nothing
    call TS("freed")
    call Preload("PROBE done S end")
    call PreloadGenEnd("ts-score.txt")
endfunction
function Probe_Start takes nothing returns nothing
    local player p = Player(0)
    local player q = Player(1)
    local unit u
    local unit b
    local unit h
    call PreloadGenClear()
    call PreloadGenStart()
    call TS("base")
    set u = CreateUnit(p,'hrif',0,0,0)
    call TS("rifle")
    call ShowUnit(u,false)
    call TS("hidden")
    set b = CreateUnit(p,'htow',512,0,0)
    call TS("hall")
    set h = CreateUnit(p,'Hamg',0,512,0)
    call TS("mage")
    call SetHeroXP(h,537,false)
    call TS("xp")
    call SetPlayerState(p,PLAYER_STATE_RESOURCE_GOLD,1200)
    call SetPlayerState(p,PLAYER_STATE_RESOURCE_LUMBER,250)
    call TS("bank")
    call SetUnitOwner(h,q,true)
    call TS("giveHero")
    call SetUnitOwner(b,q,true)
    call TS("giveHall")
    call KillUnit(h)
    call TS("deadHero")
    call KillUnit(b)
    call TS("deadHall")
    call RemoveUnit(u)
    call TS("pending")
    call TimerStart(CreateTimer(),1.0,false,function TS_End)
endfunction
