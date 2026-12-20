// SCENE for input-probe.py (#3239): where a dead Hero's revive button goes on a producer's card, and which buttons a
// full card drops (docs/games/warcraft-3/command-card-layout.md#card-order).
// Every building is the Barracks with lists of its own. o000-o003, R000, R001, A000 and A001 all name cell 0,0.
// The map, with B standing for "-obj", M for the folder of War3.mpq and War3x.mpq:
//   maptool -objects ss-plain.w3x -data M/War3.mpq -data M/War3x.mpq
//     -new hbar (12 times) -new ogru -new ohun -new ostr -new ofrt -new Rome -new Rhar -new ACbh -new ACce
//     B each of o000 o001 o002 o003 .ubpx=0 .ubpy=0, R000 R001 .gbpx=0 .gbpy=0, A000 A001 .abpx=0 .abpy=0
//     h000, a custom map's barracks: B h000.utra= B h000.ures=Rhan,Rhme,Rhar B h000.uupt=htow,hbla,hkee,hcas
//       B h000.uabi=Adts,ACnr,ACav,ARal B h000.urev=1
//     h001, trains only: B h001.utra=hfoo,hrif,hkni,hmpr,hsor,hspt,hmtm,hgry,hdhw,hgyr,hmtt B h001.ures=
//       B h001.uabi=ARal B h001.urev=1
//     h002, researches only: B h002.utra= B h002.ures=Rhde,Rhan,Rhri,Rhme,Rhar,Rhra,Rhla,Rhac,Rhgb,Rhlh,Rhpm,Rhst
//       B h002.uabi= B h002.urev=1
//     h003, some of each: B h003.utra=hfoo,hrif,hkni,hpea B h003.ures=Rhde,Rhan,Rhri,Rhme
//       B h003.uabi=Adts,ACnr,ACav,ARal B h003.urev=1
//     h004, the same without Revives Dead Heroes: h003's lists, B h004.urev=0
//     h005, nothing but that: B h005.utra= B h005.ures= B h005.uabi= B h005.urev=1
//     h006, all on one cell: B h006.utra=o000,o001 B h006.ures=R000,R001 B h006.uupt=o002,o003
//       B h006.uabi=A000,A001,ARal B h006.urev=1
//     h007, reversed: B h007.utra=o001,o000 B h007.ures=R001,R000 B h007.uupt=o003,o002
//       B h007.uabi=ARal,A001,A000 B h007.urev=1
//     h008, h006 with B h008.uabi=ARal,A000,A001     h009, h006 with B h009.uabi=A000,A001
//     h00A, auras: B h00A.utra= B h00A.ures= B h00A.uabi=ACav,ACba,ACah,ACat,ACua,ACvp,ACac,Aakb
//     h00B, other passives: B h00B.utra= B h00B.ures= B h00B.uabi=ACbh,ACce,ACes,AOae,ACpv,ACct
//     -save revive-card.w3x
// Six Heroes live from the start, made in the order Paladin, Mountain King, Archmage, Blademaster, Far Seer, Chieftain.
//   s1 - s12   h000 - h00B is made and selected; each stage removes the building of the one before
//   s13, s14   an Altar of Kings; a Tavern with a Footman beside it
//   s20        the Mountain King dies                 s21  the Blademaster, then the Paladin    s22  the Archmage
//   s23        ReviveHero brings the Mountain King back                                        s24  the Blademaster is removed
//   s25        h007 is made and not selected          s26  all six die in one frame
//   s29        nothing; an order right after a building with work in hand was refused without it
//   s30 + n    as s n, and its first research starts (Rhde, Rhme or R000)
//   s50 + n    as s n, and it revives the Mountain King
//   s70 + n    as s n, and it trains a Footman or o000
// globals
//     unit array rc_hero
//     real rc_x = 0.0
//     real rc_y = 0.0
// endglobals

function RC_Say takes string what, boolean ok returns nothing
    if ok then
        call IP_Row(what + " taken")
    else
        call IP_Row(what + " refused")
    endif
endfunction

