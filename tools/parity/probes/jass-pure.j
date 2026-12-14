//===========================================================================
// PROBE (JASS discovery): pure natives with no world state, many rows per run. Strings (SubString, StringLength,
// StringCase, StringHash, I2S, R2S, R2SW), integer and real arithmetic (division, overflow, octal and rawcode
// literals, real == tolerance), math natives (Pow, SquareRoot, Atan2, Asin, ModuloInteger), conversions (OrderId,
// UnitId2String, GetObjectName) and the hashtable and game cache contracts (type slots, missing keys, flushes, key
// case). Each section runs in its own ExecuteFunc thread, so a thread crash costs only that section and shows as a
// missing "end" row. Values print in brackets; <null> marks a null string.
// Run: python3 tools/parity/probes/jass-multi.py tools/parity/probes/jass-pure.j build/jass/jass-pure
//
// globals
//     hashtable probe_ht = null
//     gamecache probe_gc = null
//     integer probe_count = 0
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

function Probe_Strings takes nothing returns nothing
    local string n = null
    call Probe_P("strings begin")
    call Probe_S("sub_2_4", SubString("abcdef", 2, 4))
    call Probe_S("sub_m1_3", SubString("abcdef", -1, 3))
    call Probe_S("sub_2_100", SubString("abcdef", 2, 100))
    call Probe_S("sub_4_2", SubString("abcdef", 4, 2))
    call Probe_S("sub_6_6", SubString("abcdef", 6, 6))
    call Probe_S("sub_7_9", SubString("abcdef", 7, 9))
    call Probe_S("sub_0_0", SubString("abcdef", 0, 0))
    call Probe_S("sub_3_3", SubString("abcdef", 3, 3))
    call Probe_S("sub_m5_m1", SubString("abcdef", -5, -1))
    call Probe_S("sub_empty", SubString("", 0, 1))
    call Probe_S("sub_null", SubString(n, 0, 1))
    call Probe_I("sub_utf8_0_1_len", StringLength(SubString("äb", 0, 1)))
    call Probe_S("sub_utf8_0_2", SubString("äb", 0, 2))
    call Probe_I("len_null", StringLength(n))
    call Probe_I("len_empty", StringLength(""))
    call Probe_I("len_utf8", StringLength("äöü"))
    call Probe_I("len_colour", StringLength("|cffff0000a|r"))
    call Probe_S("case_up", StringCase("aBc1_z", true))
    call Probe_S("case_low", StringCase("aBc1_Z", false))
    call Probe_S("case_utf8", StringCase("äÖ", true))
    call Probe_S("case_null", StringCase(n, true))
    call Probe_I("hash_abc", StringHash("abc"))
    call Probe_I("hash_ABC", StringHash("ABC"))
    call Probe_I("hash_empty", StringHash(""))
    call Probe_I("hash_null", StringHash(n))
    call Probe_I("hash_slash", StringHash("a/b"))
    call Probe_I("hash_bslash", StringHash("a\\b"))
    call Probe_I("hash_long", StringHash("The quick brown fox jumps over the lazy dog"))
    call Probe_I("hash_digits", StringHash("1234567890"))
    call Probe_S("i2s_min", I2S(-2147483647 - 1))
    call Probe_S("i2s_neg", I2S(-5))
    call Probe_S("r2s_0005", R2S(0.0005))
    call Probe_S("r2s_0015", R2S(0.0015))
    call Probe_S("r2s_m0004", R2S(-0.0004))
    call Probe_S("r2s_neg0", R2S(-0.0))
    call Probe_S("r2s_1e10", R2S(10000000000.0))
    call Probe_S("r2s_big", R2S(123456789.0))
    call Probe_S("r2s_huge", R2S(Pow(10.0, 30.0)))
    call Probe_S("r2s_tiny", R2S(0.0000001))
    call Probe_S("r2s_2_5", R2S(2.5))
    call Probe_S("r2s_1_0005", R2S(1.0005))
    call Probe_S("r2s_m1_9995", R2S(-1.9995))
    call Probe_S("r2sw_10p", R2SW(1.5, 0, 10))
    call Probe_S("r2sw_20p", R2SW(1.5, 0, 20))
    call Probe_S("r2sw_mw", R2SW(1.5, -5, 2))
    call Probe_S("r2sw_w20", R2SW(-1.5, 20, 2))
    call Probe_S("r2sw_big", R2SW(123456789.0, 0, 2))
    call Probe_S("cat_null", "a" + n + "b")
    call Probe_S("cat_nullnull", n + n)
    call Probe_P("eq_null_empty=" + Probe_B(n == ""))
    call Probe_P("eq_empty_null=" + Probe_B("" == n))
    call Probe_P("eq_case=" + Probe_B("a" == "A"))
    call Probe_P("ne_null_empty=" + Probe_B(n != ""))
    call Probe_I("s2i_neg0", S2I("-0"))
    call Probe_I("s2i_plus", S2I("+7"))
    call Probe_I("s2i_hex", S2I("0x1F"))
    call Probe_I("s2i_dollar", S2I("$1F"))
    call Probe_I("s2i_null", S2I(n))
    call Probe_R("s2r_null", S2R(n))
    call Probe_P("strings end")
