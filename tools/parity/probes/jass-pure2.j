//===========================================================================
// PROBE (JASS discovery, round 2): follow-ups to jass-pure.j with each case isolated. Division by zero and the other
// thread-ending errors run in their own ExecuteFunc thread with a "computed" row before the value is printed, so a
// run shows whether the operation itself or only the printing ended the thread (and whether the process survives).
// Also: the real `==` tolerance scanned over magnitudes, math domain errors, FlushParentHashtable / FlushGameCache
// followed by a new save, game cache key case, ExecuteFunc with odd names, S2I / S2R parsing, runtime R2I near
// integers. Values print in brackets; <null> marks a null string.
// Run: python3 tools/parity/probes/jass-multi.py tools/parity/probes/jass-pure2.j build/jass/jass-pure2
//
// globals
//     integer probe_zero = 0
//     real probe_zeror = 0.0
//     integer probe_min = 0
//     integer probe_m1 = -1
//     integer probe_counter = 0
//     integer array probe_arr
//     integer probe_depth = 0
// endglobals
//===========================================================================
function Probe_P takes string s returns nothing
    call Preload("PROBE " + s)
endfunction

function Probe_N takes string s returns string
    if s == null then
        return "<null>"
    endif
    return "[" + s + "]"
endfunction

function Probe_B takes boolean b returns string
    if b then
        return "T"
    endif
    return "F"
endfunction

function Probe_S takes string name, string v returns nothing
    call Probe_P(name + "=" + Probe_N(v))
endfunction

function Probe_I takes string name, integer v returns nothing
    call Probe_P(name + "=" + I2S(v))
endfunction

function Probe_R takes string name, real v returns nothing
    call Probe_P(name + "=" + R2SW(v, 1, 4) + " k=" + I2S(R2I(v * 1000.0)))
endfunction

function Probe_DzInt takes nothing returns nothing
    local integer r
    call Probe_P("dz_int begin")
    set r = 5 / probe_zero
    call Probe_P("dz_int computed")
    call Probe_I("dz_int", r)
endfunction

function Probe_DzIntLiteral takes nothing returns nothing
    local integer r
    call Probe_P("dz_intlit begin")
    set r = 5 / 0
    call Probe_P("dz_intlit computed")
    call Probe_I("dz_intlit", r)
endfunction

function Probe_DzMin takes nothing returns nothing
    local integer r
    call Probe_P("dz_min begin")
    set probe_min = -2147483647 - 1
    set r = probe_min / probe_m1
    call Probe_P("dz_min computed")
    call Probe_I("dz_min", r)
endfunction

function Probe_DzMod takes nothing returns nothing
    local integer r
    call Probe_P("dz_mod begin")
    set r = ModuloInteger(5, probe_zero)
    call Probe_P("dz_mod computed")
    call Probe_I("dz_mod", r)
endfunction

function Probe_DzReal takes nothing returns nothing
    local real r
    call Probe_P("dz_real begin")
    set r = 5.0 / probe_zeror
    call Probe_P("dz_real computed")
    call Probe_P("dz_real_gt=" + Probe_B(r > 1000000.0))
    call Probe_P("dz_real_r2i=" + I2S(R2I(r)))
    call Probe_R("dz_real", r)
endfunction

function Probe_DzRealZero takes nothing returns nothing
    local real r
    call Probe_P("dz_zz begin")
    set r = probe_zeror / probe_zeror
    call Probe_P("dz_zz computed")
    call Probe_P("dz_zz_eq=" + Probe_B(r == r))
    call Probe_R("dz_zz", r)
endfunction

function Probe_DzModReal takes nothing returns nothing
    local real r
    call Probe_P("dz_modr begin")
    set r = ModuloReal(5.0, probe_zeror)
    call Probe_P("dz_modr computed")
    call Probe_R("dz_modr", r)
endfunction

function Probe_RealEq takes real base, integer micro returns nothing
    local real d = I2R(micro) / 1000000.0
    call Probe_P("req b=" + R2SW(base, 1, 1) + " d=" + I2S(micro) + "e-6 eq=" + Probe_B(base == base + d) + " ne=" + Probe_B(base != base + d) + " eqneg=" + Probe_B(base == base - d))
endfunction

function Probe_RealEqBase takes real base returns nothing
    call Probe_RealEq(base, 1)
    call Probe_RealEq(base, 10)
    call Probe_RealEq(base, 50)
    call Probe_RealEq(base, 100)
    call Probe_RealEq(base, 200)
    call Probe_RealEq(base, 500)
    call Probe_RealEq(base, 900)
    call Probe_RealEq(base, 990)
    call Probe_RealEq(base, 1000)
    call Probe_RealEq(base, 1010)
    call Probe_RealEq(base, 1100)
    call Probe_RealEq(base, 2000)
    call Probe_RealEq(base, 5000)
    call Probe_RealEq(base, 10000)
    call Probe_RealEq(base, 100000)
