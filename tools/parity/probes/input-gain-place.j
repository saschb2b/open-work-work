// SCENE for input-probe.py (#2139): where the "+N" of a bounty and the game's other world texts stand. Chat line sN makes
// one and puts up blue text tags in the same tick, of the bounty's size and velocity, whose place is known
// (docs/games/warcraft-3/multiboard-and-texttag.md#text-tag-layout): one south of the unit it rises from, one west of it,
// 0.12 of the camera's distance away.
//   s1  an Ogre Lord of the creeps dies in the middle of the screen, the camera 1650 away
//   s2  the same, the camera 2500 away
//   s3  it dies 500 west and 300 north of the middle, 1650 away
//   s4  a Peasant brings 10 gold home beside the middle, 1650 away; the tags are put up when the gold comes in
//   s5  as s1, the camera 500 away, as in every scene from here on but s10
//   s6  as s5, the camera looking straight down, so the ground's south is the screen's and height does not show
//   s7  a Footman misses a target that always evades; the tags are put up at his swing's damage point
//   s8  a Demon Hunter burns a Priest's mana; the tags are at the Priest
//   s9  no unit, one still tag of many short words in the middle: where 1.29.2 wraps it at this window's shape
//   s10 a Gryphon Rider of the creeps dies, the camera 1650 away: its text, at the height it flies
//   s11 a Blademaster strikes a Priest out of Wind Walk; the tags are at the Blademaster
//   s12 a Warden's Shadow Strike hits a Priest; the tags are at the Priest
//   s13 a Wisp on a tree brings lumber in; the tags are at the Wisp
// globals
//     real gp_x = 0.0
//     real gp_y = 0.0
//     real gp_away = 200.0
//     integer gp_wealth = 0
//     unit gp_man = null
//     unit gp_doer = null
//     unit gp_hit = null
// endglobals

function GP_Words takes nothing returns nothing
    local texttag t = CreateTextTag()
    call SetTextTagText(t, "a bc de fg hi jk lm no pq rs tu vw xy z ab cd ef gh ij kl mn op qr st uv wx yz", 0.024)
    call SetTextTagPos(t, gp_x, gp_y, 0.0)
    call SetTextTagColor(t, 0, 0, 255, 255)
    call SetTextTagVisibility(t, true)
    set t = null
endfunction

function GP_Tag takes real x, real y returns nothing
    local texttag t = CreateTextTag()
    call SetTextTagText(t, "+77", 0.024)
    call SetTextTagPos(t, x, y, 0.0)
    call SetTextTagColor(t, 0, 0, 255, 255)
    call SetTextTagVelocity(t, 0.0, 0.03)
    call SetTextTagPermanent(t, false)
    call SetTextTagLifespan(t, 3.0)
    call SetTextTagFadepoint(t, 2.0)
    call SetTextTagVisibility(t, true)
    set t = null
endfunction

function GP_Tags takes unit u returns nothing
    call GP_Tag(GetUnitX(u), GetUnitY(u) - gp_away)
    call GP_Tag(GetUnitX(u) - gp_away, GetUnitY(u))
    call IP_Row(GetUnitName(u) + " at " + I2S(R2I(GetUnitX(u) - gp_x)) + " " + I2S(R2I(GetUnitY(u) - gp_y)))
endfunction

function GP_Look takes nothing returns nothing
    local integer wealth = GetPlayerState(Player(0), PLAYER_STATE_RESOURCE_GOLD) + GetPlayerState(Player(0), PLAYER_STATE_RESOURCE_LUMBER)
    if wealth != gp_wealth then
        call IP_Row("gain " + I2S(wealth - gp_wealth))
        set gp_wealth = wealth
        if gp_man != null then
            call GP_Tags(gp_man)
            set gp_man = null
        endif
    endif
endfunction

function GP_Kill takes integer kind, real x, real y returns nothing
    local unit u = CreateUnit(Player(PLAYER_NEUTRAL_AGGRESSIVE), kind, x, y, 180.0)
    local unit foot = CreateUnit(Player(0), 'hfoo', x - 200.0, y, 0.0)
    call PauseUnit(u, true)
    call GP_Tags(u)
    call UnitDamageTarget(foot, u, 5000.0, true, false, ATTACK_TYPE_CHAOS, DAMAGE_TYPE_UNIVERSAL, WEAPON_TYPE_WHOKNOWS)
    call RemoveUnit(foot)
    set u = null
    set foot = null
endfunction

function GP_Trip takes nothing returns nothing
    local unit mine = CreateUnit(Player(PLAYER_NEUTRAL_PASSIVE), 'ngol', gp_x + 500.0, gp_y, 270.0)
    call SetResourceAmount(mine, 5000)
    call CreateUnit(Player(0), 'htow', gp_x - 400.0, gp_y, 270.0)
    set gp_man = CreateUnit(Player(0), 'hpea', gp_x + 200.0, gp_y, 0.0)
    call IssueTargetOrder(gp_man, "harvest", mine)
    set mine = null
endfunction

function GP_Swing takes nothing returns nothing
    call DestroyTimer(GetExpiredTimer())
    call GP_Tags(gp_doer)
endfunction

// The Footman's damage point is 0.5 s after his swing begins.
function GP_Attacked takes nothing returns nothing
    if GetAttacker() == gp_doer and GetUnitAbilityLevel(GetTriggerUnit(), 'ACes') > 0 then
        call TimerStart(CreateTimer(), 0.5, false, function GP_Swing)
        call DisableTrigger(GetTriggeringTrigger())
    endif
