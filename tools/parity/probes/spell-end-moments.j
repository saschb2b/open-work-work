// PROBE (issue #3293): when the spell events of a spell without a target fall, and what ends it. Each case is a fresh unit,
// ordered 0.5 s after it was made and given a second order 2.4 s later (0.3 s with Sem_Early), some a third 1.5 s after
// that. A line per event has its time from the first order in seconds and the order the unit reads as its current one: the issued orders, channel, cast, effect, finish, endcast and
// the unit's death. After each order call come what it returned and the state. A 0.05 s clock logs the state when it
// changes: the unit's type, `flare` with Mana Flare's buff (Bmfl), `spin` with Bladestorm's (BOww), and its place in
// steps of 50 from where it was made.
// Run: tools/oww.py parity spell-end-moments --ensure --timeout 300
//
// globals
//     integer sem_n = 0
//     integer sem_case = -1
//     integer array sem_type
//     integer array sem_code
//     string array sem_order
//     string array sem_then
//     real array sem_long
//     real array sem_at
//     string array sem_third
//     unit sem_u = null
//     item sem_it = null
//     timer sem_wait = null
//     timer sem_act = null
//     timer sem_poll = null
//     timer sem_clock = null
//     string sem_state = ""
//     real sem_x = 0.0
//     real sem_y = 0.0
// endglobals

function Sem_Add takes integer id, integer spell, string first, string second, real secs returns nothing
    set sem_type[sem_n] = id
    set sem_code[sem_n] = spell
    set sem_order[sem_n] = first
    set sem_then[sem_n] = second
    set sem_long[sem_n] = secs
    set sem_at[sem_n] = 2.4
    set sem_third[sem_n] = ""
    set sem_n = sem_n + 1
endfunction

function Sem_Early takes real secs returns nothing
    set sem_at[sem_n - 1] = secs
endfunction

function Sem_Third takes string s returns nothing
    set sem_third[sem_n - 1] = s
endfunction

function Sem_Log takes string s returns nothing
    call Preload("PROBE t=" + R2SW(TimerGetElapsed(sem_clock), 1, 2) + " " + s + " now " + I2S(GetUnitCurrentOrder(sem_u)))
endfunction

function Sem_Event takes nothing returns nothing
    local eventid e = GetTriggerEventId()
    local string s = "order "
    if sem_u != null and GetTriggerUnit() == sem_u then
        if e == EVENT_PLAYER_UNIT_SPELL_CHANNEL then
            set s = "channel"
        elseif e == EVENT_PLAYER_UNIT_SPELL_CAST then
            set s = "cast"
        elseif e == EVENT_PLAYER_UNIT_SPELL_EFFECT then
            set s = "effect"
        elseif e == EVENT_PLAYER_UNIT_SPELL_FINISH then
            set s = "finish"
        elseif e == EVENT_PLAYER_UNIT_SPELL_ENDCAST then
            set s = "endcast"
        elseif e == EVENT_PLAYER_UNIT_DEATH then
            set s = "death"
        else
            set s = s + I2S(GetIssuedOrderId())
        endif
        call Sem_Log(s)
    endif
    set e = null
endfunction

function Sem_Now takes nothing returns string
    local integer id = GetUnitTypeId(sem_u)
    local string s = "same"
    if id != sem_type[sem_case] then
        set s = "other"
    endif
    if GetUnitAbilityLevel(sem_u, 'Bmfl') > 0 then
        set s = s + " flare"
    endif
    if GetUnitAbilityLevel(sem_u, 'BOww') > 0 then
        set s = s + " spin"
    endif
    return s + " " + I2S(R2I((GetUnitX(sem_u) - sem_x) / 50.0)) + " order " + I2S(GetUnitCurrentOrder(sem_u))
endfunction

function Sem_Poll takes nothing returns nothing
    local string s = Sem_Now()
    if s != sem_state then
        set sem_state = s
        call Sem_Log("state " + s)
    endif
endfunction

function Sem_Told takes boolean ok returns nothing
    if ok then
        call Sem_Log("taken")
    else
        call Sem_Log("refused")
    endif
    call Sem_Poll()
endfunction