endfunction

function Probe_Math takes nothing returns nothing
    local integer a = 2147483647
    local integer z = 0
    call Probe_P("math begin")
    call Probe_I("div_m7_3", -7 / 3)
    call Probe_I("div_7_m3", 7 / -3)
    call Probe_I("div_m7_m3", -7 / -3)
    call Probe_I("mod_m7_3", ModuloInteger(-7, 3))
    call Probe_I("mod_7_m3", ModuloInteger(7, -3))
    call Probe_I("mod_m7_m3", ModuloInteger(-7, -3))
    call Probe_I("mod_6_3", ModuloInteger(6, 3))
    call Probe_R("modr_m7_5_2", ModuloReal(-7.5, 2.0))
    call Probe_R("modr_7_5_m2", ModuloReal(7.5, -2.0))
    call Probe_I("ovf_add", a + 1)
    call Probe_I("ovf_mul", a * 2)
    call Probe_I("ovf_neg", -(a + 1))
    call Probe_I("ovf_sub", (-a - 1) - 1)
    call Probe_I("lit_octal", 010)
    call Probe_I("lit_hex", 0x1F)
    call Probe_I("lit_dollar", $1F)
    call Probe_I("lit_char", 'A')
    call Probe_I("lit_raw", 'hfoo')
    call Probe_I("r2i_m1_7", R2I(-1.7))
    call Probe_I("r2i_1_9999999", R2I(1.9999999))
    call Probe_I("r2i_0_9999", R2I(0.9999))
    call Probe_R("i2r_max", I2R(a))
    call Probe_R("intdiv_real", 7 / 2)
    call Probe_R("realdiv_mix", 7 / 2.0)
    call Probe_R("pow_2_05", Pow(2.0, 0.5))
    call Probe_R("pow_0_0", Pow(0.0, 0.0))
    call Probe_R("pow_m2_3", Pow(-2.0, 3.0))
    call Probe_R("pow_m2_05", Pow(-2.0, 0.5))
    call Probe_R("pow_0_m1", Pow(0.0, -1.0))
    call Probe_R("sqrt_2", SquareRoot(2.0))
    call Probe_R("sqrt_m1", SquareRoot(-1.0))
    call Probe_R("atan2_0_0", Atan2(0.0, 0.0))
    call Probe_R("atan2_0_m1", Atan2(0.0, -1.0))
    call Probe_R("atan2_m0_m1", Atan2(-0.0, -1.0))
    call Probe_R("atan_inf", Atan(Pow(10.0, 30.0)))
    call Probe_R("asin_2", Asin(2.0))
    call Probe_R("acos_2", Acos(2.0))
    call Probe_R("acos_m2", Acos(-2.0))
    call Probe_R("asin_m2", Asin(-2.0))
    call Probe_R("tan_pi2", Tan(bj_PI / 2.0))
    call Probe_R("sin_big", Sin(100000.0))
    call Probe_R("deg2rad", Deg2Rad(180.0))
    call Probe_R("rad2deg", Rad2Deg(1.0))
    call Probe_R("bj_pi", bj_PI)
    call Probe_R("bj_e", bj_E)
    call Probe_P("req_1_10005=" + Probe_B(1.0 == 1.0005))
    call Probe_P("req_1_1001=" + Probe_B(1.0 == 1.001))
    call Probe_P("req_1_10001=" + Probe_B(1.0 == 1.0001))
    call Probe_P("req_1_100001=" + Probe_B(1.0 == 1.00001))
    call Probe_P("rne_1_10001=" + Probe_B(1.0 != 1.0001))
    call Probe_P("rne_1_100001=" + Probe_B(1.0 != 1.00001))
    call Probe_P("req_big=" + Probe_B(1000000.0 == 1000000.1))
    call Probe_P("req_0_1e5=" + Probe_B(0.0 == 0.00001))
    call Probe_P("rlt_1_10001=" + Probe_B(1.0 < 1.0001))
    call Probe_P("rle_10001_1=" + Probe_B(1.0001 <= 1.0))
    call Probe_P("rge_1_10001=" + Probe_B(1.0 >= 1.0001))
    call Probe_P("req_sum=" + Probe_B(0.1 + 0.2 == 0.3))
    call Probe_P("req_int=" + Probe_B(1 == 1.0))
    call Probe_I("rand_eq", GetRandomInt(5, 5))
    call Probe_R("randr_eq", GetRandomReal(2.5, 2.5))
    call Probe_I("iabs", IAbsBJ(-5))
    call Probe_I("imin", IMinBJ(3, -2))
    call Probe_P("math end")
