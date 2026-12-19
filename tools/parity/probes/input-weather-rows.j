// SCENE for input-probe.py on weather-rows.w3x of weather-rows.py (#3163): the rows of Weather.slk on black ground.
//   s1 to s21     each stock row over a rectangle of 100 by 100 within one cell of 512
//   s31 to s51    the same over the whole map
//   s61 to s64    FDgh, SNhs, LRaa and WNcw over 1500 by 1500
//   s71 to s83    the rows X000 to X00C of the map from straight above, over the small rectangle. Four thin bolts
//                 mark the cell's edges on the ground
// globals
//     weathereffect wr_effect = null
//     boolean wr_made = false
//     lightning array wr_edges
//     integer array wr_rows
// endglobals
function WR_Rows takes nothing returns nothing
    set wr_rows[1] = 'RAhr'
    set wr_rows[2] = 'RAlr'
    set wr_rows[3] = 'MEds'
    set wr_rows[4] = 'FDbh'
    set wr_rows[5] = 'FDbl'
    set wr_rows[6] = 'FDgh'
    set wr_rows[7] = 'FDgl'
    set wr_rows[8] = 'FDrh'
    set wr_rows[9] = 'FDrl'
    set wr_rows[10] = 'FDwh'
    set wr_rows[11] = 'FDwl'
    set wr_rows[12] = 'RLhr'
    set wr_rows[13] = 'RLlr'
    set wr_rows[14] = 'SNbs'
    set wr_rows[15] = 'SNhs'
    set wr_rows[16] = 'SNls'
    set wr_rows[17] = 'LRaa'
    set wr_rows[18] = 'LRma'
    set wr_rows[19] = 'WNcw'
    set wr_rows[20] = 'WOcw'
    set wr_rows[21] = 'WOlw'
    set wr_rows[31] = 'FDgh'
    set wr_rows[32] = 'SNhs'
    set wr_rows[33] = 'LRaa'
    set wr_rows[34] = 'WNcw'
    set wr_rows[41] = 'X000'
    set wr_rows[42] = 'X001'
    set wr_rows[43] = 'X002'
    set wr_rows[44] = 'X003'
    set wr_rows[45] = 'X004'
    set wr_rows[46] = 'X005'
    set wr_rows[47] = 'X006'
    set wr_rows[48] = 'X007'
    set wr_rows[49] = 'X008'
    set wr_rows[50] = 'X009'
    set wr_rows[51] = 'X00A'
    set wr_rows[52] = 'X00B'
    set wr_rows[53] = 'X00C'
endfunction

function WR_Edges takes nothing returns nothing
    set wr_edges[0] = AddLightningEx("LEAS", false, 0.0, 0.0, 0.0, 512.0, 0.0, 0.0)
    set wr_edges[1] = AddLightningEx("LEAS", false, 512.0, 0.0, 0.0, 512.0, 512.0, 0.0)
    set wr_edges[2] = AddLightningEx("LEAS", false, 512.0, 512.0, 0.0, 0.0, 512.0, 0.0)
    set wr_edges[3] = AddLightningEx("LEAS", false, 0.0, 512.0, 0.0, 0.0, 0.0, 0.0)
endfunction

function Scene_Stage takes nothing returns nothing
    local rect r = Rect(206.0, 206.0, 306.0, 306.0)
    local integer row = ip_stage
    if wr_made then
        call EnableWeatherEffect(wr_effect, false)
        call RemoveWeatherEffect(wr_effect)
    endif
    call SetCameraField(CAMERA_FIELD_FARZ, 10000.0, 0.0)
    call SetCameraField(CAMERA_FIELD_ANGLE_OF_ATTACK, 304.0, 0.0)
    call SetCameraField(CAMERA_FIELD_TARGET_DISTANCE, 1650.0, 0.0)
    if ip_stage > 70 then
        set row = ip_stage - 30
        call SetCameraField(CAMERA_FIELD_ANGLE_OF_ATTACK, 270.0, 0.0)
        call SetCameraField(CAMERA_FIELD_TARGET_DISTANCE, 2600.0, 0.0)
        if ip_stage == 71 then
            call WR_Edges()
        endif
    elseif ip_stage > 60 then
        set row = ip_stage - 30
        set r = Rect(-494.0, -494.0, 1006.0, 1006.0)
    elseif ip_stage > 30 then
        set row = ip_stage - 30
        set r = GetWorldBounds()
    endif
    call SetCameraPosition(256.0, 256.0)
    set wr_effect = AddWeatherEffect(r, wr_rows[row])
    call EnableWeatherEffect(wr_effect, true)
    if wr_effect == null then
        call IP_Row("NULL " + I2S(ip_stage))
    endif
    set wr_made = true
    call RemoveRect(r)
    set r = null
endfunction

function Probe_Start takes nothing returns nothing
    call IP_Clean()
    set ip_keep = true
    call SuspendTimeOfDay(true)
    call SetTimeOfDay(12.0)
    call FogEnable(false)
    call FogMaskEnable(false)
    call WR_Rows()
    call IP_Begin(420.0)
endfunction
