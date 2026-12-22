// Whether the Hero of the game's own computer learns its skills (#2139): AMAI's notes say that those of 1.29 to 1.32.8
// learn none. Player(1) plays human.ai from a melee start with 5000 gold and lumber. A row names its first Hero's level
// and the points it has not spent, 5 s after it came and 5 s after the map set its level to 5. Which Hero human.ai
// begins with is chance, so the rows leave out the name. An AI started later in the same game trains no Hero in 1.29.2,
// so the other races are not asked here.
// Run with: python3 tools/oww.py parity ai-stock-heroes --stock "Maps/(2)PlunderIsle.w3m"
// globals
//     unit sh_hero = null
//     integer sh_age = 0
// endglobals

function SH_Tell takes nothing returns nothing
    call Preload("PROBE level " + I2S(GetHeroLevel(sh_hero)) + ", points left " + I2S(GetHeroSkillPoints(sh_hero)))
endfunction

function SH_First takes nothing returns unit
    local group g = CreateGroup()
    local unit u
    call GroupEnumUnitsOfPlayer(g, Player(1), null)
    loop
        set u = FirstOfGroup(g)
        exitwhen u == null or IsUnitType(u, UNIT_TYPE_HERO)
        call GroupRemoveUnit(g, u)
    endloop
    call DestroyGroup(g)
    return u
endfunction

// Every second.
function SH_Step takes nothing returns nothing
    if sh_hero == null then
        set sh_hero = SH_First()
        return
    endif
    set sh_age = sh_age + 1
    if sh_age == 5 then
        call SH_Tell()
        call SetHeroLevel(sh_hero, 5, false)
    elseif sh_age == 10 then
        call SH_Tell()
        call PauseTimer(GetExpiredTimer())
        call Preload("PROBE done S end")
        call PreloadGenEnd("ai-stock-heroes.txt")
    endif
endfunction

function Probe_Start takes nothing returns nothing
    call PreloadGenClear()
    call PreloadGenStart()
    call MeleeStartingUnitsHuman(Player(1), GetStartLocationLoc(GetPlayerStartLocation(Player(1))), false, false, false)
    call SetPlayerState(Player(1), PLAYER_STATE_RESOURCE_GOLD, 5000)
    call SetPlayerState(Player(1), PLAYER_STATE_RESOURCE_LUMBER, 5000)
    call SetPlayerMaxHeroesAllowed(3, Player(1))
    call StartMeleeAI(Player(1), "human.ai")
    call TimerStart(CreateTimer(), 1.0, true, function SH_Step)
endfunction