endfunction

function Probe_Convert takes nothing returns nothing
    call Probe_P("convert begin")
    call Probe_I("orderid_move", OrderId("move"))
    call Probe_I("orderid_MOVE", OrderId("MOVE"))
    call Probe_I("orderid_bad", OrderId("nosuchorder"))
    call Probe_I("orderid_empty", OrderId(""))
    call Probe_S("orderstr_move", OrderId2String(851986))
    call Probe_S("orderstr_0", OrderId2String(0))
    call Probe_S("orderstr_bad", OrderId2String(123))
    call Probe_S("orderstr_smart", OrderId2String(851971))
    call Probe_S("orderstr_attack", OrderId2String(851983))
    call Probe_S("orderstr_train", OrderId2String('hfoo'))
    call Probe_S("unitstr_hfoo", UnitId2String('hfoo'))
    call Probe_S("unitstr_bad", UnitId2String('XXXX'))
    call Probe_I("unitid_footman", UnitId("footman"))
    call Probe_I("unitid_hfoo", UnitId("hfoo"))
    call Probe_S("abilstr_AHbz", AbilityId2String('AHbz'))
    call Probe_I("abilid_bad", AbilityId("nosuch"))
    call Probe_S("name_hfoo", GetObjectName('hfoo'))
    call Probe_S("name_AHbz", GetObjectName('AHbz'))
    call Probe_S("name_ratc", GetObjectName('ratc'))
    call Probe_S("name_Rhme", GetObjectName('Rhme'))
    call Probe_S("name_bad", GetObjectName('XXXX'))
    call Probe_S("name_0", GetObjectName(0))
    call Probe_S("loc_key", GetLocalizedString("COLON_GOLD"))
    call Probe_S("loc_bad", GetLocalizedString("NO_SUCH_KEY_XYZ"))
    call Probe_S("loc_empty", GetLocalizedString(""))
    call Probe_I("hotkey_bad", GetLocalizedHotkey("NO_SUCH_KEY_XYZ"))
    call Probe_P("convert end")
endfunction

