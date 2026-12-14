// PROBE (issue #1631): which friend a self-or-ally autocast picks in 1.29.2. Player 0's casters with their autocast on,
// one scene per spot, 2500 apart, all at once; player 1's Footmen attack whom each scene says. Scenes:
//   Frost Armor (a Lich that learned AUfu, frostarmoron):
//     f1  an idle own Footman 250 east
//     f2  that Footman attacked by an enemy
//     f3  the Lich attacked by an enemy, the idle Footman 250 east
//     f4  the Footman attacking a paused enemy 100 east of it
//     f5  two own Footmen attacked, 200 and 400 east
//     f6  an idle own Footman 150 east and an attacked one 400 east
//     f7  two own Footmen attacked, 200 and 400 east, the nearer one's enemy starting 300 further off
//   Inner Fire (a Priest with Priest Master Training, innerfireon, healoff):
//     i1  an idle own Footman 250 east
//     i2  the Footman attacking a paused enemy
//     i3  the Footman attacked, its attack removed (it cannot fight back)
//     i4  the Priest attacked, the idle Footman 250 east
//     i5  the Priest alone beside a paused enemy 150 east (it attacks it)
//     i6  the Priest without an attack; an own Footman made first 400 off, one made next 283 off, each attacking a
//         paused enemy beside it
//     i7  the same with the first-made Footman the nearer
//     i8  the same with three Footmen, 300, 335 and 541 off, made in that order
//     f8  as f7 with the farther one's enemy starting further off, so the nearer is hit first
//     f9  an enemy Grunt attacking the Footman; f10 an enemy Rifleman from 400 off it
//     i9  the attackless Priest facing east, one Footman attacking 250 west of it (behind it); i10 250 north; i12
//         250 off at 120 degrees
//     i11 the Priest facing west, one Footman attacking 250 east of it and one 300 west
//   h3  the Heal Priest facing east, Footmen at 100/420 life 150 north and 300 east of it
// Scenes stand on rows y = -4000, -1000, 2000, 5000 and 8000 from x = -6000 by 2500, and at x = 6500.
// Also "PROBE ATK victim attacker T" (EVENT_PLAYER_UNIT_ATTACKED, an attack on player 0's unit begins) and
// "PROBE ORDER caster order target T" (each target order issued to player 0's units).
//   Heal (a Priest, Heal on by default; paused own Footmen):
//     h1  one at 150 with 300/420 life, one at 300 with 100/420
//     h2  the Priest at 150/290, a Footman at 200 with 300/420
// Logged: "PROBE CAST scene caster ability target T", T in hundredths of a second from creation, for 12 s.
// Run: tools/oww.py parity tools/parity/probes/autocast-friend-pick.j --record
// globals
//     string array fp_name
//     integer fp_count = 0
//     timer fp_clock = null
// endglobals

function Fp_Tag takes unit u, string name returns unit
    set fp_count = fp_count + 1
    set fp_name[fp_count] = name
    call SetUnitUserData(u, fp_count)
    return u
endfunction

function Fp_Unit takes integer p, integer id, real x, real y, string name returns unit
    return Fp_Tag(CreateUnit(Player(p), id, x, y, 0.0), name)
endfunction

function Fp_Effect takes nothing returns nothing
    local string target = "none"
    if GetSpellTargetUnit() != null then
        set target = fp_name[GetUnitUserData(GetSpellTargetUnit())]
    endif
    call Preload("PROBE CAST " + fp_name[GetUnitUserData(GetTriggerUnit())] + " " + I2S(GetSpellAbilityId()) + " " + target + " " + I2S(R2I(TimerGetElapsed(fp_clock) * 100.0 + 0.5)))
endfunction

function Fp_Now takes nothing returns string
    return I2S(R2I(TimerGetElapsed(fp_clock) * 100.0 + 0.5))
endfunction

function Fp_Attacked takes nothing returns nothing
    call Preload("PROBE ATK " + fp_name[GetUnitUserData(GetTriggerUnit())] + " " + fp_name[GetUnitUserData(GetAttacker())] + " " + Fp_Now())
