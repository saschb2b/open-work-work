// Retail 1.29.2 probe (issue #1548): whether a computer player's Paladin lights a wounded friend no enemy is hitting,
// and what decides it (mana, the Paladin itself being hit, the friend paused as #804's creep friends were). Built on
// ai-hero-restoration.j (#580), whose runs stay below. Splice into a copy of (2)PlunderIsle.w3m's war3map.j as
// ai-hero-restore-items.j says (Player(1) a Human computer in config, its slot and war3map.w3i), pack it with the
// map's other files and run `python3 tools/oww.py retail MAP --result heal1548.txt --timeout 900`.
//
// globals
//    timer probe_clock = null
//    string array probe_lines
//    integer probe_n = 0
//    string probe_file = "heal1548c.txt"
//    real probe_finish = 0.0
//    integer probe_count = 0
//    unit array probe_h
//    group array probe_foes
//    string array probe_name
//    real array probe_start
//    real array probe_end
//    real array probe_x
//    real array probe_y
//    real array probe_life
//    real array probe_mana
//    boolean array probe_hold
//    integer array probe_nfoe
//    integer array probe_skill
//    boolean array probe_done
//    boolean array probe_made
//    integer array probe_item
//    integer array probe_ftype
//    real array probe_flife
//    unit array probe_f
//    boolean array probe_ffoe
//    boolean array probe_pfoe
//    boolean array probe_pfr
//    real array probe_xmana
//    integer array probe_htype
// endglobals

//===========================================================================
// PROBE (issue #580): Paladins of Player 2 (1000 life, 155 mana, level 1) are made by the script, each with a Scroll of
// Restoration, at a life and mana either set once (and then left to fall under its enemies) or set again every second
// ("hold"), with n Footmen of Player 1 of 20000 life attacking it or none. The first eight stand at once, far apart
// around Player 2's start; the rest stand one at a time. Logs every item use, spell, learned skill and each Hero's
// life, mana, level, order and enemies within 800 every 2 s.
//===========================================================================
function Probe_Flush takes nothing returns nothing
    local integer i = 0
    call PreloadGenClear()
    call PreloadGenStart()
    loop
        exitwhen i >= probe_n
        call Preload(probe_lines[i])
        set i = i + 1
    endloop
    call PreloadGenEnd(probe_file)
endfunction

function Probe_Log takes string s returns nothing
    if probe_n < 7900 then
        set probe_lines[probe_n] = "PR t=" + R2S(TimerGetElapsed(probe_clock)) + " " + s
        set probe_n = probe_n + 1
    endif
endfunction

function Probe_IsFoe takes nothing returns boolean
    return IsUnitEnemy(GetFilterUnit(), Player(1)) and GetWidgetLife(GetFilterUnit()) > 0.405
endfunction

function Probe_Foes takes unit h returns integer
    local group g = CreateGroup()
    local integer n = 0
    local unit u
    call GroupEnumUnitsInRange(g, GetUnitX(h), GetUnitY(h), 800.0, Condition(function Probe_IsFoe))
    loop
        set u = FirstOfGroup(g)
        exitwhen u == null
        set n = n + 1
        call GroupRemoveUnit(g, u)
    endloop
    call DestroyGroup(g)
    return n
endfunction

function Probe_State takes integer i returns string
    local unit h = probe_h[i]
    return probe_name[i] + " life=" + I2S(R2I(GetWidgetLife(h))) + " mana=" + I2S(R2I(GetUnitState(h, UNIT_STATE_MANA))) + " lvl=" + I2S(GetHeroLevel(h)) + " foes=" + I2S(Probe_Foes(h)) + " x=" + I2S(R2I(GetUnitX(h))) + " y=" + I2S(R2I(GetUnitY(h))) + " ord=" + OrderId2String(GetUnitCurrentOrder(h))
endfunction

function Probe_Index takes unit u returns integer
    local integer i = 0
    loop
        exitwhen i >= probe_count
        if probe_h[i] == u then
            return i
        endif
        set i = i + 1
    endloop
    return -1