endfunction

function Probe_RealEqScan takes nothing returns nothing
    call Probe_P("realeq begin")
    call Probe_RealEqBase(0.0)
    call Probe_RealEqBase(1.0)
    call Probe_RealEqBase(100.0)
    call Probe_RealEqBase(10000.0)
    call Probe_RealEqBase(1000000.0)
    call Probe_RealEqBase(-5.0)
    call Probe_P("req_sum=" + Probe_B(0.1 + 0.2 == 0.3))
    call Probe_P("req_third=" + Probe_B(I2R(1) / 3.0 * 3.0 == 1.0))
    call Probe_P("req_nan=" + Probe_B(probe_zeror / 1.0 == probe_zeror))
    call Probe_P("realeq end")
endfunction

function Probe_Math takes nothing returns nothing
    call Probe_P("math begin")
    call Probe_R("sqrt_m1e-4", SquareRoot(-0.0001))
    call Probe_R("sqrt_m1e-30", SquareRoot(-0.000000000000000000000000000001))
    call Probe_R("sqrt_0", SquareRoot(0.0))
    call Probe_R("sqrt_4", SquareRoot(4.0))
    call Probe_R("acos_1_0001", Acos(1.0001))
    call Probe_R("acos_m1_0001", Acos(-1.0001))
    call Probe_R("acos_1", Acos(1.0))
    call Probe_R("acos_0", Acos(0.0))
    call Probe_R("asin_1_0001", Asin(1.0001))
    call Probe_R("asin_m1_0001", Asin(-1.0001))
    call Probe_R("asin_1", Asin(1.0))
    call Probe_R("pow_m8_third", Pow(-8.0, 0.3333))
    call Probe_R("pow_m2_2", Pow(-2.0, 2.0))
    call Probe_R("pow_m2_3", Pow(-2.0, 3.0))
    call Probe_R("pow_m2_m3", Pow(-2.0, -3.0))
    call Probe_R("pow_m2_1_5", Pow(-2.0, 1.5))
    call Probe_R("pow_0_m1", Pow(0.0, -1.0))
    call Probe_R("pow_0_m2", Pow(0.0, -2.0))
    call Probe_R("pow_0_0_5", Pow(0.0, 0.5))
    call Probe_R("pow_2_m1", Pow(2.0, -1.0))
    call Probe_R("pow_10_40", Pow(10.0, 40.0))
    call Probe_R("pow_1_big", Pow(1.0, 1000000.0))
    call Probe_R("atan2_1_0", Atan2(1.0, 0.0))
    call Probe_R("atan2_m1_0", Atan2(-1.0, 0.0))
    call Probe_R("atan2_0_1", Atan2(0.0, 1.0))
    call Probe_R("atan2_m1_m1", Atan2(-1.0, -1.0))
    call Probe_R("tan_1", Tan(1.0))
    call Probe_R("sin_1000", Sin(1000.0))
    call Probe_R("cos_1000", Cos(1000.0))
    call Probe_R("sin_10", Sin(10.0))
    call Probe_R("cos_pi", Cos(bj_PI))
    call Probe_R("sin_pi", Sin(bj_PI))
    call Probe_R("sin_3pi2", Sin(bj_PI * 1.5))
    call Probe_P("math end")
endfunction

function Probe_R2I takes nothing returns nothing
    local real a = 2.0
    local real b = 0.0000001
    local real c = 100000.0
    call Probe_P("r2i begin")
    call Probe_I("r2i_2_minus_1e7", R2I(a - b))
    call Probe_I("r2i_2_minus_1e6", R2I(a - 0.000001 * I2R(probe_zero + 1)))
    call Probe_I("r2i_2_lit", R2I(1.9999999))
    call Probe_I("r2i_2_lit2", R2I(1.999999))
    call Probe_I("r2i_m2_lit", R2I(-1.9999999))
    call Probe_I("r2i_big", R2I(c * c))
    call Probe_I("r2i_2e9", R2I(2000000000.0))
    call Probe_I("r2i_3e9", R2I(3000000000.0))
    call Probe_I("r2i_m3e9", R2I(-3000000000.0))
    call Probe_I("r2i_1e30", R2I(Pow(10.0, 30.0)))
    call Probe_I("r2i_m1e30", R2I(-Pow(10.0, 30.0)))
    call Probe_I("r2i_5_5", R2I(5.5))
    call Probe_I("r2i_m5_5", R2I(-5.5))
    call Probe_I("r2i_0_5_sum", R2I(0.1 * 5.0))
    call Probe_I("r2i_29_99", R2I(I2R(2999) / 100.0 * 100.0))
    call Probe_I("r2i_i2r_div", R2I(I2R(3) / 10.0 * 10.0))
    call Probe_I("r2i_0_7x10", R2I(0.7 * 10.0))
    call Probe_I("r2i_0_29x100", R2I(0.29 * 100.0))
    call Probe_I("r2i_4_35x100", R2I(4.35 * 100.0))
    call Probe_I("r2i_1_1x10", R2I(1.1 * 10.0))
    call Probe_P("r2i end")
