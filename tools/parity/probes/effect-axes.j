// #1995. Check each partial move and repeat across a simulation tick.
// globals
//     effect axisArt
// endglobals

function AxisRead takes string tag returns nothing
    local effect e = axisArt
    call Preload("PROBE " + tag + " " + R2S(BlzGetLocalSpecialEffectX(e)) + " " + R2S(BlzGetLocalSpecialEffectY(e)) + " " + R2S(BlzGetLocalSpecialEffectZ(e)))
endfunction

function AxisLater takes nothing returns nothing
    call AxisRead("later")
    call BlzSetSpecialEffectY(axisArt, 777.)
    call AxisRead("laterY")
    call DestroyEffect(axisArt)
    call Preload("PROBE done S end")
    call PreloadGenEnd("effect-axes.txt")
endfunction

function Probe_Start takes nothing returns nothing
    local location dest = Location(70., 80.)
    call PreloadGenClear()
    call PreloadGenStart()
    set axisArt = AddSpecialEffect("Abilities\\Spells\\Human\\HolyBolt\\HolyBoltSpecialArt.mdl", 100., 200.)
    call AxisRead("start")
    call BlzSetSpecialEffectX(axisArt, 300.)
    call AxisRead("x")
    call BlzSetSpecialEffectY(axisArt, -400.)
    call AxisRead("y")
    call BlzSetSpecialEffectZ(axisArt, 50.)
    call AxisRead("z")
    call BlzSetSpecialEffectPosition(axisArt, 10., 20., 30.)
    call BlzSetSpecialEffectX(axisArt, 310.)
    call AxisRead("positionX")
    call BlzSetSpecialEffectHeight(axisArt, 90.)
    call AxisRead("height")
    call BlzSetSpecialEffectY(axisArt, 410.)
    call AxisRead("heightY")
    call BlzSetSpecialEffectPositionLoc(axisArt, dest)
    call RemoveLocation(dest)
    call BlzSetSpecialEffectZ(axisArt, 55.)
    call AxisRead("locZ")
    call BlzSetSpecialEffectX(axisArt, 320.)
    call AxisRead("locX")
    call TimerStart(CreateTimer(), 0.25, false, function AxisLater)
endfunction
