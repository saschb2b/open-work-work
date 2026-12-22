//===========================================================================
// PROBE: Destroyer Form's orders and the ones of the Destroyer's orb (#3323). One case after the other, 5 s each, on a
// fresh, invulnerable unit of its player: an order at 0.5 s and mostly a second one at 1.0 s. Rows, with t in ticks of 0.05 s:
//   NAME t=T said FIRST|SECOND true|false       what the order native answered
//   NAME t=T order|point|target ORDER           an issued-order event of the unit, named by its id
//   NAME t=T channel|cast|effect|finish|endcast ABILITY
//   NAME t=T TYPE ord=ID mana=M life=L gold=G lumber=W food=F   whenever one of these changes
//   NAME t=T height H                           the flying height, whenever it enters another step of 60
// Player 0 has Destroyer Form researched and 5000 gold and lumber, Player 1 the research and 10 gold, Player 2 the gold.
// "shot" orders the orb at a paused Neutral Hostile Footman 300 away, "quill" is a Footman given Quill Spray (ANak, of
// the orb's code), "raven" a Druid of the Talon taking off, whose autocast has an on order too.
// `python3 tools/oww.py parity tools/parity/probes/destroyer-form-orders.j --record` splices it into (4)LostTemple.w3m.
//
// globals
//     string array df_name
//     integer array df_owner
//     integer array df_type
//     string array df_first
//     string array df_second
//     integer df_n = 0
//     integer df_at = -1
//     integer df_tick = 0
//     integer df_height = 0
//     unit df_unit = null
//     unit df_foe = null
//     string df_last = ""
// endglobals
//===========================================================================
function DF_Log takes string s returns nothing
    call Preload("PROBE " + df_name[df_at] + " t=" + I2S(df_tick) + " " + s)
endfunction

function DF_Add takes string name, integer owner, integer ut, string first, string second returns nothing
    set df_name[df_n] = name
    set df_owner[df_n] = owner
    set df_type[df_n] = ut
    set df_first[df_n] = first
    set df_second[df_n] = second
    set df_n = df_n + 1
endfunction

function DF_Order takes nothing returns nothing
    local eventid e = GetTriggerEventId()
    local string k = "order "
    if e == EVENT_PLAYER_UNIT_ISSUED_POINT_ORDER then
        set k = "point "
    elseif e == EVENT_PLAYER_UNIT_ISSUED_TARGET_ORDER then
        set k = "target "
    endif
    if df_at >= 0 and df_at < df_n then
        call DF_Log(k + I2S(GetIssuedOrderId()) + " " + OrderId2String(GetIssuedOrderId()) + " cur=" + I2S(GetUnitCurrentOrder(GetTriggerUnit())))
    endif
    set e = null
endfunction

function DF_Spell takes nothing returns nothing
    local eventid e = GetTriggerEventId()
    local string k = "endcast "
    if e == EVENT_PLAYER_UNIT_SPELL_CHANNEL then
        set k = "channel "
    elseif e == EVENT_PLAYER_UNIT_SPELL_CAST then
        set k = "cast "
    elseif e == EVENT_PLAYER_UNIT_SPELL_EFFECT then
        set k = "effect "
    elseif e == EVENT_PLAYER_UNIT_SPELL_FINISH then
        set k = "finish "
    endif
    if df_at >= 0 and df_at < df_n then
        call DF_Log(k + GetObjectName(GetSpellAbilityId()) + " " + GetObjectName(GetUnitTypeId(GetTriggerUnit())) + " cur=" + I2S(GetUnitCurrentOrder(GetTriggerUnit())))
    endif
    set e = null
endfunction

function DF_Give takes string when, string order returns nothing
    local boolean b
    if order == "" then
        return
    endif
    if order == "kill" then
        call KillUnit(df_unit)
        return
    endif
    if order == "move" then
        set b = IssuePointOrder(df_unit, order, GetUnitX(df_unit) + 600.0, GetUnitY(df_unit))
    elseif df_foe != null then
        set b = IssueTargetOrder(df_unit, order, df_foe)
    else
        set b = IssueImmediateOrder(df_unit, order)
    endif
    if b then
        call DF_Log("said " + when + " true")
    else
        call DF_Log("said " + when + " false")
    endif
endfunction

function DF_Purse takes integer p returns nothing
    call SetPlayerState(Player(p), PLAYER_STATE_RESOURCE_GOLD, 5000)
    call SetPlayerState(Player(p), PLAYER_STATE_RESOURCE_LUMBER, 5000)
    call SetPlayerState(Player(p), PLAYER_STATE_RESOURCE_FOOD_CAP, 100)
endfunction

function DF_Next takes nothing returns nothing
    if df_unit != null then
        call RemoveUnit(df_unit)
    endif
    set df_at = df_at + 1
    set df_tick = 0
    set df_last = ""
    set df_height = 0
    if df_at >= df_n then
        call Preload("PROBE done S end")
        call PreloadGenEnd("destroyer-form-orders.txt")
        call PauseTimer(GetExpiredTimer())
        return
    endif
    call DF_Purse(0)
    call DF_Purse(1)
    call DF_Purse(2)
    call SetPlayerState(Player(1), PLAYER_STATE_RESOURCE_GOLD, 10)
    set df_unit = CreateUnit(Player(df_owner[df_at]), df_type[df_at], -1000.0, 0.0, 0.0)
    call SetUnitAcquireRange(df_unit, 0.0)
    call SetUnitInvulnerable(df_unit, true)
    if df_foe != null then
        call RemoveUnit(df_foe)
        set df_foe = null
    endif
    if df_name[df_at] == "shot" then
        call SetUnitState(df_unit, UNIT_STATE_MANA, 200.0)
        set df_foe = CreateUnit(Player(PLAYER_NEUTRAL_AGGRESSIVE), 'hfoo', -700.0, 0.0, 180.0)
        call PauseUnit(df_foe, true)
    elseif df_name[df_at] == "quill" then
        call UnitAddAbility(df_unit, 'ANak')
    endif
