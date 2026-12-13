//===========================================================================
// PROBE (issue #762): what IsVisibleToPlayer, IsFoggedToPlayer and IsMaskedToPlayer answer in 1.29.2 at a far
// never-seen point F (2000, 2000), the footman's own point U (0, 0) and a point O 1000 past the world bounds, as
// the script turns fog and the black mask off and on and a fog modifier explores F. Each row is "PR step point=vfm",
// 1 for true. Pack it into Maps\(4)LostTemple.w3m; result fog-state-natives.txt.
// docs/games/warcraft-3/fog-and-cinematics.md#asking-the-fog-from-jass has the commands.
//===========================================================================
globals
    player p = null
    real fx = 0.0
    real fy = 0.0
    real ox = 0.0
    real oy = 0.0
    fogmodifier fm = null
    integer step = 0
endglobals

function B2S takes boolean b returns string
    if b then
        return "1"
    endif
    return "0"
endfunction

function At takes real x, real y returns string
    local location l = Location(x, y)
    local string s = B2S(IsVisibleToPlayer(x, y, p)) + B2S(IsFoggedToPlayer(x, y, p)) + B2S(IsMaskedToPlayer(x, y, p))
    set s = s + "/" + B2S(IsLocationVisibleToPlayer(l, p)) + B2S(IsLocationFoggedToPlayer(l, p)) + B2S(IsLocationMaskedToPlayer(l, p))
    call RemoveLocation(l)
    return s
endfunction

function Row takes string tag returns nothing
    call Preload("PR " + tag + " F=" + At(fx, fy) + " U=" + At(0.0, 0.0) + " O=" + At(ox, oy))
endfunction

function Step takes nothing returns nothing
    set step = step + 1
    if step == 1 then
        call Row("start")
        call FogMaskEnable(false)
    elseif step == 2 then
        call Row("mask-off")
        call FogMaskEnable(true)
        call FogEnable(false)
    elseif step == 3 then
        call Row("fog-off")
        call FogMaskEnable(false)
    elseif step == 4 then
        call Row("both-off")
        call FogEnable(true)
        call FogMaskEnable(true)
    elseif step == 5 then
        call Row("both-on")
        set fm = CreateFogModifierRadius(p, FOG_OF_WAR_VISIBLE, fx, fy, 600.0, true, false)
        call FogModifierStart(fm)
    elseif step == 6 then
        call Row("modifier")
        call FogModifierStop(fm)
        call DestroyFogModifier(fm)
    elseif step == 7 then
        call Row("explored")
        call FogMaskEnable(false)
    elseif step == 8 then
        call Row("explored-mask-off")
        call FogMaskEnable(true)
        call FogEnable(false)
    elseif step == 9 then
        call Row("explored-fog-off")
        call FogEnable(true)
        call Preload("PR world maxx=" + R2S(GetRectMaxX(GetWorldBounds())) + " maxy=" + R2S(GetRectMaxY(GetWorldBounds())))
        call PreloadGenEnd("fog-state-natives.txt")
    endif
endfunction

function main takes nothing returns nothing
    call InitBlizzard()
    call PreloadGenClear()
    call PreloadGenStart()
    set p = Player(0)
    set fx = 2000.0
    set fy = 2000.0
    set ox = GetRectMaxX(GetWorldBounds()) + 1000.0
    set oy = GetRectMaxY(GetWorldBounds()) + 1000.0
    call CreateUnit(p, 'hfoo', 0.0, 0.0, 270.0)
    call TimerStart(CreateTimer(), 0.5, true, function Step)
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
