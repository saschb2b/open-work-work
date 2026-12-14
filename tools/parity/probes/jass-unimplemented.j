//===========================================================================
// PROBE (JASS discovery): natives that 1.29.2's common.j declares and games/warcraft-3 registers nowhere (ability, item, effect, unit, order, owner, sound and tournament natives, 9 groups).
// Each call runs in its own ExecuteFunc thread, in groups with one file each. On our engine a call logs
// "unimplemented native: <name>" to build/logs/parity-game.log and ends its thread (list them with
// `grep "unimplemented native" build/logs/parity-game.log`). On retail the game process stopped answering inside one of
// these groups (no file written), so retail's values are known only for the Blz natives measured by jass-blz.j.
// Run: python3 tools/parity/probes/jass-multi.py tools/parity/probes/jass-unimplemented.j build/jass/jass-unimplemented - 200
//===========================================================================
// globals
//     unit probe_f = null
//     unit probe_h = null
//     item probe_i = null
//     effect probe_e = null
//     sound probe_s = null
// endglobals
function Probe_P takes string s returns nothing
    call Preload("PROBE " + s)
endfunction
function B takes boolean b returns integer
    if b then
        return 1
    endif
    return 0
endfunction
function Probe_T0 takes nothing returns nothing
    call Probe_P("GetTournamentFinishSoonTimeRemaining begin")
    call Probe_P("v=" + R2S(GetTournamentFinishSoonTimeRemaining()))
endfunction
function Probe_T1 takes nothing returns nothing
    call Probe_P("GetTournamentFinishNowRule begin")
    call Probe_P("v=" + I2S(GetTournamentFinishNowRule()))
endfunction
function Probe_T2 takes nothing returns nothing
    call Probe_P("GetTournamentFinishNowPlayer begin")
    call Probe_P("v=" + I2S(GetPlayerId(GetTournamentFinishNowPlayer())))
endfunction
function Probe_T3 takes nothing returns nothing
    call Probe_P("GetTournamentScore begin")
    call Probe_P("v=" + I2S(GetTournamentScore(Player(0))))
endfunction
function Probe_T4 takes nothing returns nothing
    call Probe_P("IsItemIdPowerup begin")
    call Probe_P("v=" + I2S(B(IsItemIdPowerup('manh'))))
endfunction
function Probe_T5 takes nothing returns nothing
    call Probe_P("IsItemIdPawnable begin")
    call Probe_P("v=" + I2S(B(IsItemIdPawnable('ratc'))))
endfunction
function Probe_T6 takes nothing returns nothing
    call Probe_P("DecUnitAbilityLevel begin")
    call Probe_P("v=" + I2S(DecUnitAbilityLevel(probe_h, 'AHbz')))
endfunction
function Probe_T7 takes nothing returns nothing
    call Probe_P("UnitDropItemSlot begin")
    call Probe_P("v=" + I2S(B(UnitDropItemSlot(probe_h, UnitItemInSlot(probe_h, 0), 1))))
endfunction
function Probe_T8 takes nothing returns nothing
    call Probe_P("UnitHasBuffsEx begin")
    call Probe_P("v=" + I2S(B(UnitHasBuffsEx(probe_h, true, true, true, true, true, true, true))))
endfunction
function Probe_T9 takes nothing returns nothing
    call Probe_P("IssueInstantPointOrder begin")
    call Probe_P("v=" + I2S(B(IssueInstantPointOrder(probe_f, "move", 1.0, 2.0, probe_h))))
endfunction
function Probe_T10 takes nothing returns nothing
    call Probe_P("IssueInstantPointOrderById begin")
    call Probe_P("v=" + I2S(B(IssueInstantPointOrderById(probe_f, 851986, 1.0, 2.0, probe_h))))
endfunction
function Probe_T11 takes nothing returns nothing
    call Probe_P("SetPlayerUnitsOwner begin")
    call SetPlayerUnitsOwner(Player(0), Player(1)) call Probe_P("v=ok")
endfunction
function Probe_T12 takes nothing returns nothing
    call Probe_P("SetTextTagSuspended begin")
    call SetTextTagSuspended(CreateTextTag(), true) call Probe_P("v=ok")