function RC_Building takes integer n returns unit
    local unit u
    if n == 13 then
        set u = IP_Make(Player(0), 'halt', rc_x, rc_y, "altar")
    elseif n == 14 then
        set u = IP_Make(Player(0), 'hfoo', rc_x - 250.0, rc_y, "patron")
        set u = IP_Make(Player(PLAYER_NEUTRAL_PASSIVE), 'ntav', rc_x, rc_y, "tavern")
    elseif n > 10 then
        set u = IP_Make(Player(0), 'h00A' + n - 11, rc_x, rc_y, "b" + I2S(n))
    else
        set u = IP_Make(Player(0), 'h000' + n - 1, rc_x, rc_y, "b" + I2S(n))
    endif
    call SelectUnit(u, true)
    return u
endfunction

function RC_Heroes takes integer n returns nothing
    local integer i = 0
    if n == 20 then
        call KillUnit(rc_hero[1])
    elseif n == 21 then
        call KillUnit(rc_hero[3])
        call TriggerSleepAction(1.0)
        call KillUnit(rc_hero[0])
    elseif n == 22 then
        call KillUnit(rc_hero[2])
    elseif n == 23 then
        call RC_Say("ReviveHero", ReviveHero(rc_hero[1], rc_x - 450.0, rc_y - 150.0, false))
    elseif n == 24 then
        call RemoveUnit(rc_hero[3])
    elseif n == 25 then
        call CreateUnit(Player(0), 'h007', rc_x, rc_y - 700.0, 270.0)
    elseif n == 26 then
        loop
            call KillUnit(rc_hero[i])
            set i = i + 1
            exitwhen i == 6
        endloop
    endif
endfunction

function Scene_Stage takes nothing returns nothing
    local integer n = ip_stage
    local unit u
    if n < 20 then
        call RC_Building(n)
    elseif n < 30 then
        call RC_Heroes(n)
    elseif n < 50 then
        set u = RC_Building(n - 30)
        call RC_Say("research", IssueImmediateOrderById(u, 'Rhde') or IssueImmediateOrderById(u, 'Rhme') or IssueImmediateOrderById(u, 'R000'))
    elseif n < 70 then
        set u = RC_Building(n - 50)
        call RC_Say("revive", IssueTargetOrderById(u, 852039, rc_hero[1]))
    else
        set u = RC_Building(n - 70)
        call RC_Say("unit", IssueImmediateOrderById(u, 'hfoo') or IssueImmediateOrderById(u, 'o000'))
    endif
endfunction

function Probe_Start takes nothing returns nothing
    call IP_Clean()
    set rc_x = GetStartLocationX(0)
    set rc_y = GetStartLocationY(0)
    call SetTimeOfDay(12.0)
    call SuspendTimeOfDay(true)
    call SetPlayerState(Player(0), PLAYER_STATE_RESOURCE_GOLD, 5000)
    call SetPlayerState(Player(0), PLAYER_STATE_RESOURCE_LUMBER, 5000)
    call SetPlayerState(Player(0), PLAYER_STATE_RESOURCE_FOOD_CAP, 100)
    set rc_hero[0] = CreateUnit(Player(0), 'Hpal', rc_x - 450.0, rc_y + 100.0, 270.0)
    set rc_hero[1] = CreateUnit(Player(0), 'Hmkg', rc_x - 450.0, rc_y - 150.0, 270.0)
    set rc_hero[2] = CreateUnit(Player(0), 'Hamg', rc_x + 450.0, rc_y + 100.0, 270.0)
    set rc_hero[3] = CreateUnit(Player(0), 'Obla', rc_x + 450.0, rc_y - 150.0, 270.0)
    set rc_hero[4] = CreateUnit(Player(0), 'Ofar', rc_x - 450.0, rc_y + 350.0, 270.0)
    set rc_hero[5] = CreateUnit(Player(0), 'Otch', rc_x + 450.0, rc_y + 350.0, 270.0)
    call SetHeroLevel(rc_hero[0], 3, false)
    call SetCameraPosition(rc_x, rc_y)
    call IP_Begin(160.0)
endfunction
