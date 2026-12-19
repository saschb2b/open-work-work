// Who an aura helps in 1.29.2 (#3108), on (4)LostTemple: which buffs each unit has 2.5 seconds after it stood there,
// and what the Aura of Blight (Aabr) heals. Every group is out of reach of the others.
//   reach-*    Devotion Aura (ACav, Area 900) around a Footman: Footmen and Abominations at that centre distance
//   slow-*     Slow Aura (Aasl, Area 600) around a Footman, enemy units at that centre distance
//   melee-*    A000, a Trueshot Aura with Melee Bonus and without Ranged Bonus; ranged-* A001, a Command Aura the
//              other way round; plain-* the stock ACac on units with and without an attack
//   blight-*   Aabr on clean ground, on blight, blight alone and neither: hurt Footman, hurt and whole Ghoul
//   undead-*   which hurt units Aabr heals: by race, by regeneration type or by class
//   well-*     Aoar (Area 500, no `self` in its targets) on a hurt Footman, hurt Footmen at that centre distance
//   flat       A002, War Drums with 20 and Flat Bonus; percent with the stock Aakb: the first hits of a Footman
//   strip      a Footman under ACac, Aakb and an enemy's Aasl, and a hurt Ghoul under Aabr: UnitCountBuffsEx by kind
//              after 4 seconds, then UnitRemoveBuffsEx of the auras, and what comes back
//   sched      eight carriers get one aura each at 1.0 s and lose it at 5.3 s; a Footman and a Priest beside them
// Custom abilities: war3map.w3a of a map made by
//   maptool -objects "(4)LostTemple.w3m" -data War3.mpq -data War3x.mpq -new ACat -new ACac -new Aakb
//     -obj A000.Ear2:1=1 -obj A000.Ear3:1=0 -obj A001.Ear2:1=0 -obj A002.Akb1:1=20 -obj A002.Ear4:1=1 -save out.w3m
// given to `oww.py parity` as --import war3map.w3a=FILE.
// globals
//     unit array ar_u
//     string array ar_name
//     integer ar_n = 0
//     integer ar_first = 0
//     integer ar_last = 0
//     integer ar_tick = 0
//     integer array ar_buff
//     string array ar_word
//     integer ar_hits = 0
//     unit array ar_carrier
//     integer array ar_aura
//     integer ar_beat = 0
//     unit array ar_mate
//     string array ar_seen
//     unit array ar_strip
// endglobals

function AR_Make takes string name, integer p, integer id, real x, real y returns unit
    local unit u = CreateUnit(Player(p), id, x, y, 270.0)
    call SetUnitX(u, x)
    call SetUnitY(u, y)
    call UnitAddAbility(u, 'Avul')
    call SetUnitAcquireRange(u, 0.0)
    set ar_u[ar_n] = u
    set ar_name[ar_n] = name
    set ar_n = ar_n + 1
    return u
endfunction

// A unit at `distance` from (x, y) in the direction of `angle` degrees.
function AR_At takes string group, integer p, integer id, real x, real y, real distance, real angle returns nothing
    call AR_Make(group + "-" + I2S(R2I(distance)), p, id, x + distance * Cos(angle * 3.14159 / 180.0), y + distance * Sin(angle * 3.14159 / 180.0))
endfunction

function AR_Hurt takes unit u returns nothing
    call SetWidgetLife(u, 100.0)
endfunction

function AR_Blight takes string name, integer p, real x, real y, boolean aura, boolean blight returns nothing
    if blight then
        call SetBlight(Player(p), x, y, 800.0, true)
    endif
    if aura then
        call UnitAddAbility(AR_Make(name + "-source", p, 'hfoo', x, y), 'Aabr')
    endif
    call AR_Hurt(AR_Make(name + "-hurt-footman", p, 'hfoo', x + 200.0, y))
    call AR_Hurt(AR_Make(name + "-hurt-ghoul", p, 'ugho', x - 200.0, y))
    call AR_Make(name + "-whole-ghoul", p, 'ugho', x, y + 200.0)
endfunction

function AR_Undead takes string name, integer id, real x returns nothing
    call SetWidgetLife(AR_Make("undead-" + name, 0, id, x, 3000.0), 60.0)
endfunction

function AR_Buffs takes integer i returns string
    local string s = ""
    local integer b = 0
    loop
        exitwhen b == 12
        if GetUnitAbilityLevel(ar_u[i], ar_buff[b]) > 0 then
            set s = s + " " + ar_word[b]
        endif
        set b = b + 1
    endloop
    return s
endfunction

function AR_Life takes integer i returns string
    return I2S(R2I(GetWidgetLife(ar_u[i]) * 10.0 + 0.5))