endfunction
function Probe_T13 takes nothing returns nothing
    call Probe_P("TimerDialogSetRealTimeRemaining begin")
    call TimerDialogSetRealTimeRemaining(CreateTimerDialog(CreateTimer()), 5.0) call Probe_P("v=ok")
endfunction
function Probe_T14 takes nothing returns nothing
    call Probe_P("GetAbilitySound begin")
    call Probe_P("v=" + I2S(GetAbilitySound("x", SOUND_TYPE_EFFECT)))
endfunction
function Probe_T15 takes nothing returns nothing
    call Probe_P("PreloadStart begin")
    call PreloadStart() call Probe_P("v=ok")
endfunction
function Probe_T16 takes nothing returns nothing
    call Probe_P("BlzSetAbilityActivatedTooltip begin")
    call BlzSetAbilityActivatedTooltip('AHbz', "x", 1) call Probe_P("v=ok")
endfunction
function Probe_T17 takes nothing returns nothing
    call Probe_P("BlzSetAbilityActivatedExtendedTooltip begin")
    call BlzSetAbilityActivatedExtendedTooltip('AHbz', "x", 1) call Probe_P("v=ok")
endfunction
function Probe_T18 takes nothing returns nothing
    call Probe_P("BlzSetAbilityResearchTooltip begin")
    call BlzSetAbilityResearchTooltip('AHbz', "x", 1) call Probe_P("v=ok")
endfunction
function Probe_T19 takes nothing returns nothing
    call Probe_P("BlzSetAbilityResearchExtendedTooltip begin")
    call BlzSetAbilityResearchExtendedTooltip('AHbz', "x", 1) call Probe_P("v=ok")
endfunction
function Probe_T20 takes nothing returns nothing
    call Probe_P("BlzSetAbilityIcon begin")
    call BlzSetAbilityIcon('AHbz', "x.blp") call Probe_P("v=ok")
endfunction
function Probe_T21 takes nothing returns nothing
    call Probe_P("BlzSetAbilityActivatedIcon begin")
    call BlzSetAbilityActivatedIcon('AHbz', "x.blp") call Probe_P("v=ok")
endfunction
function Probe_T22 takes nothing returns nothing
    call Probe_P("BlzGetAbilityActivatedIcon begin")
    call Probe_P("v=" + BlzGetAbilityActivatedIcon('AHbz'))
endfunction
function Probe_T23 takes nothing returns nothing
    call Probe_P("BlzSetAbilityPosX begin")
    call BlzSetAbilityPosX('AHbz', 1) call Probe_P("v=ok")
endfunction
function Probe_T24 takes nothing returns nothing
    call Probe_P("BlzSetAbilityPosY begin")
    call BlzSetAbilityPosY('AHbz', 1) call Probe_P("v=ok")
endfunction
function Probe_T25 takes nothing returns nothing
    call Probe_P("BlzGetAbilityActivatedPosX begin")
    call Probe_P("v=" + I2S(BlzGetAbilityActivatedPosX('AHbz')))
endfunction
function Probe_T26 takes nothing returns nothing
    call Probe_P("BlzGetAbilityActivatedPosY begin")
    call Probe_P("v=" + I2S(BlzGetAbilityActivatedPosY('AHbz')))
endfunction
function Probe_T27 takes nothing returns nothing
    call Probe_P("BlzSetAbilityActivatedPosX begin")
    call BlzSetAbilityActivatedPosX('AHbz', 1) call Probe_P("v=ok")
endfunction
function Probe_T28 takes nothing returns nothing
    call Probe_P("BlzSetAbilityActivatedPosY begin")
    call BlzSetAbilityActivatedPosY('AHbz', 1) call Probe_P("v=ok")
endfunction
function Probe_T29 takes nothing returns nothing
    call Probe_P("BlzDeleteHeroAbility begin")
    call BlzDeleteHeroAbility(probe_h, 'AHbz') call Probe_P("v=ok")
endfunction
function Probe_T30 takes nothing returns nothing
    call Probe_P("BlzSetItemDescription begin")
    call BlzSetItemDescription(probe_i, "x") call Probe_P("v=ok")
endfunction
function Probe_T31 takes nothing returns nothing
    call Probe_P("BlzGetItemDescription begin")
    call Probe_P("v=" + BlzGetItemDescription(probe_i))