function Probe_Hashtable takes nothing returns nothing
    local hashtable ht = InitHashtable()
    local hashtable nh = null
    local timer t = CreateTimer()
    call Probe_P("ht begin")
    call Probe_I("ht_missing", LoadInteger(ht, 0, 0))
    call Probe_S("ht_missing_str", LoadStr(ht, 0, 0))
    call Probe_P("ht_missing_bool=" + Probe_B(LoadBoolean(ht, 0, 0)))
    call Probe_P("ht_missing_handle=" + Probe_B(LoadTimerHandle(ht, 0, 0) == null))
    call SaveInteger(ht, 1, 2, 5)
    call Probe_R("ht_int_as_real", LoadReal(ht, 1, 2))
    call Probe_P("ht_have_real=" + Probe_B(HaveSavedReal(ht, 1, 2)))
    call Probe_P("ht_have_int=" + Probe_B(HaveSavedInteger(ht, 1, 2)))
    call SaveReal(ht, 1, 2, 1.5)
    call Probe_I("ht_int_after_real", LoadInteger(ht, 1, 2))
    call SaveBoolean(ht, 1, 2, true)
    call Probe_I("ht_int_after_bool", LoadInteger(ht, 1, 2))
    call SaveStr(ht, 1, 2, "x")
    call Probe_I("ht_int_after_str", LoadInteger(ht, 1, 2))
    call Probe_P("ht_have_str=" + Probe_B(HaveSavedString(ht, 1, 2)))
    call SaveStr(ht, 1, 3, null)
    call Probe_P("ht_have_nullstr=" + Probe_B(HaveSavedString(ht, 1, 3)))
    call Probe_S("ht_load_nullstr", LoadStr(ht, 1, 3))
    call SaveStr(ht, 1, 4, "")
    call Probe_P("ht_have_emptystr=" + Probe_B(HaveSavedString(ht, 1, 4)))
    call SaveTimerHandle(ht, 1, 2, t)
    call Probe_P("ht_have_handle=" + Probe_B(HaveSavedHandle(ht, 1, 2)))
    call Probe_P("ht_timer_back=" + Probe_B(LoadTimerHandle(ht, 1, 2) == t))
    call Probe_P("ht_wrongtype=" + Probe_B(LoadLocationHandle(ht, 1, 2) == null))
    call Probe_P("ht_wrongtype_trig=" + Probe_B(LoadTriggerHandle(ht, 1, 2) == null))
    call Probe_I("ht_int_after_handle", LoadInteger(ht, 1, 2))
    call SaveTimerHandle(ht, 1, 5, null)
    call Probe_P("ht_have_nullhandle=" + Probe_B(HaveSavedHandle(ht, 1, 5)))
    call SaveInteger(ht, 1, 6, 0)
    call Probe_P("ht_have_zero=" + Probe_B(HaveSavedInteger(ht, 1, 6)))
    call RemoveSavedInteger(ht, 1, 2)
    call Probe_P("ht_removed_int=" + Probe_B(HaveSavedInteger(ht, 1, 2)))
    call Probe_P("ht_removed_int_real_kept=" + Probe_B(HaveSavedReal(ht, 1, 2)))
    call RemoveSavedHandle(ht, 1, 2)
    call Probe_P("ht_removed_handle=" + Probe_B(HaveSavedHandle(ht, 1, 2)))
    call SaveInteger(ht, -1, -2147483647 - 1, 9)
    call Probe_I("ht_negkeys", LoadInteger(ht, -1, -2147483647 - 1))
    call FlushChildHashtable(ht, 1)
    call Probe_P("ht_flushchild=" + Probe_B(HaveSavedReal(ht, 1, 2)))
    call Probe_I("ht_flushchild_other", LoadInteger(ht, -1, -2147483647 - 1))
    call SaveInteger(ht, 1, 2, 7)
    call Probe_I("ht_after_flushchild", LoadInteger(ht, 1, 2))
    call FlushParentHashtable(ht)
    call Probe_I("ht_after_flushparent", LoadInteger(ht, 1, 2))
    call SaveInteger(ht, 1, 2, 8)
    call Probe_I("ht_save_after_flushparent", LoadInteger(ht, 1, 2))
    call Probe_I("ht_null_load", LoadInteger(nh, 1, 2))
    call Probe_P("ht_null_have=" + Probe_B(HaveSavedInteger(nh, 1, 2)))
    call Probe_P("ht end")
endfunction