function Sem_Give takes string s returns nothing
    if s == "kill" then
        call KillUnit(sem_u)
    elseif s == "move" then
        call Sem_Told(IssuePointOrder(sem_u, "move", sem_x + 600.0, sem_y))
    elseif s != "" then
        call Sem_Told(IssueImmediateOrder(sem_u, s))
    endif
endfunction

function Sem_Last takes nothing returns nothing
    call Sem_Give(sem_third[sem_case])
endfunction

function Sem_Then takes nothing returns nothing
    call Sem_Give(sem_then[sem_case])
    if sem_third[sem_case] != "" then
        call TimerStart(sem_act, 1.5, false, function Sem_Last)
    endif
endfunction

function Sem_Go takes nothing returns nothing
    call TimerStart(sem_clock, 100.0, false, null)
    set sem_state = Sem_Now()
    call TimerStart(sem_poll, 0.05, true, function Sem_Poll)
    if sem_type[sem_case] == 'Hpal' then
        call Sem_Told(UnitUseItem(sem_u, sem_it))
    else
        call Sem_Told(IssueImmediateOrder(sem_u, sem_order[sem_case]))
    endif
    call TimerStart(sem_act, sem_at[sem_case], false, function Sem_Then)
endfunction

function Sem_RemoveOne takes nothing returns nothing
    call RemoveUnit(GetEnumUnit())
endfunction

function Sem_Clear takes nothing returns nothing
    local group g = CreateGroup()
    set sem_u = null
    call GroupEnumUnitsInRect(g, GetWorldBounds(), null)
    call ForGroup(g, function Sem_RemoveOne)
    call DestroyGroup(g)
    set g = null
endfunction

function Sem_Next takes nothing returns nothing
    call PauseTimer(sem_act)
    call PauseTimer(sem_poll)
    call Sem_Clear()
    set sem_case = sem_case + 1
    if sem_case >= sem_n then
        call Preload("PROBE done S end")
        call PreloadGenEnd("spellendmoments.txt")
        return
    endif
    call Preload("PROBE case " + I2S(sem_case) + " " + sem_order[sem_case] + " " + sem_then[sem_case])
    set sem_u = CreateUnit(Player(0), sem_type[sem_case], sem_x, sem_y, 270.0)
    if sem_type[sem_case] == 'Hpal' then
        set sem_it = UnitAddItemById(sem_u, sem_code[sem_case])
    elseif IsUnitType(sem_u, UNIT_TYPE_HERO) and sem_code[sem_case] != 'ANav' then
        call SetHeroLevel(sem_u, 10, false)
        call SelectHeroSkill(sem_u, sem_code[sem_case])
    elseif sem_code[sem_case] == 'ANav' then
        call UnitAddAbility(sem_u, 'ANav')
    endif
    call SetUnitState(sem_u, UNIT_STATE_MANA, 2000.0)
    call TimerStart(sem_act, 0.5, false, function Sem_Go)
    call TimerStart(sem_wait, sem_long[sem_case], false, function Sem_Next)
endfunction

function Sem_On takes playerunitevent e returns nothing
    local trigger t = CreateTrigger()
    call TriggerRegisterPlayerUnitEvent(t, Player(0), e, null)
    call TriggerAddAction(t, function Sem_Event)
    set t = null
endfunction