endfunction
function Probe_T32 takes nothing returns nothing
    call Probe_P("BlzSetItemTooltip begin")
    call BlzSetItemTooltip(probe_i, "x") call Probe_P("v=ok")
endfunction
function Probe_T33 takes nothing returns nothing
    call Probe_P("BlzGetItemTooltip begin")
    call Probe_P("v=" + BlzGetItemTooltip(probe_i))
endfunction
function Probe_T34 takes nothing returns nothing
    call Probe_P("BlzSetItemIconPath begin")
    call BlzSetItemIconPath(probe_i, "x.blp") call Probe_P("v=ok")
endfunction
function Probe_T35 takes nothing returns nothing
    call Probe_P("BlzGetItemIconPath begin")
    call Probe_P("v=" + BlzGetItemIconPath(probe_i))
endfunction
function Probe_T36 takes nothing returns nothing
    call Probe_P("BlzSetSpecialEffectTime begin")
    call BlzSetSpecialEffectTime(probe_e, 0.5) call Probe_P("v=ok")
endfunction
function Probe_T37 takes nothing returns nothing
    call Probe_P("BlzSetSpecialEffectPitch begin")
    call BlzSetSpecialEffectPitch(probe_e, 0.5) call Probe_P("v=ok")
endfunction
function Probe_T38 takes nothing returns nothing
    call Probe_P("BlzSetSpecialEffectRoll begin")
    call BlzSetSpecialEffectRoll(probe_e, 0.5) call Probe_P("v=ok")
endfunction
function Probe_T39 takes nothing returns nothing
    call Probe_P("BlzSetSpecialEffectPositionLoc begin")
    call BlzSetSpecialEffectPositionLoc(probe_e, Location(1.0, 2.0)) call Probe_P("v=ok")
endfunction
function Probe_T40 takes nothing returns nothing
    call Probe_P("BlzUnitCancelTimedLife begin")
    call BlzUnitCancelTimedLife(probe_f) call Probe_P("v=ok")
endfunction
function Probe_T41 takes nothing returns nothing
    call Probe_P("BlzIsUnitSelectable begin")
    call Probe_P("v=" + I2S(B(BlzIsUnitSelectable(probe_f))))
endfunction
function Probe_T42 takes nothing returns nothing
    call Probe_P("BlzUnitInterruptAttack begin")
    call BlzUnitInterruptAttack(probe_f) call Probe_P("v=ok")
endfunction
function Probe_T43 takes nothing returns nothing
    call Probe_P("BlzGetLocalUnitZ begin")
    call Probe_P("v=" + R2S(BlzGetLocalUnitZ(probe_f)))
endfunction
function Probe_T44 takes nothing returns nothing
    call Probe_P("BlzGetTriggerPlayerMouseX begin")
    call Probe_P("v=" + R2S(BlzGetTriggerPlayerMouseX()))
endfunction
function Probe_T45 takes nothing returns nothing
    call Probe_P("BlzGetTriggerPlayerMouseY begin")
    call Probe_P("v=" + R2S(BlzGetTriggerPlayerMouseY()))
endfunction
function Probe_T46 takes nothing returns nothing
    call Probe_P("BlzGetTriggerPlayerMousePosition begin")
    call Probe_P("v=" + I2S(B(BlzGetTriggerPlayerMousePosition() == null)))
endfunction
function Probe_T47 takes nothing returns nothing
    call Probe_P("SetSoundPlayPosition begin")
    call SetSoundPlayPosition(probe_s, 100) call Probe_P("v=ok")