endfunction

function Probe_Use takes nothing returns nothing
    local integer i = Probe_Index(GetTriggerUnit())
    if i >= 0 then
        set probe_done[i] = true
        call Probe_Log("use " + GetItemName(GetManipulatedItem()) + " " + Probe_State(i))
    else
        call Probe_Log("use other " + GetUnitName(GetTriggerUnit()) + " " + GetItemName(GetManipulatedItem()))
    endif
endfunction

function Probe_Cast takes nothing returns nothing
    local unit t = GetSpellTargetUnit()
    local string s = ""
    if t != null then
        set s = " on " + GetUnitName(t) + " life=" + I2S(R2I(GetWidgetLife(t)))
    endif
    call Probe_Log("cast " + GetObjectName(GetSpellAbilityId()) + " by " + GetUnitName(GetTriggerUnit()) + " i=" + I2S(Probe_Index(GetTriggerUnit())) + s)
endfunction

function Probe_Skill takes nothing returns nothing
    call Probe_Log("skill " + GetObjectName(GetLearnedSkill()) + " by " + GetUnitName(GetTriggerUnit()) + " i=" + I2S(Probe_Index(GetTriggerUnit())))
endfunction

function Probe_Trained takes nothing returns nothing
    call Probe_Log("trained " + GetUnitName(GetTrainedUnit()))
endfunction

function Probe_Spawn takes integer i returns nothing
    local unit h = CreateUnit(Player(1), probe_htype[i], probe_x[i], probe_y[i], 270.0)
    local integer k = 0
    local unit f
    set probe_h[i] = h
    set probe_made[i] = true
    set probe_foes[i] = CreateGroup()
    call BlzSetUnitMaxHP(h, 1000)
    call BlzSetUnitMaxMana(h, R2I(probe_xmana[i]))
    if probe_item[i] != 0 then
        call UnitAddItemById(h, probe_item[i])
    endif
    if probe_ftype[i] != 0 then
        set probe_f[i] = CreateUnit(Player(1), probe_ftype[i], probe_x[i] - 120.0, probe_y[i], 270.0)
        call BlzSetUnitMaxHP(probe_f[i], 1000)
        call SetWidgetLife(probe_f[i], probe_flife[i])
        if probe_ffoe[i] then
            set f = CreateUnit(Player(0), 'hfoo', probe_x[i] - 270.0, probe_y[i], 0.0)
            call BlzSetUnitMaxHP(f, 20000)
            call SetWidgetLife(f, 20000.0)
            call IssueTargetOrder(f, "attack", probe_f[i])
            call GroupAddUnit(probe_foes[i], f)
        endif
        call PauseUnit(probe_f[i], probe_pfr[i])
    endif
    if probe_skill[i] != 0 then
        call SelectHeroSkill(h, probe_skill[i])
    endif
    call SetWidgetLife(h, probe_life[i])
    call SetUnitState(h, UNIT_STATE_MANA, probe_mana[i])
    loop
        exitwhen k >= probe_nfoe[i]
        set f = CreateUnit(Player(0), 'hfoo', probe_x[i] + 150.0, probe_y[i] + 60.0 * I2R(k - 1), 180.0)
        call BlzSetUnitMaxHP(f, 20000)
        call SetWidgetLife(f, 20000.0)
        call IssueTargetOrder(f, "attack", h)
        call PauseUnit(f, probe_pfoe[i])
        call GroupAddUnit(probe_foes[i], f)
        set k = k + 1
    endloop
    call Probe_Log("made " + Probe_State(i))
endfunction

function Probe_KillEnum takes nothing returns nothing
    call RemoveUnit(GetEnumUnit())
endfunction

