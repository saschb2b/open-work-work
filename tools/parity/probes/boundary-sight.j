// Whether a player sees terrain outside the map's playable area (Footman Wars X showed 1.29.2 drawing it dark next
// to a tower that saw it; the engine drew it lit). A Player 0 Gryphon Rider, which flies and so sees over Lost
// Temple's trees, hovers 900 east of the world's west edge on the centre row, at night. After 2 s, rows "PROBE
// dx=<distance from the world's west edge> v=<visible> f=<fogged> m=<masked>" every 64 from the edge to 1856, then
// "PROBE at=<the rider's distance from the edge>".
// globals
//     unit probe_u = null
// endglobals

function Probe_Read takes nothing returns nothing
    local real minx = GetRectMinX(GetWorldBounds())
    local integer dx = 0
    local string v
    local string f
    local string m
    loop
        exitwhen dx > 1856
        set v = "0"
        set f = "0"
        set m = "0"
        if IsVisibleToPlayer(minx + dx, 0.0, Player(0)) then
            set v = "1"
        endif
        if IsFoggedToPlayer(minx + dx, 0.0, Player(0)) then
            set f = "1"
        endif
        if IsMaskedToPlayer(minx + dx, 0.0, Player(0)) then
            set m = "1"
        endif
        call Preload("PROBE dx=" + I2S(dx) + " v=" + v + " f=" + f + " m=" + m)
        set dx = dx + 64
    endloop
    call Preload("PROBE at=" + I2S(R2I(GetUnitX(probe_u) - minx)) + " y=" + I2S(R2I(GetUnitY(probe_u))))
    call Preload("PROBE done S end")
    call PreloadGenEnd("boundary-sight.txt")
endfunction

function Probe_Start takes nothing returns nothing
    local group g = CreateGroup()
    local unit u
    call PreloadGenClear()
    call PreloadGenStart()
    call GroupEnumUnitsInRect(g, GetWorldBounds(), null)
    loop
        set u = FirstOfGroup(g)
        exitwhen u == null
        call GroupRemoveUnit(g, u)
        if GetOwningPlayer(u) != Player(0) then
            call RemoveUnit(u)
        endif
    endloop
    call DestroyGroup(g)
    set probe_u = CreateUnit(Player(0), 'hgry', GetRectMinX(GetWorldBounds()) + 900.0, 0.0, 180.0)
    call TimerStart(CreateTimer(), 2.0, false, function Probe_Read)
endfunction