endfunction

// The target is not paused, because a paused unit never evades.
function GP_Miss takes nothing returns nothing
    local unit u = CreateUnit(Player(PLAYER_NEUTRAL_AGGRESSIVE), 'nogl', gp_x + 110.0, gp_y, 180.0)
    call UnitAddAbility(u, 'ACes')
    set gp_doer = CreateUnit(Player(0), 'hfoo', gp_x, gp_y, 0.0)
    call IssueTargetOrder(gp_doer, "attack", u)
    set u = null
endfunction

// The first damage the Priest takes puts the tags up, at the unit the text belongs to.
function GP_Damaged takes nothing returns nothing
    if gp_hit != null then
        call GP_Tags(gp_hit)
        set gp_hit = null
    endif
endfunction

// A paused Priest of the creeps and, to its east, a hero who knows `skill`.
function GP_Duel takes real x, integer kind, integer skill returns nothing
    local trigger t = CreateTrigger()
    set gp_hit = CreateUnit(Player(PLAYER_NEUTRAL_AGGRESSIVE), 'hmpr', x, gp_y, 180.0)
    call PauseUnit(gp_hit, true)
    call SetUnitState(gp_hit, UNIT_STATE_MANA, 150.0)
    call TriggerRegisterUnitEvent(t, gp_hit, EVENT_UNIT_DAMAGED)
    call TriggerAddAction(t, function GP_Damaged)
    set gp_doer = CreateUnit(Player(0), kind, x + 200.0, gp_y, 180.0)
    call SelectHeroSkill(gp_doer, skill)
    set t = null
endfunction

function GP_Walk takes nothing returns nothing
    local unit u
    call GP_Duel(gp_x - 100.0, 'Obla', 'AOwk')
    set u = gp_hit
    set gp_hit = gp_doer
    call IssueImmediateOrder(gp_doer, "windwalk")
    call TriggerSleepAction(1.5)
    call IssueTargetOrder(gp_doer, "attack", u)
    set u = null
endfunction

function GP_Wisp takes nothing returns nothing
    local destructable tree = CreateDestructable('LTlt', gp_x, gp_y, 0.0, 1.0, 0)
    set gp_man = CreateUnit(Player(0), 'ewsp', gp_x + 150.0, gp_y, 180.0)
    call IssueTargetDestructableOrder(gp_man, "harvest", tree)
    set tree = null
endfunction

function Scene_Stage takes nothing returns nothing
    local integer n = ip_stage
    local real distance = 1650.0
    call IP_Clean()
    if n == 2 then
        set distance = 2500.0
    elseif n > 4 and n != 10 then
        set distance = 500.0
    endif
    set gp_away = 0.12 * distance
    call SetCameraPosition(gp_x, gp_y)
    call SetCameraField(CAMERA_FIELD_TARGET_DISTANCE, distance, 0.0)
    if n == 6 then
        call SetCameraField(CAMERA_FIELD_ANGLE_OF_ATTACK, 270.0, 0.0)
    else
        call SetCameraField(CAMERA_FIELD_ANGLE_OF_ATTACK, 304.0, 0.0)
    endif
    call TriggerSleepAction(1.0)
    if n == 3 then
        call GP_Kill('nogl', gp_x - 500.0, gp_y + 300.0)
    elseif n == 4 then
        call GP_Trip()
    elseif n == 7 then
        call GP_Miss()
    elseif n == 8 then
        call GP_Duel(gp_x, 'Edem', 'AEmb')
        call IssueTargetOrder(gp_doer, "manaburn", gp_hit)
    elseif n == 9 then
        call GP_Words()
    elseif n == 10 then
        call GP_Kill('hgry', gp_x, gp_y)
    elseif n == 11 then
        call GP_Walk()
    elseif n == 12 then
        call GP_Duel(gp_x, 'Ewar', 'AEsh')
        call IssueTargetOrder(gp_doer, "shadowstrike", gp_hit)
    elseif n == 13 then
        call GP_Wisp()
    else
        call GP_Kill('nogl', gp_x, gp_y)
    endif
endfunction

function Probe_Start takes nothing returns nothing
    local trigger t = CreateTrigger()
    call IP_Clean()
    set gp_x = GetStartLocationX(0)
    set gp_y = GetStartLocationY(0)
    set gp_wealth = GetPlayerState(Player(0), PLAYER_STATE_RESOURCE_GOLD) + GetPlayerState(Player(0), PLAYER_STATE_RESOURCE_LUMBER)
    call SetPlayerState(Player(PLAYER_NEUTRAL_AGGRESSIVE), PLAYER_STATE_GIVES_BOUNTY, 1)
    call SetTimeOfDay(12.0)
    call SuspendTimeOfDay(true)
    call FogEnable(false)
    call FogMaskEnable(false)
    call SetCameraPosition(gp_x, gp_y)
    call TriggerRegisterPlayerUnitEvent(t, Player(PLAYER_NEUTRAL_AGGRESSIVE), EVENT_PLAYER_UNIT_ATTACKED, null)
    call TriggerAddAction(t, function GP_Attacked)
    call TimerStart(CreateTimer(), 0.05, true, function GP_Look)
    call IP_Begin(120.0)
endfunction