function Sem_Cases takes nothing returns nothing
    call Sem_Add('Obla', 'AOww', "whirlwind", "move", 5.0)
    call Sem_Add('Obla', 'AOmi', "mirrorimage", "", 5.0)
    call Sem_Add('hsor', 'ANav', "avatar", "", 4.0)
    call Sem_Add('Hmkg', 'ANav', "avatar", "", 4.0)
    call Sem_Add('Hmkg', 'AHav', "avatar", "", 4.0)
    call Sem_Add('edot', 'Arav', "ravenform", "unravenform", 6.0)
    call Sem_Add('edtm', 'Arav', "unravenform", "ravenform", 6.0)
    call Sem_Add('ugar', 'Astn', "stoneform", "unstoneform", 6.0)
    call Sem_Add('ucry', 'Abur', "burrow", "unburrow", 6.0)
    call Sem_Add('edoc', 'Abrf', "bearform", "unbearform", 6.0)
    call Sem_Add('efdr', 'Amfl', "manaflareon", "stop", 5.0)
    call Sem_Add('efdr', 'Amfl', "manaflareon", "manaflareoff", 5.0)
    call Sem_Add('efdr', 'Amfl', "manaflareon", "manaflareon", 5.0)
    call Sem_Add('efdr', 'Amfl', "manaflareon", "move", 5.0)
    call Sem_Add('efdr', 'Amfl', "manaflareon", "holdposition", 5.0)
    call Sem_Add('efdr', 'Amfl', "manaflareon", "phaseshiftinstant", 5.0)
    call Sem_Add('efdr', 'Amfl', "manaflareon", "kill", 5.0)
    call Sem_Add('efdr', 'Amfl', "manaflareon", "", 33.0)
    call Sem_Add('Hpal', 'pams', "pams", "", 3.0)
    call Sem_Add('ucry', 'Abur', "unburrow", "", 2.0)
    call Sem_Add('ucrm', 'Abur', "burrow", "unburrow", 6.0)
    call Sem_Add('edot', 'Arav', "unravenform", "", 2.0)
    call Sem_Add('ugar', 'Astn', "unstoneform", "", 2.0)
    call Sem_Add('edoc', 'Abrf', "unbearform", "", 2.0)
    call Sem_Add('Ntin', 'ANrg', "unrobogoblin", "", 2.0)
    call Sem_Add('ospw', 'Acpf', "uncorporealform", "corporealform", 5.0)
    call Sem_Add('edot', 'Arav', "ravenform", "move", 4.0)
    call Sem_Early(0.3)
    call Sem_Add('edot', 'Arav', "ravenform", "stop", 3.0)
    call Sem_Early(0.3)
    call Sem_Add('ugrm', 'Astn', "unstoneform", "move", 4.0)
    call Sem_Early(0.3)
    call Sem_Add('efdr', 'Amfl', "manaflareon", "stop", 33.0)
    call Sem_Third("move")
    call Sem_Add('efdr', 'Amfl', "manaflareon", "stop", 6.0)
    call Sem_Third("manaflareoff")
    call Sem_Add('efdr', 'Amfl', "manaflareon", "stop", 6.0)
    call Sem_Third("manaflareon")
    call Sem_Add('efdr', 'Amfl', "manaflareon", "stop", 6.0)
    call Sem_Third("kill")
    call Sem_Add('efdr', 'Amfl', "manaflareoff", "", 2.0)
endfunction

function Probe_Start takes nothing returns nothing
    call PreloadGenClear()
    call PreloadGenStart()
    call FogEnable(false)
    call FogMaskEnable(false)
    set sem_wait = CreateTimer()
    set sem_act = CreateTimer()
    set sem_poll = CreateTimer()
    set sem_clock = CreateTimer()
    set sem_x = I2R(R2I(GetStartLocationX(0) / 128.0)) * 128.0
    set sem_y = I2R(R2I(GetStartLocationY(0) / 128.0)) * 128.0
    call SetPlayerTechResearched(Player(0), 'Redc', 2)
    call SetPlayerTechResearched(Player(0), 'Redt', 2)
    call SetPlayerTechResearched(Player(0), 'Rusf', 1)
    call SetPlayerTechResearched(Player(0), 'Rubu', 1)
    call SetPlayerTechResearched(Player(0), 'Rnsb', 1)
    call Sem_Cases()
    call Sem_On(EVENT_PLAYER_UNIT_ISSUED_ORDER)
    call Sem_On(EVENT_PLAYER_UNIT_ISSUED_POINT_ORDER)
    call Sem_On(EVENT_PLAYER_UNIT_SPELL_CHANNEL)
    call Sem_On(EVENT_PLAYER_UNIT_SPELL_CAST)
    call Sem_On(EVENT_PLAYER_UNIT_SPELL_EFFECT)
    call Sem_On(EVENT_PLAYER_UNIT_SPELL_FINISH)
    call Sem_On(EVENT_PLAYER_UNIT_SPELL_ENDCAST)
    call Sem_On(EVENT_PLAYER_UNIT_DEATH)
    call Sem_Next()
endfunction