function Probe_GameCache takes nothing returns nothing
    local gamecache gc = InitGameCache("probe.w3v")
    local gamecache gc2 = InitGameCache("probe.w3v")
    local gamecache gc3 = InitGameCache("PROBE.W3V")
    call Probe_P("gc begin")
    call Probe_P("gc_same=" + Probe_B(gc == gc2))
    call Probe_P("gc_same_case=" + Probe_B(gc == gc3))
    call Probe_P("gc_null=" + Probe_B(gc == null))
    call Probe_I("gc_missing", GetStoredInteger(gc, "m", "k"))
    call Probe_S("gc_missing_str", GetStoredString(gc, "m", "k"))
    call StoreInteger(gc, "m", "k", 5)
    call Probe_I("gc_int", GetStoredInteger(gc, "m", "k"))
    call Probe_I("gc_int_case", GetStoredInteger(gc, "M", "K"))
    call Probe_R("gc_int_as_real", GetStoredReal(gc, "m", "k"))
    call Probe_P("gc_have_int=" + Probe_B(HaveStoredInteger(gc, "m", "k")))
    call Probe_P("gc_have_real=" + Probe_B(HaveStoredReal(gc, "m", "k")))
    call StoreReal(gc, "m", "k", 2.5)
    call Probe_I("gc_int_after_real", GetStoredInteger(gc, "m", "k"))
    call StoreString(gc, "m", "s", "hello")
    call Probe_S("gc_str", GetStoredString(gc, "m", "s"))
    call Probe_P("gc_have_str=" + Probe_B(HaveStoredString(gc, "m", "s")))
    call Probe_P("gc_storestr_ret=" + Probe_B(StoreString(gc, "m", "s2", "")))
    call Probe_P("gc_have_emptystr=" + Probe_B(HaveStoredString(gc, "m", "s2")))
    call StoreBoolean(gc, "m", "b", true)
    call Probe_P("gc_bool=" + Probe_B(GetStoredBoolean(gc, "m", "b")))
    call Probe_I("gc_bool_as_int", GetStoredInteger(gc, "m", "b"))
    call StoreInteger(gc, "", "", 3)
    call Probe_I("gc_emptykeys", GetStoredInteger(gc, "", ""))
    call StoreInteger(gc, "a b", "c\\d", 4)
    call Probe_I("gc_oddkeys", GetStoredInteger(gc, "a b", "c\\d"))
    call Probe_I("gc_oddkeys_slash", GetStoredInteger(gc, "a b", "c/d"))
    call FlushStoredInteger(gc, "m", "k")
    call Probe_P("gc_flushint=" + Probe_B(HaveStoredInteger(gc, "m", "k")))
    call Probe_P("gc_flushint_real=" + Probe_B(HaveStoredReal(gc, "m", "k")))
    call FlushStoredMission(gc, "m")
    call Probe_P("gc_flushmission=" + Probe_B(HaveStoredString(gc, "m", "s")))
    call Probe_I("gc_other_mission", GetStoredInteger(gc, "", ""))
    call FlushGameCache(gc)
    call Probe_I("gc_after_flush", GetStoredInteger(gc, "", ""))
    call StoreInteger(gc, "m", "k", 6)
    call Probe_I("gc_store_after_flush", GetStoredInteger(gc, "m", "k"))
    set gc2 = InitGameCache("probe.w3v")
    call Probe_P("gc_reinit_same=" + Probe_B(gc == gc2))
    call Probe_I("gc_reinit_value", GetStoredInteger(gc2, "m", "k"))
    call Probe_P("gc end")
endfunction

function Probe_Exec takes nothing returns nothing
    call Probe_P("exec begin")
    call ExecuteFunc("Probe_NoSuchFunction")
    call Probe_P("exec_missing_survived")
    call ExecuteFunc("probe_p")
    call Probe_P("exec_case_survived")
    call Probe_P("exec end")
endfunction

function Probe_Run takes nothing returns nothing
    call ExecuteFunc("Probe_Strings")
    call ExecuteFunc("Probe_Math")
    call ExecuteFunc("Probe_Convert")
    call ExecuteFunc("Probe_Hashtable")
    call ExecuteFunc("Probe_GameCache")
    call ExecuteFunc("Probe_Exec")
    call Probe_P("done S end")
    call PreloadGenEnd("jass-pure.txt")
endfunction

function Probe_Start takes nothing returns nothing
    call PreloadGenClear()
    call PreloadGenStart()
    call TimerStart(CreateTimer(), 0.5, false, function Probe_Run)
endfunction