endfunction

function Probe_Parse takes nothing returns nothing
    call Probe_P("parse begin")
    call Probe_I("s2i_ovf", S2I("99999999999"))
    call Probe_I("s2i_max", S2I("2147483647"))
    call Probe_I("s2i_max1", S2I("2147483648"))
    call Probe_I("s2i_min", S2I("-2147483648"))
    call Probe_I("s2i_min1", S2I("-2147483649"))
    call Probe_I("s2i_trail", S2I("12abc"))
    call Probe_I("s2i_lead", S2I(" 12"))
    call Probe_I("s2i_dec", S2I("12.9"))
    call Probe_I("s2i_decneg", S2I("-12.9"))
    call Probe_I("s2i_exp", S2I("1e3"))
    call Probe_I("s2i_empty", S2I(""))
    call Probe_I("s2i_minus", S2I("-"))
    call Probe_I("s2i_zeros", S2I("0007"))
    call Probe_I("s2i_oct", S2I("010"))
    call Probe_I("s2i_alpha", S2I("abc"))
    call Probe_R("s2r_exp", S2R("1e3"))
    call Probe_R("s2r_dot5", S2R(".5"))
    call Probe_R("s2r_mdot5", S2R("-.5"))
    call Probe_R("s2r_5dot", S2R("5."))
    call Probe_R("s2r_two_dots", S2R("1.5.5"))
    call Probe_R("s2r_int", S2R("12"))
    call Probe_R("s2r_trail", S2R("1.5abc"))
    call Probe_R("s2r_comma", S2R("1,5"))
    call Probe_R("s2r_big", S2R("99999999999999999999"))
    call Probe_R("s2r_hex", S2R("0x10"))
    call Probe_R("s2r_inf", S2R("inf"))
    call Probe_R("s2r_nan", S2R("nan"))
    call Probe_S("i2s_0", I2S(0))
    call Probe_S("r2s_0", R2S(0.0))
    call Probe_S("r2s_m0_0004", R2S(-0.0004))
    call Probe_S("r2s_9_9996", R2S(9.9996))
    call Probe_S("r2s_0_9995", R2S(0.9995))
    call Probe_S("r2s_0_1235", R2S(0.1235))
    call Probe_S("r2s_2_0005", R2S(2.0005))
    call Probe_S("r2s_3_14159", R2S(3.14159))
    call Probe_S("r2sw_1_5_3", R2SW(1.5, 8, 3))
    call Probe_S("r2sw_neg_prec", R2SW(1.5, 0, -1))
    call Probe_S("r2sw_prec0", R2SW(1.5, 0, 0))
    call Probe_S("r2sw_prec0b", R2SW(2.5, 0, 0))
    call Probe_S("r2sw_prec1", R2SW(0.25, 0, 1))
    call Probe_S("r2sw_prec1b", R2SW(0.35, 0, 1))
    call Probe_S("r2sw_w1", R2SW(123.456, 1, 1))
    call Probe_S("r2sw_w10p2", R2SW(123.456, 10, 2))
    call Probe_S("r2sw_prec30", R2SW(1.5, 0, 30))
    call Probe_P("parse end")
endfunction

function Probe_HtFlush takes nothing returns nothing
    local hashtable ht = InitHashtable()
    call Probe_P("htflush begin")
    call SaveInteger(ht, 1, 1, 11)
    call SaveInteger(ht, 2, 2, 22)
    call FlushParentHashtable(ht)
    call Probe_I("htf_old_1", LoadInteger(ht, 1, 1))
    call Probe_I("htf_old_2", LoadInteger(ht, 2, 2))
    call SaveInteger(ht, 3, 3, 33)
    call Probe_I("htf_new_after_flush", LoadInteger(ht, 3, 3))
    call Probe_P("htf_have_new=" + Probe_B(HaveSavedInteger(ht, 3, 3)))
    call SaveInteger(ht, 1, 1, 44)
    call Probe_I("htf_reuse_old_key", LoadInteger(ht, 1, 1))
    call SaveStr(ht, 4, 4, "s")
    call Probe_S("htf_str_after_flush", LoadStr(ht, 4, 4))
    set ht = InitHashtable()
    call SaveInteger(ht, 1, 1, 11)
    call FlushChildHashtable(ht, 1)
    call SaveInteger(ht, 1, 1, 55)
    call Probe_I("htf_child_resave", LoadInteger(ht, 1, 1))
    call Probe_P("htflush end")