endfunction

function Fp_Order takes nothing returns nothing
    call Preload("PROBE ORDER " + fp_name[GetUnitUserData(GetTriggerUnit())] + " " + I2S(GetIssuedOrderId()) + " " + fp_name[GetUnitUserData(GetOrderTargetUnit())] + " " + Fp_Now())
endfunction

function Fp_Attack takes real x, real y, unit victim, string name returns nothing
    call IssueTargetOrder(Fp_Unit(1, 'hfoo', x, y, name), "attack", victim)
endfunction

function Fp_Lich takes string s, real x, real y returns unit
    local unit u = Fp_Unit(0, 'Ulic', x, y, s + ".lich")
    call SelectHeroSkill(u, 'AUfu')
    call SetUnitState(u, UNIT_STATE_MANA, GetUnitState(u, UNIT_STATE_MAX_MANA))
    call IssueImmediateOrder(u, "frostarmoron")
    return u
endfunction

function Fp_Priest takes string s, real x, real y, boolean inner returns unit
    local unit u = Fp_Unit(0, 'hmpr', x, y, s + ".priest")
    call SetUnitState(u, UNIT_STATE_MANA, GetUnitState(u, UNIT_STATE_MAX_MANA))
    if inner then
        call IssueImmediateOrder(u, "healoff")
        call IssueImmediateOrder(u, "innerfireon")
    endif
    return u
endfunction

function Fp_Paused takes integer p, real x, real y, string name, real life returns unit
    local unit u = Fp_Unit(p, 'hfoo', x, y, name)
    call PauseUnit(u, true)
    if life > 0.0 then
        call SetWidgetLife(u, life)
    endif
    return u
endfunction

// An Inner Fire Priest without an attack, made facing `face`, and one own Footman at (dx, dy) from it attacking a
// paused enemy 100 further out.
function Fp_Facing takes string s, real x, real y, real face, real dx, real dy returns unit
    local unit u = Fp_Tag(CreateUnit(Player(0), 'hmpr', x, y, face), s + ".priest")
    call SetUnitState(u, UNIT_STATE_MANA, GetUnitState(u, UNIT_STATE_MAX_MANA))
    call IssueImmediateOrder(u, "healoff")
    call IssueImmediateOrder(u, "innerfireon")
    call UnitRemoveAbility(u, 'Aatk')
    call Fp_Unit(0, 'hfoo', x + dx, y + dy, s + ".foot")
    call Fp_Paused(1, x + dx * 1.4, y + dy * 1.4, s + ".enemy", 0.0)
    return u
endfunction

function Fp_Done takes nothing returns nothing
    call Preload("PROBE done S end")
    call PreloadGenEnd("autocast-friend-pick.txt")
endfunction

function Fp_Clear takes nothing returns nothing
    call RemoveDestructable(GetEnumDestructable())
endfunction

