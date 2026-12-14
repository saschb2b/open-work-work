// Sounds the game plays by itself, heard: a hero's death (own and an ally's), a gold mine running low and collapsing under
// peasants, upgrade and research completion, the upkeep level changing, a full inventory, a hero's level up, and
// Blizzard.j's quest messages (each plays its own label). Record the run's audio (tools/oww.py retail --audio,
// SDL_AUDIODRIVER=disk natively) and cut it by the EV rows' times; the neutral units are removed first so no creep
// loop holds a mixer channel (#1925).
// globals
//     timer snd_clock = null
//     timer snd_poll = null
//     real array ev_at
//     integer array ev_id
//     integer ev_n = 0
//     integer ev_done = 0
//     real snd_t = 3.0
//     real snd_cx = 0.0
//     real snd_cy = 0.0
//     unit snd_hero = null
//     unit snd_ally = null
//     unit snd_hall = null
//     unit snd_mine = null
//     unit snd_rax = null
//     item snd_item = null
// endglobals

function Snd_T takes nothing returns string
    return R2SW(TimerGetElapsed(snd_clock), 1, 2)
endfunction

function Snd_Log takes string s returns nothing
    call Preload("PROBE t=" + Snd_T() + " " + s)
endfunction

function Snd_Sched takes real at, integer id returns nothing
    set ev_at[ev_n] = at
    set ev_id[ev_n] = id
    set ev_n = ev_n + 1
endfunction

function Snd_Hint takes nothing returns sound
    return CreateSound("Sound\\Interface\\Hint.wav", false, false, false, 10, 10, "")
endfunction

function Snd_Hint3D takes real dx, real dy returns sound
    local sound s = CreateSound("Sound\\Interface\\Hint.wav", false, true, false, 10, 10, "")
    call SetSoundDistances(s, 600.0, 10000.0)
    call SetSoundDistanceCutoff(s, 10000.0)
    call SetSoundPosition(s, snd_cx + dx, snd_cy + dy, 0.0)
    return s
endfunction

function Snd_Add takes integer id, real gap returns nothing
    call Snd_Sched(snd_t, id)
    set snd_t = snd_t + gap
endfunction