endfunction
function Probe_Run takes nothing returns nothing
    set probe_f = CreateUnit(Player(0), 'hfoo', 1000.0, -3000.0, 0.0)
    set probe_h = CreateUnit(Player(0), 'Hamg', 1200.0, -3000.0, 0.0)
    set probe_i = CreateItem('ratc', 0.0, 0.0)
    set probe_e = AddSpecialEffect("Abilities\\Spells\\Human\\HolyBolt\\HolyBoltSpecialArt.mdl", 100.0, 200.0)
    set probe_s = CreateSound("x.wav", false, false, false, 0, 0, "DefaultEAXON")
    call PreloadGenClear()
    call PreloadGenStart()
    call ExecuteFunc("Probe_T16")
    call ExecuteFunc("Probe_T17")
    call ExecuteFunc("Probe_T18")
    call ExecuteFunc("Probe_T19")
    call ExecuteFunc("Probe_T20")
    call ExecuteFunc("Probe_T21")
    call ExecuteFunc("Probe_T22")
    call ExecuteFunc("Probe_T23")
    call ExecuteFunc("Probe_T24")
    call ExecuteFunc("Probe_T25")
    call ExecuteFunc("Probe_T26")
    call ExecuteFunc("Probe_T27")
    call ExecuteFunc("Probe_T28")
    call ExecuteFunc("Probe_T29")
    call Probe_P("g1 done S end")
    call PreloadGenEnd("jass-unimplemented-g1.txt")
    call PreloadGenClear()
    call PreloadGenStart()
    call ExecuteFunc("Probe_T30")
    call ExecuteFunc("Probe_T31")
    call ExecuteFunc("Probe_T32")
    call ExecuteFunc("Probe_T33")
    call ExecuteFunc("Probe_T34")
    call ExecuteFunc("Probe_T35")
    call Probe_P("g2 done S end")
    call PreloadGenEnd("jass-unimplemented-g2.txt")
    call PreloadGenClear()
    call PreloadGenStart()
    call ExecuteFunc("Probe_T36")
    call ExecuteFunc("Probe_T37")
    call ExecuteFunc("Probe_T38")
    call ExecuteFunc("Probe_T39")
    call ExecuteFunc("Probe_T40")
    call ExecuteFunc("Probe_T41")
    call ExecuteFunc("Probe_T42")
    call ExecuteFunc("Probe_T43")
    call ExecuteFunc("Probe_T44")
    call ExecuteFunc("Probe_T45")
    call ExecuteFunc("Probe_T46")
    call Probe_P("g3 done S end")
    call PreloadGenEnd("jass-unimplemented-g3.txt")
    call PreloadGenClear()
    call PreloadGenStart()
    call ExecuteFunc("Probe_T4")
    call ExecuteFunc("Probe_T5")
    call ExecuteFunc("Probe_T6")
    call ExecuteFunc("Probe_T7")
    call ExecuteFunc("Probe_T8")
    call Probe_P("g4 done S end")
    call PreloadGenEnd("jass-unimplemented-g4.txt")
    call PreloadGenClear()
    call PreloadGenStart()
    call ExecuteFunc("Probe_T11")
    call ExecuteFunc("Probe_T12")
    call ExecuteFunc("Probe_T13")
    call Probe_P("g5 done S end")
    call PreloadGenEnd("jass-unimplemented-g5.txt")
    call PreloadGenClear()
    call PreloadGenStart()
    call ExecuteFunc("Probe_T9")
    call ExecuteFunc("Probe_T10")
    call Probe_P("g6 done S end")
    call PreloadGenEnd("jass-unimplemented-g6.txt")
    call PreloadGenClear()
    call PreloadGenStart()
    call ExecuteFunc("Probe_T0")
    call ExecuteFunc("Probe_T1")
    call ExecuteFunc("Probe_T2")
    call ExecuteFunc("Probe_T3")
    call Probe_P("g7 done S end")
    call PreloadGenEnd("jass-unimplemented-g7.txt")
    call PreloadGenClear()
    call PreloadGenStart()
    call ExecuteFunc("Probe_T14")
    call ExecuteFunc("Probe_T47")
    call Probe_P("g8 done S end")
    call PreloadGenEnd("jass-unimplemented-g8.txt")
    call PreloadGenClear()
    call PreloadGenStart()
    call ExecuteFunc("Probe_T15")
    call Probe_P("g9 done S end")
    call PreloadGenEnd("jass-unimplemented-g9.txt")
    call PreloadGenClear()
    call PreloadGenStart()
    call Probe_P("done S end")
    call PreloadGenEnd("jass-unimplemented.txt")
endfunction
function Probe_Start takes nothing returns nothing
    call PreloadGenClear()
    call PreloadGenStart()
    call TimerStart(CreateTimer(), 0.5, false, function Probe_Run)
endfunction
