// globals
//     integer foodDummy = 0
// endglobals
function FoodRead takes player p, string tag returns nothing
    call Preload("PROBE " + tag + " S " + I2S(GetPlayerState(p, PLAYER_STATE_RESOURCE_FOOD_USED)) + "/" + I2S(GetPlayerScore(p, PLAYER_SCORE_FOOD_MAXUSED)) + "/" + I2S(GetPlayerScore(p, PLAYER_SCORE_FOOD_MAXPROD)))
endfunction
function FoodFinish takes nothing returns nothing
    local unit u
    call FoodRead(Player(0), "next")
    call FoodRead(Player(1), "controlNext")
    call FoodRead(Player(2), "positiveNext")
    call SetPlayerState(Player(0), PLAYER_STATE_RESOURCE_FOOD_USED, 5)
    set u = CreateUnit(Player(0), 'hpea', 800., -3150., 0.)
    call FoodRead(Player(0), "negativeToPositive")
    call SetPlayerState(Player(2), PLAYER_STATE_RESOURCE_FOOD_USED, -5)
    set u = CreateUnit(Player(2), 'hpea', 920., -3150., 0.)
    call FoodRead(Player(2), "positiveToNegative")
    set u = CreateUnit(Player(1), 'hpea', 1040., -3150., 0.)
    call FoodRead(Player(1), "workerAfterCap")
    call SetPlayerState(Player(1), PLAYER_STATE_RESOURCE_FOOD_USED, 30)
    set u = CreateUnit(Player(1), 'hhou', 1440., -3150., 0.)
    call FoodRead(Player(1), "farmAfterUsed")
    call Preload("PROBE done S end")
    call PreloadGenEnd("food-score.txt")
endfunction
function FoodRun takes nothing returns nothing
    local player p = Player(0)
    local unit u
    call PreloadGenClear()
    call PreloadGenStart()
    call SetPlayerState(p, PLAYER_STATE_RESOURCE_FOOD_USED, 10)
    call FoodRead(p, "ten")
    call SetPlayerState(p, PLAYER_STATE_RESOURCE_FOOD_USED, -3)
    call FoodRead(p, "negative")
    set u = CreateUnit(p, 'hpea', 800., -3150., 0.)
    call FoodRead(p, "created")
    call RemoveUnit(u)
    call FoodRead(p, "removed")
    call SetPlayerState(Player(1), PLAYER_STATE_RESOURCE_FOOD_USED, 10)
    call SetPlayerState(Player(1), PLAYER_STATE_RESOURCE_FOOD_CAP, 20)
    call FoodRead(Player(1), "control")
    call SetPlayerState(Player(2), PLAYER_STATE_RESOURCE_FOOD_USED, 10)
    set u = CreateUnit(Player(2), 'hpea', 920., -3150., 0.)
    call FoodRead(Player(2), "positive")
    call RemoveUnit(u)
    call FoodRead(Player(2), "positiveRemoved")
    call TimerStart(CreateTimer(), 0.1, false, function FoodFinish)
endfunction
function Probe_Start takes nothing returns nothing
    call TimerStart(CreateTimer(), 0.5, false, function FoodRun)
endfunction