endfunction

function DF_Tick takes nothing returns nothing
    local string s
    local player p
    set df_tick = df_tick + 1
    if df_tick > 100 or df_at < 0 then
        call DF_Next()
        if df_at >= df_n then
            return
        endif
    endif
    if df_tick == 10 then
        call DF_Give("first", df_first[df_at])
    elseif df_tick == 20 then
        call DF_Give("second", df_second[df_at])
    endif
    set p = GetOwningPlayer(df_unit)
    set s = GetObjectName(GetUnitTypeId(df_unit)) + " ord=" + I2S(GetUnitCurrentOrder(df_unit))
    set s = s + " mana=" + I2S(R2I(GetUnitState(df_unit, UNIT_STATE_MANA) / 10.0) * 10)
    set s = s + " life=" + I2S(R2I(GetUnitState(df_unit, UNIT_STATE_LIFE)))
    set s = s + " gold=" + I2S(GetPlayerState(p, PLAYER_STATE_RESOURCE_GOLD))
    set s = s + " lumber=" + I2S(GetPlayerState(p, PLAYER_STATE_RESOURCE_LUMBER))
    set s = s + " food=" + I2S(GetPlayerState(p, PLAYER_STATE_RESOURCE_FOOD_USED))
    if s != df_last then
        set df_last = s
        call DF_Log(s)
    endif
    if R2I(GetUnitFlyHeight(df_unit) / 60.0) != df_height then
        set df_height = R2I(GetUnitFlyHeight(df_unit) / 60.0)
        call DF_Log("height " + I2S(df_height * 60))
    endif
    set p = null
endfunction

function Probe_Start takes nothing returns nothing
    local trigger t = CreateTrigger()
    local trigger e = CreateTrigger()
    local integer i = 0
    call PreloadGenClear()
    call PreloadGenStart()
    call SetFloatGameState(GAME_STATE_TIME_OF_DAY, 12.0)
    call SetTimeOfDayScale(0.0)
    call SetPlayerTechResearched(Player(0), 'Rusp', 1)
    call SetPlayerTechResearched(Player(1), 'Rusp', 1)
    call SetPlayerTechResearched(Player(0), 'Redt', 2)
    loop
        exitwhen i > 2
        call TriggerRegisterPlayerUnitEvent(t, Player(i), EVENT_PLAYER_UNIT_ISSUED_ORDER, null)
        call TriggerRegisterPlayerUnitEvent(t, Player(i), EVENT_PLAYER_UNIT_ISSUED_POINT_ORDER, null)
        call TriggerRegisterPlayerUnitEvent(t, Player(i), EVENT_PLAYER_UNIT_ISSUED_TARGET_ORDER, null)
        call TriggerRegisterPlayerUnitEvent(e, Player(i), EVENT_PLAYER_UNIT_SPELL_CHANNEL, null)
        call TriggerRegisterPlayerUnitEvent(e, Player(i), EVENT_PLAYER_UNIT_SPELL_CAST, null)
        call TriggerRegisterPlayerUnitEvent(e, Player(i), EVENT_PLAYER_UNIT_SPELL_EFFECT, null)
        call TriggerRegisterPlayerUnitEvent(e, Player(i), EVENT_PLAYER_UNIT_SPELL_FINISH, null)
        call TriggerRegisterPlayerUnitEvent(e, Player(i), EVENT_PLAYER_UNIT_SPELL_ENDCAST, null)
        set i = i + 1
    endloop
    call TriggerAddAction(t, function DF_Order)
    call TriggerAddAction(e, function DF_Spell)
    call DF_Add("form", 0, 'uobs', "avengerform", "")
    call DF_Add("stop", 0, 'uobs', "avengerform", "stop")
    call DF_Add("move", 0, 'uobs', "avengerform", "move")
    call DF_Add("again", 0, 'uobs', "avengerform", "avengerform")
    call DF_Add("dies", 0, 'uobs', "avengerform", "kill")
    call DF_Add("walks", 0, 'uobs', "move", "avengerform")
    call DF_Add("back", 0, 'ubsp', "unavengerform", "avengerform")
    call DF_Add("sphinx", 0, 'uobs', "sphinxform", "unavengerform")
    call DF_Add("poor", 1, 'uobs', "avengerform", "")
    call DF_Add("unlearned", 2, 'uobs', "avengerform", "")
    call DF_Add("orb", 0, 'ubsp', "unflamingattack", "flamingattack")
    call DF_Add("orbtwice", 0, 'ubsp', "flamingattack", "unflamingattack")
    call DF_Add("shot", 0, 'ubsp', "flamingattacktarg", "")
    call DF_Add("quill", 0, 'hfoo', "flamingattack", "unflamingattack")
    call DF_Add("raven", 0, 'edot', "ravenform", "")
    call TimerStart(CreateTimer(), 0.05, true, function DF_Tick)
endfunction