function Probe_Start takes nothing returns nothing
    local trigger t = CreateTrigger()
    local unit u
    local unit v
    local real x
    local real y
    call PreloadGenClear()
    call PreloadGenStart()
    call SetPlayerTechResearched(Player(0), 'Rhpt', 2)
    call EnumDestructablesInRect(GetWorldBounds(), null, function Fp_Clear)
    call TriggerRegisterPlayerUnitEvent(t, Player(0), EVENT_PLAYER_UNIT_SPELL_EFFECT, null)
    call TriggerAddAction(t, function Fp_Effect)
    set t = CreateTrigger()
    call TriggerRegisterPlayerUnitEvent(t, Player(0), EVENT_PLAYER_UNIT_ATTACKED, null)
    call TriggerRegisterPlayerUnitEvent(t, Player(1), EVENT_PLAYER_UNIT_ATTACKED, null)
    call TriggerAddAction(t, function Fp_Attacked)
    set t = CreateTrigger()
    call TriggerRegisterPlayerUnitEvent(t, Player(0), EVENT_PLAYER_UNIT_ISSUED_TARGET_ORDER, null)
    call TriggerAddAction(t, function Fp_Order)
    set fp_clock = CreateTimer()
    call TimerStart(fp_clock, 1000.0, false, null)
    // f1 .. f6 on the row y = -4000
    set y = -4000.0
    set x = -6000.0
    call Fp_Lich("f1", x, y)
    call Fp_Unit(0, 'hfoo', x + 250.0, y, "f1.foot")
    set x = -3500.0
    call Fp_Lich("f2", x, y)
    call Fp_Attack(x + 350.0, y, Fp_Unit(0, 'hfoo', x + 250.0, y, "f2.foot"), "f2.enemy")
    set x = -1000.0
    set u = Fp_Lich("f3", x, y)
    call Fp_Unit(0, 'hfoo', x + 250.0, y, "f3.foot")
    call Fp_Attack(x - 100.0, y, u, "f3.enemy")
    set x = 1500.0
    call Fp_Lich("f4", x, y)
    call Fp_Unit(0, 'hfoo', x + 250.0, y, "f4.foot")
    call Fp_Paused(1, x + 350.0, y, "f4.enemy", 0.0)
    set x = 4000.0
    call Fp_Lich("f5", x, y)
    call Fp_Attack(x + 200.0, y + 100.0, Fp_Unit(0, 'hfoo', x + 200.0, y, "f5.near"), "f5.enemy1")
    call Fp_Attack(x + 400.0, y + 100.0, Fp_Unit(0, 'hfoo', x + 400.0, y, "f5.far"), "f5.enemy2")
    // f6 and the Inner Fire scenes on the row y = -1000
    set y = -1000.0
    set x = -6000.0
    call Fp_Lich("f6", x, y)
    call Fp_Unit(0, 'hfoo', x + 150.0, y, "f6.idle")
    call Fp_Attack(x + 400.0, y + 100.0, Fp_Unit(0, 'hfoo', x + 400.0, y, "f6.hit"), "f6.enemy")
    set x = -3500.0
    call Fp_Priest("i1", x, y, true)
    call Fp_Unit(0, 'hfoo', x + 250.0, y, "i1.foot")
    set x = -1000.0
    call Fp_Priest("i2", x, y, true)
    call Fp_Unit(0, 'hfoo', x + 250.0, y, "i2.foot")
    call Fp_Paused(1, x + 350.0, y, "i2.enemy", 0.0)
    set x = 1500.0
    call Fp_Priest("i3", x, y, true)
    set v = Fp_Unit(0, 'hfoo', x + 250.0, y, "i3.foot")
    call UnitRemoveAbility(v, 'Aatk')
    call Fp_Attack(x + 350.0, y, v, "i3.enemy")
    set x = 4000.0
    set u = Fp_Priest("i4", x, y, true)
    call Fp_Unit(0, 'hfoo', x + 250.0, y, "i4.foot")
    call Fp_Attack(x - 100.0, y, u, "i4.enemy")
    // i5 and the Heal scenes on the row y = 2000
    set y = 2000.0
    set x = -6000.0
    call Fp_Priest("i5", x, y, true)
    call Fp_Paused(1, x + 150.0, y, "i5.enemy", 0.0)
    set x = -3500.0
    call Fp_Priest("h1", x, y, false)
    call Fp_Paused(0, x + 150.0, y, "h1.near", 300.0)
    call Fp_Paused(0, x + 300.0, y, "h1.far", 100.0)
    set x = -1000.0
    set u = Fp_Priest("h2", x, y, false)
    call SetWidgetLife(u, 150.0)
    call Fp_Paused(0, x + 200.0, y, "h2.foot", 300.0)
    // f7, i6 and i7 on the row y = 5000
    set y = 5000.0
    set x = -6000.0
    call Fp_Lich("f7", x, y)
    call Fp_Attack(x + 500.0, y + 300.0, Fp_Unit(0, 'hfoo', x + 200.0, y, "f7.near"), "f7.enemy1")
    call Fp_Attack(x + 400.0, y + 60.0, Fp_Unit(0, 'hfoo', x + 400.0, y, "f7.far"), "f7.enemy2")
    set x = -3500.0
    set u = Fp_Priest("i6", x, y, true)
    call UnitRemoveAbility(u, 'Aatk')
    call Fp_Unit(0, 'hfoo', x + 400.0, y, "i6.old")
    call Fp_Paused(1, x + 400.0, y + 100.0, "i6.enemy1", 0.0)
    call Fp_Unit(0, 'hfoo', x + 200.0, y - 200.0, "i6.new")
    call Fp_Paused(1, x + 200.0, y - 300.0, "i6.enemy2", 0.0)
    set x = -1000.0
    set u = Fp_Priest("i7", x, y, true)
    call UnitRemoveAbility(u, 'Aatk')
    call Fp_Unit(0, 'hfoo', x + 200.0, y - 200.0, "i7.old")
    call Fp_Paused(1, x + 200.0, y - 300.0, "i7.enemy1", 0.0)
    call Fp_Unit(0, 'hfoo', x + 400.0, y, "i7.new")
    call Fp_Paused(1, x + 400.0, y + 100.0, "i7.enemy2", 0.0)
    set x = 1500.0
    call Fp_Lich("f8", x, y)
    call Fp_Attack(x + 200.0, y + 60.0, Fp_Unit(0, 'hfoo', x + 200.0, y, "f8.near"), "f8.enemy1")
    call Fp_Attack(x + 700.0, y + 300.0, Fp_Unit(0, 'hfoo', x + 400.0, y, "f8.far"), "f8.enemy2")
    set x = 4000.0
    set u = Fp_Priest("i8", x, y, true)
    call UnitRemoveAbility(u, 'Aatk')
    call Fp_Unit(0, 'hfoo', x + 300.0, y, "i8.d300")
    call Fp_Paused(1, x + 300.0, y + 100.0, "i8.enemy1", 0.0)
    call Fp_Unit(0, 'hfoo', x + 150.0, y - 300.0, "i8.d335")
    call Fp_Paused(1, x + 150.0, y - 400.0, "i8.enemy2", 0.0)
    call Fp_Unit(0, 'hfoo', x + 450.0, y + 300.0, "i8.d541")
    call Fp_Paused(1, x + 450.0, y + 400.0, "i8.enemy3", 0.0)
    // f9, f10, i9, i10, i11 on the row y = 8000, h3 at (6500, -4000)
    set y = 8000.0
    set x = -3500.0
    call Fp_Lich("f10", x, y)
    call IssueTargetOrder(Fp_Unit(1, 'hrif', x + 650.0, y, "f10.rifle"), "attack", Fp_Unit(0, 'hfoo', x + 250.0, y, "f10.foot"))
    set x = 1500.0
    call Fp_Facing("i10", x, y, 0.0, 0.0, 250.0)
    set x = 4000.0
    set u = Fp_Facing("i11", x, y, 180.0, 250.0, 0.0)
    call Fp_Unit(0, 'hfoo', x - 300.0, y, "i11.west")
    call Fp_Paused(1, x - 300.0, y + 100.0, "i11.enemy2", 0.0)
    set x = 6500.0
    set y = -4000.0
    call Fp_Priest("h3", x, y, false)
    call Fp_Paused(0, x, y + 150.0, "h3.north", 100.0)
    call Fp_Paused(0, x + 300.0, y, "h3.east", 100.0)
    set y = -1000.0
    call Fp_Facing("i9", x, y, 0.0, -250.0, 0.0)
    set y = 2000.0
    call Fp_Facing("i12", x, y, 0.0, -125.0, 216.5)
    set y = 5000.0
    call Fp_Lich("f9", x, y)
    call IssueTargetOrder(Fp_Unit(1, 'ogru', x + 350.0, y, "f9.grunt"), "attack", Fp_Unit(0, 'hfoo', x + 250.0, y, "f9.foot"))
    call TimerStart(CreateTimer(), 12.0, false, function Fp_Done)
endfunction