function Probe_Tick takes nothing returns nothing
    local integer i = 0
    local real now = TimerGetElapsed(probe_clock)
    local unit h
    loop
        exitwhen i >= probe_count
        if not probe_made[i] and now >= probe_start[i] then
            call Probe_Spawn(i)
        endif
        set h = probe_h[i]
        if h != null and probe_hold[i] and not probe_done[i] and now < probe_end[i] then
            call SetWidgetLife(h, probe_life[i])
            call SetUnitState(h, UNIT_STATE_MANA, probe_mana[i])
        endif
        if probe_f[i] != null and now < probe_end[i] then
            call SetWidgetLife(probe_f[i], probe_flife[i])
        endif
        if h != null and now >= probe_end[i] then
            if probe_done[i] then
                call Probe_Log("end used " + Probe_State(i))
            else
                call Probe_Log("end kept " + Probe_State(i))
            endif
            call RemoveItem(UnitItemInSlot(h, 0))
            call RemoveUnit(h)
            call ForGroup(probe_foes[i], function Probe_KillEnum)
            if probe_f[i] != null then
                call RemoveUnit(probe_f[i])
                set probe_f[i] = null
            endif
            set probe_h[i] = null
        endif
        set i = i + 1
    endloop
    if now >= probe_finish then
        call Probe_Log("done")
        call Probe_Flush()
        call PauseTimer(GetExpiredTimer())
    endif
endfunction

function Probe_Sample takes nothing returns nothing
    local integer i = 0
    loop
        exitwhen i >= probe_count
        if probe_h[i] != null then
            call Probe_Log("s " + Probe_State(i))
        endif
        set i = i + 1
    endloop
endfunction

// Scene `name`: a Paladin made at `start` at (dx, dy) from Player 2's start, its life and mana set once or held
// every second, `nfoe` Footmen at it, `skill` learned (0: none); removed at `stop`.
function Probe_Add takes string name, real start, real stop, real dx, real dy, real life, real mana, boolean hold, integer nfoe, integer skill returns nothing
    local integer i = probe_count
    local location home = GetStartLocationLoc(GetPlayerStartLocation(Player(1)))
    set probe_count = probe_count + 1
    set probe_name[i] = name
    set probe_start[i] = start
    set probe_end[i] = stop
    set probe_x[i] = GetLocationX(home) + dx
    set probe_y[i] = GetLocationY(home) + dy
    set probe_life[i] = life
    set probe_mana[i] = mana
    set probe_hold[i] = hold
    set probe_nfoe[i] = nfoe
    set probe_skill[i] = skill
    set probe_done[i] = false
    set probe_made[i] = false
    set probe_h[i] = null
    set probe_item[i] = 'sres'
    set probe_ftype[i] = 0
    set probe_f[i] = null
    set probe_ffoe[i] = false
    set probe_pfoe[i] = false
    set probe_pfr[i] = false
    set probe_xmana[i] = 155.0
    set probe_htype[i] = 'Hpal'
    call RemoveLocation(home)
endfunction

// The last scene added: the Hero's item, and a friend of type `ftype` (1000 life) beside it held at `flife`.
function Probe_Friend takes integer it, integer ftype, real flife returns nothing
    set probe_item[probe_count - 1] = it
    set probe_ftype[probe_count - 1] = ftype
    set probe_flife[probe_count - 1] = flife
endfunction

// The last scene's friend has a Footman of 20000 life attacking it too.
function Probe_FriendFoe takes nothing returns nothing
    set probe_ffoe[probe_count - 1] = true
endfunction

// The last scene's Footmen are paused (the Paladin attacks them, nothing hits it) and its friend paused or not.
function Probe_Pause takes boolean foes, boolean friend returns nothing
    set probe_pfoe[probe_count - 1] = foes
    set probe_pfr[probe_count - 1] = friend
endfunction

// The last scene's Paladin has `xmana` most mana instead of 155.
function Probe_MaxMana takes real xmana returns nothing
    set probe_xmana[probe_count - 1] = xmana
endfunction

// The last scene's Hero is of type `htype`, learning `skill` itself before the AI picks one.
function Probe_Hero takes integer htype, integer skill returns nothing
    set probe_htype[probe_count - 1] = htype
    set probe_skill[probe_count - 1] = skill