endfunction

function Probe_GcFlush takes nothing returns nothing
    local gamecache gc = InitGameCache("probe2.w3v")
    call Probe_P("gcflush begin")
    call StoreInteger(gc, "m", "k", 1)
    call StoreInteger(gc, "Mix", "KeY", 2)
    call Probe_I("gcf_exact", GetStoredInteger(gc, "Mix", "KeY"))
    call Probe_I("gcf_lower", GetStoredInteger(gc, "mix", "key"))
    call Probe_I("gcf_upper", GetStoredInteger(gc, "MIX", "KEY"))
    call Probe_I("gcf_mission_case", GetStoredInteger(gc, "mix", "KeY"))
    call Probe_I("gcf_key_case", GetStoredInteger(gc, "Mix", "key"))
    call Probe_P("gcf_have_case=" + Probe_B(HaveStoredInteger(gc, "MIX", "KEY")))
    call StoreInteger(gc, "MIX", "KEY", 3)
    call Probe_I("gcf_overwrite_case", GetStoredInteger(gc, "Mix", "KeY"))
    call FlushStoredInteger(gc, "mix", "key")
    call Probe_P("gcf_flush_case=" + Probe_B(HaveStoredInteger(gc, "Mix", "KeY")))
    call StoreInteger(gc, "m", "k", 7)
    call FlushGameCache(gc)
    call Probe_I("gcf_after_flush", GetStoredInteger(gc, "m", "k"))
    call StoreInteger(gc, "n", "k", 8)
    call Probe_I("gcf_store_after_flush", GetStoredInteger(gc, "n", "k"))
    call StoreInteger(gc, "m", "k", 9)
    call Probe_I("gcf_store_same_after_flush", GetStoredInteger(gc, "m", "k"))
    call FlushStoredMission(gc, "n")
    call StoreInteger(gc, "n", "k", 10)
    call Probe_I("gcf_store_after_mission_flush", GetStoredInteger(gc, "n", "k"))
    call Probe_P("gcflush end")
endfunction

function Probe_ExecA takes nothing returns nothing
    call Probe_P("exec_a begin")
    call ExecuteFunc("Probe_NoSuchFunction")
    call Probe_P("exec_a survived")
endfunction

function Probe_ExecD takes nothing returns nothing
    call Probe_P("exec_d begin")
    call ExecuteFunc("probe_p")
    call Probe_P("exec_d survived")
endfunction

function Probe_ExecB takes nothing returns nothing
    call Probe_P("exec_b begin")
    call ExecuteFunc("")
    call Probe_P("exec_b survived")
endfunction

function Probe_ExecC takes nothing returns nothing
    local string n = null
    call Probe_P("exec_c begin")
    call ExecuteFunc(n)
    call Probe_P("exec_c survived")
endfunction

function Probe_ExecTarget takes nothing returns nothing
    call Probe_P("exec_target ran")
endfunction

function Probe_ExecE takes nothing returns nothing
    call Probe_P("exec_e begin")
    call ExecuteFunc("PROBE_EXECTARGET")
    call Probe_P("exec_e after_call")
    call TriggerSleepAction(0.0)
    call Probe_P("exec_e after_sleep0")
    call TriggerSleepAction(-1.0)
    call Probe_P("exec_e after_sleep_neg")
endfunction

function Probe_Id takes string name, handle h returns nothing
    call Probe_P("id_" + name + "=" + I2S(GetHandleId(h)))
endfunction