endfunction

function AR_Hit takes nothing returns nothing
    set ar_hits = ar_hits + 1
    if ar_hits < 9 then
        call Preload("PROBE hit by player " + I2S(GetPlayerId(GetOwningPlayer(GetEventDamageSource()))) + " fifties=" + I2S(R2I(GetEventDamage() / 50.0)))
    endif
endfunction

function AR_Fight takes integer p, integer abil, real x, real y returns nothing
    local trigger t = CreateTrigger()
    local unit a = CreateUnit(Player(p), 'hfoo', x, y, 0.0)
    local unit v = CreateUnit(Player(3), 'hcas', x + 400.0, y, 180.0)
    call UnitAddAbility(a, abil)
    call UnitRemoveAbility(v, 'Aatk')
    call TriggerRegisterUnitEvent(t, v, EVENT_UNIT_DAMAGED)
    call TriggerAddAction(t, function AR_Hit)
    call IssueTargetOrder(a, "attack", v)
endfunction

function AR_Count takes integer i returns nothing
    local string s = "PROBE count " + GetUnitName(ar_strip[i])
    set s = s + " positive-aura=" + I2S(UnitCountBuffsEx(ar_strip[i], true, false, false, false, false, true, false))
    set s = s + " negative-aura=" + I2S(UnitCountBuffsEx(ar_strip[i], false, true, false, false, false, true, false))
    set s = s + " positive=" + I2S(UnitCountBuffsEx(ar_strip[i], true, false, false, false, false, false, false))
    set s = s + " negative=" + I2S(UnitCountBuffsEx(ar_strip[i], false, true, false, false, false, false, false))
    set s = s + " magic=" + I2S(UnitCountBuffsEx(ar_strip[i], true, true, true, false, false, false, false))
    set s = s + " physical=" + I2S(UnitCountBuffsEx(ar_strip[i], true, true, false, true, false, false, false))
    call Preload(s)
endfunction

function AR_Strip takes nothing returns nothing
    local integer i = 0
    loop
        exitwhen i == 2
        set ar_u[ar_n] = ar_strip[i]
        if ar_tick == 8 then
            call AR_Count(i)
            call Preload("PROBE strip before " + GetUnitName(ar_strip[i]) + AR_Buffs(ar_n))
            call UnitRemoveBuffsEx(ar_strip[i], true, true, false, false, false, true, false)
        endif
        if ar_tick >= 8 and ar_tick <= 14 then
            call Preload("PROBE strip halfsec=" + I2S(ar_tick) + " " + GetUnitName(ar_strip[i]) + AR_Buffs(ar_n))
        endif
        set i = i + 1
    endloop
endfunction

function AR_Tick takes nothing returns nothing
    local integer i = 0
    set ar_tick = ar_tick + 1
    if ar_tick == 5 then
        loop
            exitwhen i == ar_n
            call Preload("PROBE buffs " + ar_name[i] + AR_Buffs(i))
            set i = i + 1
        endloop
    endif
    call AR_Strip()
    set i = ar_first
    loop
        exitwhen i == ar_last
        if ModuloInteger(ar_tick, 2) == 0 and (ar_tick <= 8 or ModuloInteger(ar_tick, 8) == 0) then
            call Preload("PROBE life " + ar_name[i] + " halfsec=" + I2S(ar_tick) + " life10=" + AR_Life(i) + AR_Buffs(i))
        endif
        set i = i + 1
    endloop
    if ar_tick == 32 then
        call Preload("PROBE done S end")
        call PreloadGenEnd("aura-recipient-rules.txt")
        call DestroyTimer(GetExpiredTimer())
    endif
endfunction

// Each change of an aura buff on the two units beside the eight carriers, in tenths of a second.
function AR_Beat takes nothing returns nothing
    local integer i = 0
    local integer b
    local string s
    set ar_beat = ar_beat + 1
    loop
        exitwhen i == 8
        if ar_beat == 10 then
            call UnitAddAbility(ar_carrier[i], ar_aura[i])
        elseif ar_beat == 53 then
            call UnitRemoveAbility(ar_carrier[i], ar_aura[i])
        endif
        set i = i + 1
    endloop
    set i = 0
    loop
        exitwhen i == 2
        set b = 0
        loop
            exitwhen b == 12
            set s = I2S(IntegerTertiaryOp(GetUnitAbilityLevel(ar_mate[i], ar_buff[b]) > 0, 1, 0))
            if s != ar_seen[i * 20 + b] then
                set ar_seen[i * 20 + b] = s
                call Preload("PROBE sched " + GetUnitName(ar_mate[i]) + " " + ar_word[b] + "=" + s + " tenths=" + I2S(ar_beat))
            endif
            set b = b + 1
        endloop
        set i = i + 1
    endloop