endfunction

// #1548 run 3 (heal1548c.txt): run 1's m155-hit with a Shadow Hunter (Healing Wave, 90 mana) beside a Knight and a
// Death Knight (Death Coil, 75) beside a Ghoul (1000 life, at 700), at 155 (full), 140 and 100 of 155, with Paladins
// at 155 and 140 again.
function Probe_Plan takes nothing returns nothing
    call Probe_Add("shd-m155", 10.0, 55.0, 1100.0, 0.0, 1000.0, 155.0, true, 1, 0)
    call Probe_Friend(0, 'hkni', 700.0)
    call Probe_Hero('Oshd', 'AOhw')
    call Probe_Add("shd-m140", 10.0, 55.0, 0.0, 1100.0, 1000.0, 140.0, true, 1, 0)
    call Probe_Friend(0, 'hkni', 700.0)
    call Probe_Hero('Oshd', 'AOhw')
    call Probe_Add("dk-m155", 10.0, 55.0, -1100.0, 0.0, 1000.0, 155.0, true, 1, 0)
    call Probe_Friend(0, 'ugho', 700.0)
    call Probe_Hero('Udea', 'AUdc')
    call Probe_Add("dk-m140", 10.0, 55.0, 0.0, -1100.0, 1000.0, 140.0, true, 1, 0)
    call Probe_Friend(0, 'ugho', 700.0)
    call Probe_Hero('Udea', 'AUdc')
    call Probe_Add("shd-m100", 65.0, 110.0, 1100.0, 0.0, 1000.0, 100.0, true, 1, 0)
    call Probe_Friend(0, 'hkni', 700.0)
    call Probe_Hero('Oshd', 'AOhw')
    call Probe_Add("dk-m100", 65.0, 110.0, 0.0, 1100.0, 1000.0, 100.0, true, 1, 0)
    call Probe_Friend(0, 'ugho', 700.0)
    call Probe_Hero('Udea', 'AUdc')
    call Probe_Add("pal-m155", 65.0, 110.0, -1100.0, 0.0, 1000.0, 155.0, true, 1, 0)
    call Probe_Friend(0, 'hkni', 700.0)
    call Probe_Add("pal-m140", 65.0, 110.0, 0.0, -1100.0, 1000.0, 140.0, true, 1, 0)
    call Probe_Friend(0, 'hkni', 700.0)
    set probe_finish = 115.0
endfunction

// #1548 run 2 (heal1548b.txt): run 1's m155-hit at 100, 125, 135 and 145 mana of 155, then at 125, 135, 155 and 200
// of 310, to tell twice Holy Light's cost (130) from a share of the pool.
function Probe_Plan6 takes nothing returns nothing
    call Probe_Add("m100", 10.0, 55.0, 1100.0, 0.0, 1000.0, 100.0, true, 1, 0)
    call Probe_Friend(0, 'hkni', 700.0)
    call Probe_Add("m125", 10.0, 55.0, 0.0, 1100.0, 1000.0, 125.0, true, 1, 0)
    call Probe_Friend(0, 'hkni', 700.0)
    call Probe_Add("m135", 10.0, 55.0, -1100.0, 0.0, 1000.0, 135.0, true, 1, 0)
    call Probe_Friend(0, 'hkni', 700.0)
    call Probe_Add("m145", 10.0, 55.0, 0.0, -1100.0, 1000.0, 145.0, true, 1, 0)
    call Probe_Friend(0, 'hkni', 700.0)
    call Probe_Add("x310-m125", 65.0, 110.0, 1100.0, 0.0, 1000.0, 125.0, true, 1, 0)
    call Probe_Friend(0, 'hkni', 700.0)
    call Probe_MaxMana(310.0)
    call Probe_Add("x310-m135", 65.0, 110.0, 0.0, 1100.0, 1000.0, 135.0, true, 1, 0)
    call Probe_Friend(0, 'hkni', 700.0)
    call Probe_MaxMana(310.0)
    call Probe_Add("x310-m155", 65.0, 110.0, -1100.0, 0.0, 1000.0, 155.0, true, 1, 0)
    call Probe_Friend(0, 'hkni', 700.0)
    call Probe_MaxMana(310.0)
    call Probe_Add("x310-m200", 65.0, 110.0, 0.0, -1100.0, 1000.0, 200.0, true, 1, 0)
    call Probe_Friend(0, 'hkni', 700.0)
    call Probe_MaxMana(310.0)
    set probe_finish = 115.0
