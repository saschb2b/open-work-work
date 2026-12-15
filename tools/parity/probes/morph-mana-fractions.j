// #1890. Sample odd, even and fractional mana immediately before both form changes.
// The original probe used only even integers, all divisible by the training factor.
// globals
//     unit array mf_unit
//     integer mf_tick = 0
// endglobals
function MF_Clear takes nothing returns nothing
    call RemoveUnit(GetEnumUnit())
endfunction

function MF_Update takes nothing returns nothing
    local integer i = 0
    local integer k
    local integer t
    local unit u
    local boolean druid
    set mf_tick = mf_tick + 1
    set t = mf_tick
    if t >= 30 then
        set t = t - 28
    endif
    loop
        exitwhen i == 64
        set k = i / 16
        set druid = k == 0
        set u = mf_unit[i]
        if t == 2 then
            if druid then
                if mf_tick == 2 then
                    call IssueImmediateOrder(u,"bearform")
                else
                    call IssueImmediateOrder(u,"unbearform")
                endif
            elseif mf_tick == 2 then
                call IssueImmediateOrder(u,"uncorporealform")
            else
                call IssueImmediateOrder(u,"corporealform")
            endif
        elseif (druid and t == 16) or (not druid and t == 8) then
            call SetUnitState(u,UNIT_STATE_MANA,48.0 + I2R(i - 16*k)*0.25)
        endif
        if (druid and t >= 16 and t <= 19) or (not druid and t >= 8 and t <= 11) then
            call Preload("PROBE "+I2S(mf_tick)+" "+I2S(i)+" "+UnitId2String(GetUnitTypeId(u))+" "+I2S(BlzGetUnitMaxMana(u))+" "+R2SW(GetUnitState(u,UNIT_STATE_MANA),1,4))
        endif
        set i = i+1
    endloop
    if mf_tick == 48 then
        call Preload("PROBE done S end")
        call PreloadGenEnd("morph-mana-fractions.txt")
        call PauseTimer(GetExpiredTimer())
    endif
endfunction

function Probe_Start takes nothing returns nothing
    local group g = CreateGroup()
    local integer i = 0
    local integer k
    local player owner
    call GroupEnumUnitsOfPlayer(g,Player(PLAYER_NEUTRAL_AGGRESSIVE),null)
    call ForGroup(g,function MF_Clear)
    call DestroyGroup(g)
    call PreloadGenClear()
    call PreloadGenStart()
    call SetPlayerTechResearched(Player(0),'Redc',2)
    call SetPlayerTechResearched(Player(0),'Rowt',2)
    call SetPlayerTechResearched(Player(2),'Rowt',1)
    loop
        exitwhen i == 64
        set k = i / 16
        set owner = Player(0)
        if k >= 2 then
            set owner = Player(k)
        endif
        set mf_unit[i] = CreateUnit(owner,IntegerTertiaryOp(k == 0,'edoc','ospw'),-2800+I2R(ModuloInteger(i,8))*250,-2800+I2R(i/8)*300,0)
        call SetUnitAcquireRange(mf_unit[i],0)
        call UnitRemoveAbility(mf_unit[i],'Aatk')
        set i = i+1
    endloop
    call TimerStart(CreateTimer(),0.1,true,function MF_Update)
endfunction