function Snd_Event takes integer id returns nothing
    local integer i
    local unit u
    call Snd_Log("EV " + I2S(id))
    if id == 1 then
        // own hero dies
        set snd_hero = CreateUnit(Player(0), 'Hpal', snd_cx + 400.0, snd_cy, 270.0)
        call KillUnit(snd_hero)
    elseif id == 2 then
        // an ally's hero dies
        call SetPlayerAlliance(Player(1), Player(0), ALLIANCE_PASSIVE, true)
        call SetPlayerAlliance(Player(0), Player(1), ALLIANCE_PASSIVE, true)
        set snd_ally = CreateUnit(Player(1), 'Hamg', snd_cx - 400.0, snd_cy, 270.0)
        call KillUnit(snd_ally)
    elseif id == 3 then
        // a gold mine with 40 gold under four peasants
        call SetPlayerState(Player(0), PLAYER_STATE_RESOURCE_GOLD, 5000)
        call SetPlayerState(Player(0), PLAYER_STATE_RESOURCE_LUMBER, 5000)
        set snd_hall = CreateUnit(Player(0), 'htow', snd_cx + 900.0, snd_cy + 900.0, 270.0)
        set snd_mine = CreateUnit(Player(GetPlayerNeutralPassive()), 'ngol', snd_cx + 900.0, snd_cy + 1500.0, 270.0)
        call SetResourceAmount(snd_mine, 40)
        set i = 0
        loop
            exitwhen i >= 4
            set u = CreateUnit(Player(0), 'hpea', snd_cx + 800.0 + 60.0 * i, snd_cy + 1200.0, 270.0)
            call IssueTargetOrder(u, "harvest", snd_mine)
            set i = i + 1
        endloop
    elseif id == 4 then
        // a town hall upgrade completes
        call IssueImmediateOrderById(snd_hall, 'hkee')
    elseif id == 5 then
        call UnitSetUpgradeProgress(snd_hall, 100)
    elseif id == 6 then
        // a research completes
        set snd_rax = CreateUnit(Player(0), 'hbar', snd_cx - 900.0, snd_cy + 900.0, 270.0)
        call SetPlayerTechResearched(Player(0), 'Rhme', 0)
        call IssueImmediateOrderById(snd_rax, 'Rhme')
    elseif id == 7 then
        call UnitSetUpgradeProgress(snd_rax, 100)
    elseif id == 8 then
        // the upkeep level changes: 26 footmen are 52 food
        set i = 0
        loop
            exitwhen i >= 26
            call CreateUnit(Player(0), 'hfoo', snd_cx - 2000.0 + 70.0 * i, snd_cy - 1500.0, 270.0)
            set i = i + 1
        endloop
    elseif id == 9 then
        // a hero levels up
        set snd_hero = CreateUnit(Player(0), 'Hpal', snd_cx + 200.0, snd_cy - 300.0, 270.0)
        call SetHeroLevel(snd_hero, 2, true)
    elseif id == 10 then
        call AddHeroXP(snd_hero, 400, true)
    elseif id == 11 then
        // a full inventory
        set i = 0
        loop
            exitwhen i >= 6
            call UnitAddItemById(snd_hero, 'ratc')
            set i = i + 1
        endloop
        set snd_item = CreateItem('ratc', GetUnitX(snd_hero) + 100.0, GetUnitY(snd_hero))
        call IssueTargetOrder(snd_hero, "smart", snd_item)
    elseif id == 12 then
        call QuestMessageBJ(bj_FORCE_ALL_PLAYERS, bj_QUESTMESSAGE_DISCOVERED, "discovered")
    elseif id == 13 then
        call QuestMessageBJ(bj_FORCE_ALL_PLAYERS, bj_QUESTMESSAGE_UPDATED, "updated")
    elseif id == 14 then
        call QuestMessageBJ(bj_FORCE_ALL_PLAYERS, bj_QUESTMESSAGE_COMPLETED, "completed")
    elseif id == 15 then
        call QuestMessageBJ(bj_FORCE_ALL_PLAYERS, bj_QUESTMESSAGE_FAILED, "failed")
    elseif id == 16 then
        call QuestMessageBJ(bj_FORCE_ALL_PLAYERS, bj_QUESTMESSAGE_REQUIREMENT, "requirement")
    elseif id == 17 then
        call QuestMessageBJ(bj_FORCE_ALL_PLAYERS, bj_QUESTMESSAGE_MISSIONFAILED, "mission failed")
    elseif id == 18 then
        call QuestMessageBJ(bj_FORCE_ALL_PLAYERS, bj_QUESTMESSAGE_HINT, "hint")
    elseif id == 19 then
        call QuestMessageBJ(bj_FORCE_ALL_PLAYERS, bj_QUESTMESSAGE_ALWAYSHINT, "always hint")
    elseif id == 20 then
        call QuestMessageBJ(bj_FORCE_ALL_PLAYERS, bj_QUESTMESSAGE_SECRET, "secret")
    elseif id == 21 then
        call QuestMessageBJ(bj_FORCE_ALL_PLAYERS, bj_QUESTMESSAGE_UNITACQUIRED, "unit acquired")
    elseif id == 22 then
        call QuestMessageBJ(bj_FORCE_ALL_PLAYERS, bj_QUESTMESSAGE_UNITAVAILABLE, "unit available")
    elseif id == 23 then
        call QuestMessageBJ(bj_FORCE_ALL_PLAYERS, bj_QUESTMESSAGE_ITEMACQUIRED, "item acquired")
    elseif id == 24 then
        call QuestMessageBJ(bj_FORCE_ALL_PLAYERS, bj_QUESTMESSAGE_WARNING, "warning")
    elseif id == 99 then
        call Preload("PROBE done S end")
        call PreloadGenEnd("sound-warnings.txt")
    endif
endfunction

function Snd_Poll takes nothing returns nothing
    local integer i = ev_done
    local integer k
    // events run in schedule order; a sub-event scheduled while polling is appended and picked up later
    loop
        exitwhen i >= ev_n
        if ev_at[i] <= TimerGetElapsed(snd_clock) and ev_id[i] != 0 then
            set k = ev_id[i]
            set ev_id[i] = 0
            call Snd_Event(k)
        endif
        set i = i + 1
    endloop
endfunction

function Snd_ClearCreeps takes nothing returns nothing
    local group g = CreateGroup()
    local unit u
    local integer p = 1
    loop
        exitwhen p > 27
        call GroupEnumUnitsOfPlayer(g, Player(p), null)
        loop
            set u = FirstOfGroup(g)
            exitwhen u == null
            call GroupRemoveUnit(g, u)
            call RemoveUnit(u)
        endloop
        set p = p + 1
    endloop
    call DestroyGroup(g)
endfunction

function Probe_Start takes nothing returns nothing
    local integer k = 1
    call Snd_ClearCreeps()
    call PreloadGenClear()
    call PreloadGenStart()
    call StopMusic(false)
    call ClearMapMusic()
    set snd_clock = CreateTimer()
    call TimerStart(snd_clock, 1000.0, false, null)
    set snd_cx = GetCameraTargetPositionX()
    set snd_cy = GetCameraTargetPositionY()
    call Snd_Log("camera target " + R2S(snd_cx) + " " + R2S(snd_cy))
    set k = 1
    loop
        exitwhen k > 24
        if k == 3 then
            call Snd_Add(k, 60.0)
        elseif k == 4 or k == 6 then
            call Snd_Add(k, 3.0)
        elseif k >= 12 then
            call Snd_Add(k, 4.0)
        else
            call Snd_Add(k, 8.0)
        endif
        set k = k + 1
    endloop
    call Snd_Add(99, 1.0)
    set snd_poll = CreateTimer()
    call TimerStart(snd_poll, 0.02, true, function Snd_Poll)
endfunction