endfunction

// #1548 run 1 (heal1548.txt): a Paladin at full life with Holy Light learned by the AI, no item, beside a Knight of its side
// held at a wound nobody hits; mana held at 155 (full) or 70; the Paladin hit by a Footman or attacking a paused one.
function Probe_Plan5 takes nothing returns nothing
    call Probe_Add("m155-hit", 10.0, 55.0, 1100.0, 0.0, 1000.0, 155.0, true, 1, 0)
    call Probe_Friend(0, 'hkni', 700.0)
    call Probe_Add("m70-free", 10.0, 55.0, 0.0, 1100.0, 1000.0, 70.0, true, 1, 0)
    call Probe_Friend(0, 'hkni', 700.0)
    call Probe_Pause(true, false)
    call Probe_Add("m155-free", 10.0, 55.0, -1100.0, 0.0, 1000.0, 155.0, true, 1, 0)
    call Probe_Friend(0, 'hkni', 700.0)
    call Probe_Pause(true, false)
    call Probe_Add("m70-hit", 10.0, 55.0, 0.0, -1100.0, 1000.0, 70.0, true, 1, 0)
    call Probe_Friend(0, 'hkni', 700.0)
    call Probe_Add("m155-hit-kp", 65.0, 110.0, 1100.0, 0.0, 1000.0, 155.0, true, 1, 0)
    call Probe_Friend(0, 'hkni', 700.0)
    call Probe_Pause(false, true)
    call Probe_Add("m155-hit-k400", 65.0, 110.0, 0.0, 1100.0, 1000.0, 155.0, true, 1, 0)
    call Probe_Friend(0, 'hkni', 400.0)
    call Probe_Add("m155-free-kp", 65.0, 110.0, -1100.0, 0.0, 1000.0, 155.0, true, 1, 0)
    call Probe_Friend(0, 'hkni', 700.0)
    call Probe_Pause(true, true)
    call Probe_Add("m70-hit-k400", 65.0, 110.0, 0.0, -1100.0, 1000.0, 70.0, true, 1, 0)
    call Probe_Friend(0, 'hkni', 400.0)
    set probe_finish = 115.0
endfunction

// Run 4 (resto580d.txt): run 3's scene with a Mana Stone and a Potion of Restoration.
function Probe_Plan4 takes nothing returns nothing
    call Probe_Add("mnst-k700", 10.0, 55.0, 1100.0, 0.0, 1000.0, 5.0, true, 1, 0)
    call Probe_Friend('mnst', 'hkni', 700.0)
    call Probe_FriendFoe()
    call Probe_Add("pres-k700", 10.0, 55.0, -1100.0, 0.0, 1000.0, 5.0, true, 1, 0)
    call Probe_Friend('pres', 'hkni', 700.0)
    call Probe_FriendFoe()
    set probe_finish = 60.0
endfunction