function Probe_Handles takes nothing returns nothing
    local timer t1 = CreateTimer()
    local timer t2 = CreateTimer()
    local timer t3
    local group g = CreateGroup()
    local location l = Location(1.0, 2.0)
    local trigger tr = CreateTrigger()
    local force f = CreateForce()
    local rect r = Rect(0.0, 0.0, 10.0, 10.0)
    local integer base = GetHandleId(t1)
    call Probe_P("handles begin")
    call Probe_P("h_t1_abs=" + I2S(base))
    call Probe_P("h_g_abs=" + I2S(GetHandleId(g)))
    call Probe_P("h_player0_abs=" + I2S(GetHandleId(Player(0))))
    call Probe_P("h_t2_minus_t1=" + I2S(GetHandleId(t2) - base))
    call Probe_P("h_g_minus_t2=" + I2S(GetHandleId(g) - GetHandleId(t2)))
    call Probe_P("h_l_minus_g=" + I2S(GetHandleId(l) - GetHandleId(g)))
    call Probe_P("h_tr_minus_l=" + I2S(GetHandleId(tr) - GetHandleId(l)))
    call Probe_P("h_f_minus_tr=" + I2S(GetHandleId(f) - GetHandleId(tr)))
    call Probe_P("h_r_minus_f=" + I2S(GetHandleId(r) - GetHandleId(f)))
    call Probe_P("h_same=" + Probe_B(GetHandleId(t1) == base))
    call DestroyTimer(t1)
    set t3 = CreateTimer()
    call Probe_P("h_t3_minus_t2_after_destroy=" + I2S(GetHandleId(t3) - GetHandleId(t2)))
    call Probe_P("h_reuse_t1_id=" + Probe_B(GetHandleId(t3) == base))
    call DestroyGroup(g)
    set g = CreateGroup()
    call Probe_P("h_new_group_minus_old_loc=" + I2S(GetHandleId(g) - GetHandleId(l)))
    call Probe_I("h_null", GetHandleId(null))
    call Probe_I("h_player0_nonzero", GetHandleId(Player(0)) / 1000000)
    call Probe_I("h_player0_minus_player1", GetHandleId(Player(1)) - GetHandleId(Player(0)))
    call Probe_I("h_player15_minus_player0", GetHandleId(Player(15)) - GetHandleId(Player(0)))
    call Probe_I("h_race_human", GetHandleId(RACE_HUMAN))
    call Probe_I("h_race_orc", GetHandleId(RACE_ORC))
    call Probe_I("h_race_undead", GetHandleId(RACE_UNDEAD))
    call Probe_I("h_color_red", GetHandleId(PLAYER_COLOR_RED))
    call Probe_I("h_color_blue", GetHandleId(PLAYER_COLOR_BLUE))
    call Probe_I("h_attack_normal", GetHandleId(ATTACK_TYPE_NORMAL))
    call Probe_I("h_damage_normal", GetHandleId(DAMAGE_TYPE_NORMAL))
    call Probe_I("h_event_unit_death", GetHandleId(EVENT_PLAYER_UNIT_DEATH))
    call Probe_I("h_event_unit_death_unit", GetHandleId(EVENT_UNIT_DEATH))
    call Probe_I("h_event_game_state", GetHandleId(EVENT_GAME_STATE_LIMIT))
    call Probe_I("h_playerstate_gold", GetHandleId(PLAYER_STATE_RESOURCE_GOLD))
    call Probe_I("h_unitstate_life", GetHandleId(UNIT_STATE_LIFE))
    call Probe_I("h_alliance_passive", GetHandleId(ALLIANCE_PASSIVE))
    call Probe_I("h_mapflag", GetHandleId(MAP_FOG_HIDE_TERRAIN))
    call Probe_I("h_gamespeed", GetHandleId(MAP_SPEED_NORMAL))
    call Probe_P("h_convert_race_same=" + Probe_B(ConvertRace(1) == RACE_HUMAN))
    call Probe_P("h_convert_race_id_same=" + Probe_B(GetHandleId(ConvertRace(1)) == GetHandleId(RACE_HUMAN)))
    call Probe_P("handles end")
endfunction

function Probe_CondT takes nothing returns boolean
    call Probe_P("cond T")
    return true
endfunction

function Probe_CondF takes nothing returns boolean
    call Probe_P("cond F")
    return false
endfunction

function Probe_CondT2 takes nothing returns boolean
    call Probe_P("cond T2")
    return true
endfunction

function Probe_ActA takes nothing returns nothing
    call Probe_P("action A")
endfunction

function Probe_ActSleep takes nothing returns nothing
    call Probe_P("action sleep begin")
    call TriggerSleepAction(0.0)
    call Probe_P("action sleep end")
endfunction

function Probe_ActOrder1 takes nothing returns nothing
    call Probe_P("action order 1")
endfunction

function Probe_ActOrder2 takes nothing returns nothing
    call Probe_P("action order 2")
endfunction

function Probe_ActOrder3 takes nothing returns nothing
    call Probe_P("action order 3")
endfunction

function Probe_Side takes string tag, boolean v returns boolean
    call Probe_P("side " + tag)
    return v
endfunction