endfunction

function AR_Sched takes integer i, integer abil, real x, real y returns nothing
    set ar_aura[i] = abil
    set ar_carrier[i] = CreateUnit(Player(3), 'hfoo', x - 300.0 + 80.0 * i, y + 200.0, 270.0)
    call UnitAddAbility(ar_carrier[i], 'Avul')
endfunction

function AR_Word takes integer i, integer id, string word returns nothing
    set ar_buff[i] = id
    set ar_word[i] = word
endfunction

function AR_Plain takes string name, integer id, real x, real y returns nothing
    call AR_Make("plain-" + name, 2, id, x, y)
endfunction

function Probe_Start takes nothing returns nothing
    local group g = CreateGroup()
    local unit u
    call GroupEnumUnitsInRect(g, GetWorldBounds(), null)
    loop
        set u = FirstOfGroup(g)
        exitwhen u == null
        call GroupRemoveUnit(g, u)
        call RemoveUnit(u)
    endloop
    call DestroyGroup(g)
    call PreloadGenClear()
    call PreloadGenStart()
    call SetTimeOfDay(12.0)
    call SuspendTimeOfDay(true)
    call AR_Word(0, 'BHad', "BHad")
    call AR_Word(1, 'Basl', "Basl")
    call AR_Word(2, 'BEar', "BEar")
    call AR_Word(3, 'BOac', "BOac")
    call AR_Word(4, 'Bakb', "Bakb")
    call AR_Word(5, 'Babr', "Babr")
    call AR_Word(6, 'Boar', "Boar")
    call AR_Word(7, 'BOae', "BOae")
    call AR_Word(8, 'BUau', "BUau")
    call AR_Word(9, 'BUav', "BUav")
    call AR_Word(10, 'BEah', "BEah")
    call AR_Word(11, 'BHab', "BHab")
    call UnitAddAbility(AR_Make("reach-source", 0, 'hfoo', 4700.0, 3000.0), 'ACav')
    call AR_At("reach-footman", 0, 'hfoo', 4700.0, 3000.0, 905.0, 20.0)
    call AR_At("reach-footman", 0, 'hfoo', 4700.0, 3000.0, 929.0, 27.0)
    call AR_At("reach-footman", 0, 'hfoo', 4700.0, 3000.0, 933.0, 34.0)
    call AR_At("reach-abomination", 0, 'uabo', 4700.0, 3000.0, 946.0, 42.0)
    call AR_At("reach-abomination", 0, 'uabo', 4700.0, 3000.0, 950.0, 51.0)
    call UnitAddAbility(AR_Make("slow-source", 0, 'hfoo', 4700.0, -1500.0), 'Aasl')
    call AR_At("slow-footman", 1, 'hfoo', 4700.0, -1500.0, 595.0, 0.0)
    call AR_At("slow-footman", 1, 'hfoo', 4700.0, -1500.0, 629.0, 40.0)
    call AR_At("slow-footman", 1, 'hfoo', 4700.0, -1500.0, 633.0, 120.0)
    set ar_first = ar_n
    call AR_Blight("blight-aura", 1, -2750.0, -6200.0, true, false)
    call AR_Blight("blight-both", 2, -250.0, -6200.0, true, true)
    call AR_Blight("blight-ground", 3, 2250.0, -6200.0, false, true)
    call AR_Blight("blight-none", 0, 4700.0, -6200.0, false, false)
    call UnitAddAbility(AR_Make("undead-source", 0, 'hfoo', 2250.0, 3000.0), 'Aabr')
    call AR_Undead("crypt-fiend", 'ucry', 2350.0)
    call AR_Undead("burrowed-fiend", 'ucrm', 2450.0)
    call AR_Undead("zombie", 'nzom', 2550.0)
    call AR_Undead("skeleton", 'nske', 2650.0)
    call AR_Undead("dark-minion", 'ndr1', 2150.0)
    call AR_Undead("dreadlord", 'Udre', 2050.0)
    call AR_Undead("dark-ranger", 'Nbrn', 1950.0)
    call AR_Undead("statue", 'uobs', 1850.0)
    call AR_Undead("archer", 'earc', 1750.0)
    set ar_last = ar_n
    call UnitAddAbility(AR_Make("well-source", 1, 'hfoo', 4700.0, 3000.0), 'Aoar')
    call AR_Hurt(ar_u[ar_n - 1])
    call AR_At("well-footman", 1, 'hfoo', 4700.0, 3000.0, 495.0, 0.0)
    call AR_Hurt(ar_u[ar_n - 1])
    call AR_At("well-footman", 1, 'hfoo', 4700.0, 3000.0, 520.0, 60.0)
    call AR_Hurt(ar_u[ar_n - 1])
    call AR_At("well-footman", 1, 'hfoo', 4700.0, 3000.0, 529.0, 120.0)
    call AR_Hurt(ar_u[ar_n - 1])
    call AR_At("well-footman", 1, 'hfoo', 4700.0, 3000.0, 533.0, 180.0)
    call AR_Hurt(ar_u[ar_n - 1])
    call AR_At("well-footman", 1, 'hfoo', 4700.0, 3000.0, 545.0, 240.0)
    call AR_Hurt(ar_u[ar_n - 1])
    call UnitAddAbility(AR_Make("melee-source", 3, 'hfoo', 2250.0, 3200.0), 'A000')
    call AR_Make("melee-footman", 3, 'hfoo', 2350.0, 3200.0)
    call AR_Make("melee-rifleman", 3, 'hrif', 2450.0, 3200.0)
    call UnitAddAbility(AR_Make("ranged-source", 1, 'hfoo', 2250.0, 3300.0), 'A001')
    call AR_Make("ranged-footman", 1, 'hfoo', 2350.0, 3300.0)
    call AR_Make("ranged-rifleman", 1, 'hrif', 2450.0, 3300.0)
    call UnitAddAbility(AR_Make("plain-source", 2, 'hfoo', 2250.0, -1500.0), 'ACac')
    call AR_Plain("peasant", 'hpea', 2350.0, -1500.0)
    call AR_Plain("mortar", 'hmtm', 2450.0, -1500.0)
    call AR_Plain("sorceress", 'hsor', 2550.0, -1500.0)
    call AR_Plain("ward", 'ohwd', 2150.0, -1400.0)
    call AR_Plain("sentry", 'oeye', 2050.0, -1400.0)
    call AR_Plain("acolyte", 'uaco', 2150.0, -1600.0)
    call AR_Plain("guard-tower", 'hgtw', 2250.0, -1200.0)
    call AR_Plain("farm", 'hhou', 2250.0, -1800.0)
    call AR_Plain("obsidian", 'uobs', 2050.0, -1600.0)
    call AR_Make("plain-disarmed", 2, 'hfoo', 2450.0, -1300.0)
    call UnitRemoveAbility(ar_u[ar_n - 1], 'Aatk')
    call AR_Fight(0, 'A002', -250.0, -1500.0)
    call AR_Fight(1, 'Aakb', -250.0, -1100.0)
    call AR_Sched(0, 'ACav', -2750.0, 3000.0)
    call AR_Sched(1, 'ACac', -2750.0, 3000.0)
    call AR_Sched(2, 'Aakb', -2750.0, 3000.0)
    call AR_Sched(3, 'SCae', -2750.0, 3000.0)
    call AR_Sched(4, 'ACua', -2750.0, 3000.0)
    call AR_Sched(5, 'ACvp', -2750.0, 3000.0)
    call AR_Sched(6, 'ACah', -2750.0, 3000.0)
    call AR_Sched(7, 'ACba', -2750.0, 3000.0)
    set ar_mate[0] = CreateUnit(Player(3), 'hfoo', -2850.0, 3000.0, 270.0)
    set ar_mate[1] = CreateUnit(Player(3), 'hmpr', -2650.0, 3000.0, 270.0)
    set ar_strip[0] = CreateUnit(Player(2), 'hfoo', -250.0, 3000.0, 270.0)
    set ar_strip[1] = CreateUnit(Player(2), 'ugho', -250.0, 2900.0, 270.0)
    call UnitAddAbility(ar_strip[0], 'Avul')
    call UnitAddAbility(ar_strip[1], 'Avul')
    call SetWidgetLife(ar_strip[1], 50.0)
    call UnitAddAbility(AR_Make("strip-command", 2, 'hfoo', -150.0, 2900.0), 'ACac')
    call UnitAddAbility(AR_Make("strip-drums", 2, 'hfoo', -150.0, 2800.0), 'Aakb')
    call UnitAddAbility(AR_Make("strip-blight", 2, 'hfoo', -350.0, 2800.0), 'Aabr')
    call UnitAddAbility(AR_Make("strip-slow", 0, 'hfoo', -350.0, 2900.0), 'Aasl')
    call TimerStart(CreateTimer(), 0.1, true, function AR_Beat)
    call TimerStart(CreateTimer(), 0.5, true, function AR_Tick)
endfunction