// Run 3 (resto580c.txt): as run 2, but an enemy Footman attacks the Knight too.
function Probe_Plan3 takes nothing returns nothing
    call Probe_Add("sres-k700", 10.0, 55.0, 1100.0, 0.0, 1000.0, 5.0, true, 1, 0)
    call Probe_Friend('sres', 'hkni', 700.0)
    call Probe_FriendFoe()
    call Probe_Add("pman-k700", 10.0, 55.0, 0.0, 1100.0, 1000.0, 5.0, true, 1, 0)
    call Probe_Friend('pman', 'hkni', 700.0)
    call Probe_FriendFoe()
    call Probe_Add("sres-k700-q", 10.0, 55.0, -1100.0, 0.0, 1000.0, 5.0, true, 0, 0)
    call Probe_Friend('sres', 'hkni', 700.0)
    call Probe_FriendFoe()
    call Probe_Add("sres-k850", 10.0, 55.0, 0.0, -1100.0, 1000.0, 5.0, true, 1, 0)
    call Probe_Friend('sres', 'hkni', 850.0)
    call Probe_FriendFoe()
    call Probe_Add("pgma-k700", 65.0, 110.0, 1100.0, 0.0, 1000.0, 5.0, true, 1, 0)
    call Probe_Friend('pgma', 'hkni', 700.0)
    call Probe_FriendFoe()
    call Probe_Add("sman-k700", 65.0, 110.0, 0.0, 1100.0, 1000.0, 5.0, true, 1, 0)
    call Probe_Friend('sman', 'hkni', 700.0)
    call Probe_FriendFoe()
    call Probe_Add("pclr-k700", 65.0, 110.0, -1100.0, 0.0, 1000.0, 5.0, true, 1, 0)
    call Probe_Friend('pclr', 'hkni', 700.0)
    call Probe_FriendFoe()
    call Probe_Add("sres-k700-m70", 65.0, 110.0, 0.0, -1100.0, 1000.0, 70.0, true, 1, 0)
    call Probe_Friend('sres', 'hkni', 700.0)
    call Probe_FriendFoe()
    set probe_finish = 115.0
endfunction

// Run 2 (resto580b.txt): a Paladin at full life and 5 mana in a fight beside a Knight of its side held at a wound,
// with a Scroll of Restoration or a mana item; four at once, then four, then three.
function Probe_Plan2 takes nothing returns nothing
    call Probe_Add("sres-k700", 10.0, 55.0, 1100.0, 0.0, 1000.0, 5.0, true, 1, 0)
    call Probe_Friend('sres', 'hkni', 700.0)
    call Probe_Add("sres-k850", 10.0, 55.0, 0.0, 1100.0, 1000.0, 5.0, true, 1, 0)
    call Probe_Friend('sres', 'hkni', 850.0)
    call Probe_Add("pman-k700", 10.0, 55.0, -1100.0, 0.0, 1000.0, 5.0, true, 1, 0)
    call Probe_Friend('pman', 'hkni', 700.0)
    call Probe_Add("pgma-k700", 10.0, 55.0, 0.0, -1100.0, 1000.0, 5.0, true, 1, 0)
    call Probe_Friend('pgma', 'hkni', 700.0)
    call Probe_Add("sman-k700", 65.0, 110.0, 1100.0, 0.0, 1000.0, 5.0, true, 1, 0)
    call Probe_Friend('sman', 'hkni', 700.0)
    call Probe_Add("pclr-k700", 65.0, 110.0, 0.0, 1100.0, 1000.0, 5.0, true, 1, 0)
    call Probe_Friend('pclr', 'hkni', 700.0)
    call Probe_Add("sres-k700-q", 65.0, 110.0, -1100.0, 0.0, 1000.0, 5.0, true, 0, 0)
    call Probe_Friend('sres', 'hkni', 700.0)
    call Probe_Add("sres-k700-m70", 65.0, 110.0, 0.0, -1100.0, 1000.0, 70.0, true, 1, 0)
    call Probe_Friend('sres', 'hkni', 700.0)
    call Probe_Add("sres-f700", 120.0, 165.0, 1100.0, 0.0, 1000.0, 5.0, true, 1, 0)
    call Probe_Friend('sres', 'hfoo', 700.0)
    call Probe_Add("sres-alone", 120.0, 165.0, 0.0, 1100.0, 700.0, 5.0, true, 1, 0)
    call Probe_Add("pman-k400", 120.0, 165.0, -1100.0, 0.0, 1000.0, 5.0, true, 1, 0)
    call Probe_Friend('pman', 'hkni', 400.0)
    set probe_finish = 170.0
endfunction