function Probe_Trig takes nothing returns nothing
    local trigger t = CreateTrigger()
    local trigger e = CreateTrigger()
    local boolean b
    call Probe_P("trig begin")
    call Probe_P("trig_empty_eval=" + Probe_B(TriggerEvaluate(e)))
    call Probe_I("trig_empty_evalcount", GetTriggerEvalCount(e))
    call TriggerAddCondition(t, Condition(function Probe_CondT))
    call TriggerAddCondition(t, Condition(function Probe_CondF))
    call TriggerAddCondition(t, Condition(function Probe_CondT2))
    call TriggerAddAction(t, function Probe_ActA)
    set b = TriggerEvaluate(t)
    call Probe_P("trig_eval_TFT=" + Probe_B(b))
    call Probe_I("trig_evalcount", GetTriggerEvalCount(t))
    call Probe_I("trig_execcount_after_eval", GetTriggerExecCount(t))
    call TriggerExecute(t)
    call Probe_P("trig_after_execute_false_conds")
    call Probe_I("trig_execcount_after_exec", GetTriggerExecCount(t))
    call Probe_I("trig_evalcount_after_exec", GetTriggerEvalCount(t))
    call DisableTrigger(t)
    call Probe_P("trig_enabled_after_disable=" + Probe_B(IsTriggerEnabled(t)))
    set b = TriggerEvaluate(t)
    call Probe_P("trig_eval_disabled=" + Probe_B(b))
    call TriggerExecute(t)
    call Probe_P("trig_after_execute_disabled")
    call Probe_P("trig end")
endfunction

function Probe_Trig5 takes nothing returns nothing
    local trigger t = CreateTrigger()
    local boolean b
    call Probe_P("trig5 begin")
    call TriggerAddCondition(t, Condition(function Probe_CondF))
    call TriggerClearConditions(t)
    call Probe_P("trig5 cleared")
    set b = TriggerEvaluate(t)
    call Probe_P("trig_eval_cleared=" + Probe_B(b))
    call Probe_P("trig5 end")
endfunction

function Probe_TrigOrder takes nothing returns nothing
    local trigger t = CreateTrigger()
    call Probe_P("trigorder begin")
    call TriggerAddAction(t, function Probe_ActOrder1)
    call TriggerAddAction(t, function Probe_ActOrder2)
    call TriggerAddAction(t, function Probe_ActOrder3)
    call TriggerExecute(t)
    call Probe_P("trigorder end")
endfunction

function Probe_Trig2 takes nothing returns nothing
    local trigger d = CreateTrigger()
    local boolean b
    call Probe_P("trig2 begin")
    call TriggerAddCondition(d, Condition(function Probe_CondF))
    call TriggerAddCondition(d, Condition(function Probe_CondT))
    call TriggerAddAction(d, function Probe_ActSleep)
    set b = TriggerEvaluate(d)
    call Probe_P("trig_eval_FT=" + Probe_B(b))
    call TriggerExecute(d)
    call Probe_P("trig_after_execute_sleep")
    call TriggerExecuteWait(d)
    call Probe_P("trig_after_executewait")
    call ResetTrigger(d)
    call TriggerExecute(d)
    call Probe_P("trig_after_reset_execute")
    call Probe_P("trig2 end")
endfunction

function Probe_Trig3 takes nothing returns nothing
    local trigger d = CreateTrigger()
    call Probe_P("trig3 begin")
    call TriggerAddAction(d, function Probe_ActA)
    call DestroyTrigger(d)
    call Probe_P("trig3 destroyed")
    call TriggerExecute(d)
    call Probe_P("trig_after_destroyed_execute")
    call Probe_P("trig3 end")
endfunction

function Probe_Trig4 takes nothing returns nothing
    call Probe_P("trig4 begin")
    call Probe_P("sc and_FT=" + Probe_B(Probe_Side("a1", false) and Probe_Side("a2", true)))
    call Probe_P("sc and_TT=" + Probe_B(Probe_Side("b1", true) and Probe_Side("b2", true)))
    call Probe_P("sc or_TF=" + Probe_B(Probe_Side("c1", true) or Probe_Side("c2", false)))
    call Probe_P("sc or_FF=" + Probe_B(Probe_Side("d1", false) or Probe_Side("d2", false)))
    call Probe_P("sc not=" + Probe_B(not Probe_Side("e1", false)))
    call Probe_P("sc mixed=" + Probe_B(Probe_Side("f1", true) or Probe_Side("f2", true) and Probe_Side("f3", false)))
    call Probe_P("sc chain=" + Probe_B(Probe_Side("g1", false) and Probe_Side("g2", true) and Probe_Side("g3", true)))
    call Probe_P("trig4 end")
endfunction

function Probe_StringsLong takes nothing returns nothing
    local string s = "0123456789abcdef"
    local integer i = 0
    call Probe_P("longstr begin")
    loop
        exitwhen i == 12
        set s = s + s
        set i = i + 1
        call Probe_P("longstr_len_" + I2S(i) + "=" + I2S(StringLength(s)))
    endloop
    call Probe_S("longstr_tail", SubString(s, StringLength(s) - 4, StringLength(s)))
    call Probe_P("longstr end")
endfunction

function Probe_Uninit1 takes nothing returns nothing
    local integer li
    call Probe_P("uninit_int begin")
    call Probe_P("uninit_int=" + I2S(li))
endfunction

function Probe_Uninit2 takes nothing returns nothing
    local string ls
    call Probe_P("uninit_str begin")
    call Probe_P("uninit_str=" + Probe_N(ls))
