// Whether the first Hero of a computer that plays a whole melee script learns its skills (#2139): AMAI's notes say that
// those of 1.29 to 1.32.8 learn none. Player(1) plays Scripts\human.ai from a melee start with 5000 gold and lumber. It
// is the game's own, or another one that the run imports in its place, as docs/games/warcraft-3/player-ai-amai.md does
// with AMAI's. The Hero gains one level every 5 s, from 1 to 10. A row names its level and the points it has not spent,
// 5 s after it came or gained the level. Which Hero a script begins with is chance, so the rows leave out the name. An
// AI started later in the same game trains no Hero in 1.29.2, so the other races are not asked here.
// Run with: python3 tools/oww.py parity ai-stock-heroes
// globals
//     unit sh_hero = null
//     integer sh_age = 0
// endglobals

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
        call SetUnitInvulnerable(sh_hero, true)
        return
    endif
    set sh_age = sh_age + 1
    if sh_age < 5 then
        return
    endif
    set sh_age = 0
    call Preload("PROBE level " + I2S(GetHeroLevel(sh_hero)) + ", points left " + I2S(GetHeroSkillPoints(sh_hero)))
    if GetHeroLevel(sh_hero) < 10 then
        call SetHeroLevel(sh_hero, GetHeroLevel(sh_hero) + 1, false)
        return
    endif
    call PauseTimer(GetExpiredTimer())
    call Preload("PROBE done S end")
    call PreloadGenEnd("ai-stock-heroes.txt")
endfunction

function Probe_Start takes nothing returns nothing
    call PreloadGenClear()
    call PreloadGenStart()
    call MeleeClearExcessUnits() // the creeps at Lost Temple's start locations, who otherwise raze the Altar
    call MeleeStartingUnitsHuman(Player(1), GetStartLocationLoc(GetPlayerStartLocation(Player(1))), false, false, false)
    call SetPlayerState(Player(1), PLAYER_STATE_RESOURCE_GOLD, 5000)
    call SetPlayerState(Player(1), PLAYER_STATE_RESOURCE_LUMBER, 5000)
    call SetPlayerMaxHeroesAllowed(3, Player(1))
    call StartMeleeAI(Player(1), "human.ai")
    call TimerStart(CreateTimer(), 1.0, true, function SH_Step)
endfunction