// Run 1 (resto580.txt).
function Probe_Plan1 takes nothing returns nothing
    // 1: eight at once, about 900 apart.
    call Probe_Add("par-once-f", 10.0, 60.0, 1100.0, 0.0, 700.0, 5.0, false, 1, 0)
    call Probe_Add("par-hold-f", 10.0, 60.0, 780.0, 780.0, 700.0, 5.0, true, 1, 0)
    call Probe_Add("par-hold-q", 10.0, 60.0, 0.0, 1100.0, 700.0, 5.0, true, 0, 0)
    call Probe_Add("par-once-q", 10.0, 60.0, -780.0, 780.0, 700.0, 5.0, false, 0, 0)
    call Probe_Add("par-hold-f-life", 10.0, 60.0, -1100.0, 0.0, 700.0, 155.0, true, 1, 0)
    call Probe_Add("par-hold-f-mana", 10.0, 60.0, -780.0, -780.0, 1000.0, 5.0, true, 1, 0)
    call Probe_Add("par-hold-f-hb", 10.0, 60.0, 0.0, -1100.0, 700.0, 5.0, true, 1, 'AHhb')
    call Probe_Add("par-hold-f-400", 10.0, 60.0, 780.0, -780.0, 400.0, 5.0, true, 1, 0)
    // 2: one at a time.
    call Probe_Add("one-once-f", 70.0, 110.0, 0.0, -500.0, 700.0, 5.0, false, 1, 0)
    call Probe_Add("one-hold-f", 115.0, 155.0, 0.0, -500.0, 700.0, 5.0, true, 1, 0)
    call Probe_Add("one-hold-f-hb", 160.0, 200.0, 0.0, -500.0, 700.0, 5.0, true, 1, 'AHhb')
    call Probe_Add("one-once-f-400", 205.0, 245.0, 0.0, -500.0, 400.0, 5.0, false, 1, 0)
    call Probe_Add("one-hold-q-hb", 250.0, 290.0, 0.0, -500.0, 700.0, 5.0, true, 0, 'AHhb')
    set probe_finish = 295.0
endfunction

function Probe_Event takes player p, playerunitevent e, code c returns nothing
    local trigger t = CreateTrigger()
    call TriggerRegisterPlayerUnitEvent(t, p, e, null)
    call TriggerAddAction(t, c)
endfunction

function Probe_Start takes nothing returns nothing
    set probe_clock = CreateTimer()
    call TimerStart(probe_clock, 100000.0, false, null)
    call MeleeStartingVisibility()
    call MeleeStartingHeroLimit()
    call MeleeGrantHeroItems()
    call MeleeStartingResources()
    call MeleeClearExcessUnits()
    call MeleeStartingUnits()
    call MeleeStartingAI()
    call SetPlayerAllianceStateBJ(Player(0), Player(1), bj_ALLIANCE_UNALLIED)
    call SetPlayerAllianceStateBJ(Player(1), Player(0), bj_ALLIANCE_UNALLIED)
    call Probe_Plan()
    call Probe_Log("init enemy=" + I2S(IntegerTertiaryOp(IsPlayerEnemy(Player(0), Player(1)), 1, 0)) + " ai=" + I2S(IntegerTertiaryOp(GetPlayerController(Player(1)) == MAP_CONTROL_COMPUTER, 1, 0)))
    call Probe_Event(Player(1), EVENT_PLAYER_UNIT_USE_ITEM, function Probe_Use)
    call Probe_Event(Player(1), EVENT_PLAYER_UNIT_SPELL_EFFECT, function Probe_Cast)
    call Probe_Event(Player(1), EVENT_PLAYER_HERO_SKILL, function Probe_Skill)
    call Probe_Event(Player(1), EVENT_PLAYER_UNIT_TRAIN_FINISH, function Probe_Trained)
    call TimerStart(CreateTimer(), 1.0, true, function Probe_Tick)
    call TimerStart(CreateTimer(), 2.0, true, function Probe_Sample)
endfunction