endfunction

function Probe_Uninit3 takes nothing returns nothing
    local boolean lb
    call Probe_P("uninit_bool begin")
    call Probe_P("uninit_bool=" + Probe_B(lb))
endfunction

function Probe_Uninit4 takes nothing returns nothing
    local real lr
    call Probe_P("uninit_real begin")
    call Probe_P("uninit_real=" + R2S(lr))
endfunction

function Probe_Uninit5 takes nothing returns nothing
    local unit lu
    call Probe_P("uninit_unit begin")
    call Probe_P("uninit_unit_null=" + Probe_B(lu == null))
endfunction

function Probe_Arr takes nothing returns nothing
    call Probe_P("arr begin")
    set probe_arr[0] = 5
    set probe_arr[8191] = 6
    call Probe_I("arr_0", probe_arr[0])
    call Probe_I("arr_8191", probe_arr[8191])
    call Probe_I("arr_unset", probe_arr[100])
    call Probe_P("arr end")
endfunction

function Probe_ArrOob1 takes nothing returns nothing
    call Probe_P("arr_oob1 begin")
    set probe_arr[8192] = 7
    call Probe_P("arr_oob1 wrote")
    call Probe_I("arr_oob1", probe_arr[8192])
endfunction

function Probe_ArrOob2 takes nothing returns nothing
    call Probe_P("arr_oob2 begin")
    set probe_arr[-1] = 7
    call Probe_P("arr_oob2 wrote")
    call Probe_I("arr_oob2", probe_arr[-1])
endfunction

function Probe_ArrOob3 takes nothing returns nothing
    call Probe_P("arr_oob3 begin")
    call Probe_I("arr_oob3_read", probe_arr[100000])
endfunction

function Probe_Recurse takes integer n returns integer
    set probe_depth = n
    if n <= 0 then
        return 0
    endif
    return 1 + Probe_Recurse(n - 1)
endfunction

function Probe_Rec1 takes nothing returns nothing
    call Probe_P("rec100 begin")
    call Probe_I("rec100", Probe_Recurse(100))
endfunction

function Probe_Rec2 takes nothing returns nothing
    call Probe_P("rec1000 begin")
    call Probe_I("rec1000", Probe_Recurse(1000))
endfunction

function Probe_Rec3 takes nothing returns nothing
    call Probe_P("rec5000 begin")
    call Probe_I("rec5000", Probe_Recurse(5000))
endfunction

function Probe_Rec4 takes nothing returns nothing
    call Probe_P("rec20000 begin")
    call Probe_I("rec20000", Probe_Recurse(20000))
endfunction

function Probe_Rec5 takes nothing returns nothing
    call Probe_P("rec100000 begin")
    set probe_depth = 0
    call Probe_I("rec100000", Probe_Recurse(100000))
endfunction

function Probe_Loop takes integer n returns nothing
    local integer i = 0
    set probe_counter = 0
    loop
        exitwhen i >= n
        set i = i + 1
        set probe_counter = probe_counter + 1
    endloop
endfunction

function Probe_Op1 takes nothing returns nothing
    call Probe_Loop(10000)
    call Probe_P("op_10000 counter=" + I2S(probe_counter))
endfunction

function Probe_Op2 takes nothing returns nothing
    call Probe_Loop(30000)
    call Probe_P("op_30000 counter=" + I2S(probe_counter))
endfunction

function Probe_Op3 takes nothing returns nothing
    call Probe_Loop(100000)
    call Probe_P("op_100000 counter=" + I2S(probe_counter))
endfunction

function Probe_Op4 takes nothing returns nothing
    call Probe_Loop(1000000)
    call Probe_P("op_1000000 counter=" + I2S(probe_counter))
endfunction

function Probe_OpReport takes nothing returns nothing
    call Probe_P("op_after_abort counter=" + I2S(probe_counter))
endfunction

function Probe_End takes nothing returns nothing
    call Probe_P("done S end")
    call PreloadGenEnd("jass-pure2.txt")
endfunction

