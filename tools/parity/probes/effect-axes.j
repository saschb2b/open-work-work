// #1995. Check each partial move and repeat across a simulation tick.
// globals
//     effect axisArt
//     effect axisFresh
//     integer axisTick = 0
// endglobals

function AxisRead takes string tag returns nothing
    local effect e = axisArt
    call Preload("PROBE " + tag + " " + R2S(BlzGetLocalSpecialEffectX(e)) + " " + R2S(BlzGetLocalSpecialEffectY(e)) + " " + R2S(BlzGetLocalSpecialEffectZ(e)))
endfunction

function AxisRetained takes nothing returns nothing
    set axisTick = axisTick + 1
    if axisTick < 18 then
        return
    endif
    call AxisRead("dead" + I2S(axisTick))
    call Preload("PROBE fresh" + I2S(axisTick) + " " + R2S(BlzGetLocalSpecialEffectX(axisFresh)))
    if axisTick < 21 then
        return
    endif
    call DestroyTimer(GetExpiredTimer())
    call Preload("PROBE done S end")
    call PreloadGenEnd("effect-axes.txt")
endfunction

function AxisLater takes nothing returns nothing
    call AxisRead("later")
    call BlzSetSpecialEffectY(axisArt, 777.)
    call AxisRead("laterY")
    call BlzSetSpecialEffectPosition(axisArt, 11., 22., 33.)
    call BlzSetSpecialEffectHeight(axisArt, 99.)
    call AxisRead("fullHeight")
    call BlzSetSpecialEffectX(axisArt, 444.)
    call AxisRead("fullHeightX")
    call BlzSetSpecialEffectPosition(axisArt, 41., 52., 63.)
    call DestroyEffect(axisArt)
    call AxisRead("dead")
    set axisFresh = AddSpecialEffect("", 904., 905.)
    call DestroyEffect(axisFresh)
    call TimerStart(CreateTimer(), 0.25, true, function AxisRetained)
endfunction

function Probe_Start takes nothing returns nothing
    local location dest = Location(70., 80.)
    local integer x = -3000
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
    call AxisRead("loc")
    loop
        call MoveLocation(dest, I2R(x), 80.)
        exitwhen GetLocationZ(dest) != 127.5 or x >= 3000
        set x = x + 128
    endloop
    call Preload("PROBE ground " + R2S(GetLocationZ(dest)))
    call BlzSetSpecialEffectPositionLoc(axisArt, dest)
    call AxisRead("slope")
    call RemoveLocation(dest)
    call BlzSetSpecialEffectZ(axisArt, 55.)
    call AxisRead("locZ")
    call BlzSetSpecialEffectX(axisArt, 320.)
    call AxisRead("locX")
    call TimerStart(CreateTimer(), 0.25, false, function AxisLater)
endfunction