function Probe_Safe takes nothing returns nothing
    call PreloadGenClear()
    call PreloadGenStart()
    call ExecuteFunc("Probe_DzInt")
    call ExecuteFunc("Probe_DzIntLiteral")
    call ExecuteFunc("Probe_DzMod")
    call ExecuteFunc("Probe_DzReal")
    call ExecuteFunc("Probe_DzRealZero")
    call ExecuteFunc("Probe_DzModReal")
    call Probe_P("g1 done S end")
    call PreloadGenEnd("jass-pure2-g1.txt")
    call PreloadGenClear()
    call PreloadGenStart()
    call ExecuteFunc("Probe_RealEqScan")
    call ExecuteFunc("Probe_Math")
    call ExecuteFunc("Probe_R2I")
    call Probe_P("g2 done S end")
    call PreloadGenEnd("jass-pure2-g2.txt")
    call PreloadGenClear()
    call PreloadGenStart()
    call ExecuteFunc("Probe_Parse")
    call ExecuteFunc("Probe_StringsLong")
    call Probe_P("g3 done S end")
    call PreloadGenEnd("jass-pure2-g3.txt")
    call PreloadGenClear()
    call PreloadGenStart()
    call ExecuteFunc("Probe_HtFlush")
    call ExecuteFunc("Probe_GcFlush")
    call ExecuteFunc("Probe_Handles")
    call ExecuteFunc("Probe_Trig")
    call ExecuteFunc("Probe_Trig2")
    call ExecuteFunc("Probe_Trig4")
    call ExecuteFunc("Probe_TrigOrder")
    call ExecuteFunc("Probe_Arr")
    call ExecuteFunc("Probe_ExecA")
    call ExecuteFunc("Probe_ExecD")
    call Probe_P("g4 done S end")
    call PreloadGenEnd("jass-pure2-g4.txt")
endfunction

function Probe_Risky takes nothing returns nothing
    call PreloadGenClear()
    call PreloadGenStart()
    call ExecuteFunc("Probe_Uninit1")
    call ExecuteFunc("Probe_Uninit2")
    call ExecuteFunc("Probe_Uninit3")
    call ExecuteFunc("Probe_Uninit4")
    call ExecuteFunc("Probe_Uninit5")
    call Probe_P("g5 done S end")
    call PreloadGenEnd("jass-pure2-g5.txt")
    call PreloadGenClear()
    call PreloadGenStart()
    call ExecuteFunc("Probe_ArrOob1")
    call ExecuteFunc("Probe_ArrOob2")
    call ExecuteFunc("Probe_ArrOob3")
    call Probe_P("g6 done S end")
    call PreloadGenEnd("jass-pure2-g6.txt")
    call PreloadGenClear()
    call PreloadGenStart()
    call ExecuteFunc("Probe_Rec1")
    call ExecuteFunc("Probe_Rec2")
    call ExecuteFunc("Probe_Rec3")
    call ExecuteFunc("Probe_Rec4")
    call Probe_P("g7 done S end")
    call PreloadGenEnd("jass-pure2-g7.txt")
    call PreloadGenClear()
    call PreloadGenStart()
    call ExecuteFunc("Probe_Op1")
    call ExecuteFunc("Probe_Op2")
    call ExecuteFunc("Probe_Op3")
    call ExecuteFunc("Probe_Op4")
    call ExecuteFunc("Probe_OpReport")
    call Probe_P("g8 done S end")
    call PreloadGenEnd("jass-pure2-g8.txt")
    call PreloadGenClear()
    call PreloadGenStart()
    call ExecuteFunc("Probe_ExecB")
    call ExecuteFunc("Probe_ExecC")
    call Probe_P("g9 done S end")
    call PreloadGenEnd("jass-pure2-g9.txt")
    call PreloadGenClear()
    call PreloadGenStart()
    call ExecuteFunc("Probe_Trig3")
    call ExecuteFunc("Probe_Trig5")
    call Probe_P("g10 done S end")
    call PreloadGenEnd("jass-pure2-g10.txt")
    call PreloadGenClear()
    call PreloadGenStart()
    call ExecuteFunc("Probe_DzMin")
    call Probe_P("g11 done S end")
    call PreloadGenEnd("jass-pure2-g11.txt")
    call PreloadGenClear()
    call PreloadGenStart()
    call ExecuteFunc("Probe_Rec5")
    call Probe_P("g12 done S end")
    call PreloadGenEnd("jass-pure2-g12.txt")
endfunction

function Probe_Exec0 takes nothing returns nothing
    call PreloadGenClear()
    call PreloadGenStart()
    call ExecuteFunc("Probe_ExecE")
endfunction

function Probe_Exec0End takes nothing returns nothing
    call Probe_P("g0 done S end")
    call PreloadGenEnd("jass-pure2-g0.txt")
endfunction

function Probe_Final takes nothing returns nothing
    call PreloadGenClear()
    call PreloadGenStart()
    call Probe_End()
endfunction

function Probe_Start takes nothing returns nothing
    call PreloadGenClear()
    call PreloadGenStart()
    call TimerStart(CreateTimer(), 0.5, false, function Probe_Exec0)
    call TimerStart(CreateTimer(), 1.5, false, function Probe_Exec0End)
    call TimerStart(CreateTimer(), 2.0, false, function Probe_Safe)
    call TimerStart(CreateTimer(), 4.0, false, function Probe_Risky)
    call TimerStart(CreateTimer(), 6.0, false, function Probe_Final)
endfunction
