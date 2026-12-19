//===========================================================================
// PROBE: how 1.29.2 groups an expression (issue #3036). Every expression that jass-grammar.py found to compile prints
// its value for each row of operands, a changing slowest, and the Side rows print which operands a chain of and/or
// evaluates. A remainder by zero runs in a thread of its own: it is 0 and the thread goes on, where a division ends it.
// Run: python3 tools/oww.py parity jass-precedence --ensure
//
// globals
//     string probe_seen = ""
//     integer probe_zero = 0
// endglobals
//===========================================================================
function Probe_P takes string s returns nothing
    call Preload("PROBE " + s)
endfunction

function Probe_B takes boolean b returns string
    if b then
        return "1"
    endif
    return "0"
endfunction

function Probe_Side takes string tag, boolean value returns boolean
    set probe_seen = probe_seen + tag
    return value
endfunction

function Probe_E0 takes integer i, integer j returns integer
    return i + j
endfunction

function Probe_E1 takes boolean a, boolean b, boolean c returns boolean
    return a and b or c
endfunction

function Probe_E2 takes boolean a, boolean b, boolean c returns boolean
    return a or b and c
endfunction

function Probe_E3 takes boolean a, boolean b, boolean c, boolean d returns boolean
    return a and b or c and d
endfunction

function Probe_E4 takes boolean a, boolean b, boolean c, boolean d returns boolean
    return a or b and c or d
endfunction

function Probe_E5 takes boolean a, boolean b, boolean c, boolean d returns boolean
    return a and b and c or d
endfunction

function Probe_E6 takes boolean a, boolean b, boolean c, boolean d returns boolean
    return a or b or c and d
endfunction

function Probe_E7 takes boolean a, boolean b returns boolean
    return not a and b
endfunction

function Probe_E8 takes boolean a, boolean b returns boolean
    return not a or b
endfunction

function Probe_E9 takes boolean a, boolean b, boolean c returns boolean
    return not a and b or c
endfunction

function Probe_E10 takes boolean a, boolean b, boolean c returns boolean
    return a and not b or c
endfunction

function Probe_E11 takes boolean a, boolean b, boolean c returns boolean
    return a or not b and c
endfunction

function Probe_E12 takes boolean a returns boolean
    return not not a
endfunction

function Probe_E13 takes boolean a, boolean b, boolean c returns boolean
    return a == b and c
endfunction

function Probe_E14 takes boolean a, boolean b, boolean c returns boolean
    return a == b or c
endfunction

function Probe_E15 takes boolean a, boolean b, boolean c returns boolean
    return a and b == c
endfunction

function Probe_E16 takes boolean a, boolean b, boolean c returns boolean
    return a or b == c
endfunction

function Probe_E17 takes boolean a, boolean b, boolean c returns boolean
    return a != b and c
endfunction

function Probe_E18 takes boolean a, boolean b, boolean c returns boolean
    return a or b != c
endfunction

function Probe_E19 takes boolean a, boolean b, boolean c, boolean d returns boolean
    return a and b == c or d
endfunction

function Probe_E20 takes boolean a, boolean b returns boolean
    return a == not b
endfunction

function Probe_E21 takes boolean a, boolean b, boolean c returns boolean
    return a == not b and c
endfunction

function Probe_E22 takes boolean a, boolean b returns boolean
    return not a == b
endfunction

function Probe_E23 takes boolean a, boolean b, boolean c returns boolean
    return a == b == c
endfunction

function Probe_E24 takes boolean a, boolean b, boolean c returns boolean
    return a == b != c
endfunction

function Probe_E25 takes integer i, integer j, boolean a returns boolean
    return i < j == a
endfunction

function Probe_E26 takes integer i, integer j, boolean a returns boolean
    return a == i < j
endfunction

function Probe_E27 takes integer i, integer j, boolean a returns boolean
    return i == j == a
endfunction

function Probe_E28 takes integer i, integer j, boolean a returns boolean
    return i == j != a
endfunction

function Probe_E29 takes boolean a, boolean b, boolean c, boolean d returns boolean
    return a == b != c == d
endfunction

function Probe_E30 takes integer i, integer j, boolean a returns boolean
    return i < j != a
endfunction

function Probe_E31 takes integer i, integer j, boolean a returns boolean
    return i <= j == a
endfunction

function Probe_E32 takes integer i, integer j, integer k returns boolean
    return i < j == i > k
endfunction

function Probe_E33 takes integer i, integer j, integer k returns integer
    return i - j - k
endfunction

function Probe_E34 takes integer i, integer j, integer k returns integer
    return i - j + k
endfunction

function Probe_E35 takes integer i, integer j, integer k returns integer
    return i + j - k
endfunction

function Probe_E36 takes integer i, integer j, integer k returns integer
    return i / j * k
endfunction

function Probe_E37 takes integer i, integer j, integer k returns integer
    return i * j / k
endfunction

function Probe_E38 takes integer i, integer j, integer k returns integer
    return i / j / k
endfunction

function Probe_E39 takes integer i, integer j, integer k returns integer
    return i - j * k
endfunction

function Probe_E40 takes integer i, integer j, integer k returns integer
    return i * j - k
endfunction

function Probe_E41 takes integer i, integer j, integer k returns integer
    return i - j / k
endfunction

function Probe_E42 takes integer i, integer j, integer k returns integer
    return i / j - k
endfunction

function Probe_E43 takes integer i, integer j, integer k returns boolean
    return i + j < k
endfunction

function Probe_E44 takes integer i, integer j, integer k returns boolean
    return i < j + k
endfunction

function Probe_E45 takes integer i, integer j, integer k returns boolean
    return i - j == k
endfunction

function Probe_E46 takes string s, string t, string u returns boolean
    return s + t == u
endfunction

function Probe_E47 takes string s, string t, string u returns boolean
    return s == t + u
endfunction

function Probe_E48 takes integer i, integer j returns integer
    return -i + j
endfunction

function Probe_E49 takes integer i, integer j returns integer
    return -i - j
endfunction

function Probe_E50 takes integer i, integer j returns integer
    return -i * j
endfunction

function Probe_E51 takes integer i, integer j returns integer
    return -i / j
endfunction

function Probe_E52 takes integer i, integer j returns integer
    return i - -j
endfunction

function Probe_E53 takes integer i, integer j returns integer
    return i--j
endfunction

function Probe_E54 takes integer i, integer j returns integer
    return i * -j
endfunction

function Probe_E55 takes integer i, integer j returns integer
    return i * -j + i
endfunction

function Probe_E56 takes integer i returns integer
    return - -i
endfunction

function Probe_E57 takes integer i returns integer
    return --i
endfunction

function Probe_E58 takes integer i, integer j returns boolean
    return -i == j
endfunction

function Probe_E59 takes integer i, integer j returns boolean
    return i < -j
endfunction

function Probe_E60 takes integer i returns integer
    return +i
endfunction

function Probe_E61 takes integer i, integer j returns integer
    return i + +j
endfunction

function Probe_E62 takes real x, real y returns real
    return -x / y
endfunction

function Probe_E63 takes integer i, integer j returns integer
    return i % j
endfunction

function Probe_E64 takes integer i, integer j returns integer
    return i%j
endfunction

function Probe_E65 takes integer i, integer j, integer k returns integer
    return i % j * k
endfunction

function Probe_E66 takes integer i, integer j, integer k returns integer
    return i * j % k
endfunction

function Probe_E67 takes integer i, integer j, integer k returns integer
    return i / j % k
endfunction

function Probe_E68 takes integer i, integer j, integer k returns integer
    return i % j % k
endfunction

function Probe_E69 takes integer i, integer j, integer k returns integer
    return i - j % k
endfunction

function Probe_E70 takes integer i, integer j, integer k returns boolean
    return i % j == k
endfunction

function Probe_Values takes nothing returns nothing
    call Probe_P("i + j =" + " " + I2S(Probe_E0(7, 2)) + " " + I2S(Probe_E0(2, 7)) + " " + I2S(Probe_E0(3, 3)))
    call Probe_P("a and b or c =" + " " + Probe_B(Probe_E1(false, false, false)) + " " + Probe_B(Probe_E1(false, false, true)) + " " + Probe_B(Probe_E1(false, true, false)) + " " + Probe_B(Probe_E1(false, true, true)) + " " + Probe_B(Probe_E1(true, false, false)) + " " + Probe_B(Probe_E1(true, false, true)) + " " + Probe_B(Probe_E1(true, true, false)) + " " + Probe_B(Probe_E1(true, true, true)))
    call Probe_P("a or b and c =" + " " + Probe_B(Probe_E2(false, false, false)) + " " + Probe_B(Probe_E2(false, false, true)) + " " + Probe_B(Probe_E2(false, true, false)) + " " + Probe_B(Probe_E2(false, true, true)) + " " + Probe_B(Probe_E2(true, false, false)) + " " + Probe_B(Probe_E2(true, false, true)) + " " + Probe_B(Probe_E2(true, true, false)) + " " + Probe_B(Probe_E2(true, true, true)))
    call Probe_P("a and b or c and d =" + " " + Probe_B(Probe_E3(false, false, false, false)) + " " + Probe_B(Probe_E3(false, false, false, true)) + " " + Probe_B(Probe_E3(false, false, true, false)) + " " + Probe_B(Probe_E3(false, false, true, true)) + " " + Probe_B(Probe_E3(false, true, false, false)) + " " + Probe_B(Probe_E3(false, true, false, true)) + " " + Probe_B(Probe_E3(false, true, true, false)) + " " + Probe_B(Probe_E3(false, true, true, true)) + " " + Probe_B(Probe_E3(true, false, false, false)) + " " + Probe_B(Probe_E3(true, false, false, true)) + " " + Probe_B(Probe_E3(true, false, true, false)) + " " + Probe_B(Probe_E3(true, false, true, true)) + " " + Probe_B(Probe_E3(true, true, false, false)) + " " + Probe_B(Probe_E3(true, true, false, true)) + " " + Probe_B(Probe_E3(true, true, true, false)) + " " + Probe_B(Probe_E3(true, true, true, true)))
    call Probe_P("a or b and c or d =" + " " + Probe_B(Probe_E4(false, false, false, false)) + " " + Probe_B(Probe_E4(false, false, false, true)) + " " + Probe_B(Probe_E4(false, false, true, false)) + " " + Probe_B(Probe_E4(false, false, true, true)) + " " + Probe_B(Probe_E4(false, true, false, false)) + " " + Probe_B(Probe_E4(false, true, false, true)) + " " + Probe_B(Probe_E4(false, true, true, false)) + " " + Probe_B(Probe_E4(false, true, true, true)) + " " + Probe_B(Probe_E4(true, false, false, false)) + " " + Probe_B(Probe_E4(true, false, false, true)) + " " + Probe_B(Probe_E4(true, false, true, false)) + " " + Probe_B(Probe_E4(true, false, true, true)) + " " + Probe_B(Probe_E4(true, true, false, false)) + " " + Probe_B(Probe_E4(true, true, false, true)) + " " + Probe_B(Probe_E4(true, true, true, false)) + " " + Probe_B(Probe_E4(true, true, true, true)))
    call Probe_P("a and b and c or d =" + " " + Probe_B(Probe_E5(false, false, false, false)) + " " + Probe_B(Probe_E5(false, false, false, true)) + " " + Probe_B(Probe_E5(false, false, true, false)) + " " + Probe_B(Probe_E5(false, false, true, true)) + " " + Probe_B(Probe_E5(false, true, false, false)) + " " + Probe_B(Probe_E5(false, true, false, true)) + " " + Probe_B(Probe_E5(false, true, true, false)) + " " + Probe_B(Probe_E5(false, true, true, true)) + " " + Probe_B(Probe_E5(true, false, false, false)) + " " + Probe_B(Probe_E5(true, false, false, true)) + " " + Probe_B(Probe_E5(true, false, true, false)) + " " + Probe_B(Probe_E5(true, false, true, true)) + " " + Probe_B(Probe_E5(true, true, false, false)) + " " + Probe_B(Probe_E5(true, true, false, true)) + " " + Probe_B(Probe_E5(true, true, true, false)) + " " + Probe_B(Probe_E5(true, true, true, true)))
    call Probe_P("a or b or c and d =" + " " + Probe_B(Probe_E6(false, false, false, false)) + " " + Probe_B(Probe_E6(false, false, false, true)) + " " + Probe_B(Probe_E6(false, false, true, false)) + " " + Probe_B(Probe_E6(false, false, true, true)) + " " + Probe_B(Probe_E6(false, true, false, false)) + " " + Probe_B(Probe_E6(false, true, false, true)) + " " + Probe_B(Probe_E6(false, true, true, false)) + " " + Probe_B(Probe_E6(false, true, true, true)) + " " + Probe_B(Probe_E6(true, false, false, false)) + " " + Probe_B(Probe_E6(true, false, false, true)) + " " + Probe_B(Probe_E6(true, false, true, false)) + " " + Probe_B(Probe_E6(true, false, true, true)) + " " + Probe_B(Probe_E6(true, true, false, false)) + " " + Probe_B(Probe_E6(true, true, false, true)) + " " + Probe_B(Probe_E6(true, true, true, false)) + " " + Probe_B(Probe_E6(true, true, true, true)))
    call Probe_P("not a and b =" + " " + Probe_B(Probe_E7(false, false)) + " " + Probe_B(Probe_E7(false, true)) + " " + Probe_B(Probe_E7(true, false)) + " " + Probe_B(Probe_E7(true, true)))
    call Probe_P("not a or b =" + " " + Probe_B(Probe_E8(false, false)) + " " + Probe_B(Probe_E8(false, true)) + " " + Probe_B(Probe_E8(true, false)) + " " + Probe_B(Probe_E8(true, true)))
    call Probe_P("not a and b or c =" + " " + Probe_B(Probe_E9(false, false, false)) + " " + Probe_B(Probe_E9(false, false, true)) + " " + Probe_B(Probe_E9(false, true, false)) + " " + Probe_B(Probe_E9(false, true, true)) + " " + Probe_B(Probe_E9(true, false, false)) + " " + Probe_B(Probe_E9(true, false, true)) + " " + Probe_B(Probe_E9(true, true, false)) + " " + Probe_B(Probe_E9(true, true, true)))
    call Probe_P("a and not b or c =" + " " + Probe_B(Probe_E10(false, false, false)) + " " + Probe_B(Probe_E10(false, false, true)) + " " + Probe_B(Probe_E10(false, true, false)) + " " + Probe_B(Probe_E10(false, true, true)) + " " + Probe_B(Probe_E10(true, false, false)) + " " + Probe_B(Probe_E10(true, false, true)) + " " + Probe_B(Probe_E10(true, true, false)) + " " + Probe_B(Probe_E10(true, true, true)))
    call Probe_P("a or not b and c =" + " " + Probe_B(Probe_E11(false, false, false)) + " " + Probe_B(Probe_E11(false, false, true)) + " " + Probe_B(Probe_E11(false, true, false)) + " " + Probe_B(Probe_E11(false, true, true)) + " " + Probe_B(Probe_E11(true, false, false)) + " " + Probe_B(Probe_E11(true, false, true)) + " " + Probe_B(Probe_E11(true, true, false)) + " " + Probe_B(Probe_E11(true, true, true)))
    call Probe_P("not not a =" + " " + Probe_B(Probe_E12(false)) + " " + Probe_B(Probe_E12(true)))
    call Probe_P("a == b and c =" + " " + Probe_B(Probe_E13(false, false, false)) + " " + Probe_B(Probe_E13(false, false, true)) + " " + Probe_B(Probe_E13(false, true, false)) + " " + Probe_B(Probe_E13(false, true, true)) + " " + Probe_B(Probe_E13(true, false, false)) + " " + Probe_B(Probe_E13(true, false, true)) + " " + Probe_B(Probe_E13(true, true, false)) + " " + Probe_B(Probe_E13(true, true, true)))
    call Probe_P("a == b or c =" + " " + Probe_B(Probe_E14(false, false, false)) + " " + Probe_B(Probe_E14(false, false, true)) + " " + Probe_B(Probe_E14(false, true, false)) + " " + Probe_B(Probe_E14(false, true, true)) + " " + Probe_B(Probe_E14(true, false, false)) + " " + Probe_B(Probe_E14(true, false, true)) + " " + Probe_B(Probe_E14(true, true, false)) + " " + Probe_B(Probe_E14(true, true, true)))
    call Probe_P("a and b == c =" + " " + Probe_B(Probe_E15(false, false, false)) + " " + Probe_B(Probe_E15(false, false, true)) + " " + Probe_B(Probe_E15(false, true, false)) + " " + Probe_B(Probe_E15(false, true, true)) + " " + Probe_B(Probe_E15(true, false, false)) + " " + Probe_B(Probe_E15(true, false, true)) + " " + Probe_B(Probe_E15(true, true, false)) + " " + Probe_B(Probe_E15(true, true, true)))
    call Probe_P("a or b == c =" + " " + Probe_B(Probe_E16(false, false, false)) + " " + Probe_B(Probe_E16(false, false, true)) + " " + Probe_B(Probe_E16(false, true, false)) + " " + Probe_B(Probe_E16(false, true, true)) + " " + Probe_B(Probe_E16(true, false, false)) + " " + Probe_B(Probe_E16(true, false, true)) + " " + Probe_B(Probe_E16(true, true, false)) + " " + Probe_B(Probe_E16(true, true, true)))
    call Probe_P("a != b and c =" + " " + Probe_B(Probe_E17(false, false, false)) + " " + Probe_B(Probe_E17(false, false, true)) + " " + Probe_B(Probe_E17(false, true, false)) + " " + Probe_B(Probe_E17(false, true, true)) + " " + Probe_B(Probe_E17(true, false, false)) + " " + Probe_B(Probe_E17(true, false, true)) + " " + Probe_B(Probe_E17(true, true, false)) + " " + Probe_B(Probe_E17(true, true, true)))
    call Probe_P("a or b != c =" + " " + Probe_B(Probe_E18(false, false, false)) + " " + Probe_B(Probe_E18(false, false, true)) + " " + Probe_B(Probe_E18(false, true, false)) + " " + Probe_B(Probe_E18(false, true, true)) + " " + Probe_B(Probe_E18(true, false, false)) + " " + Probe_B(Probe_E18(true, false, true)) + " " + Probe_B(Probe_E18(true, true, false)) + " " + Probe_B(Probe_E18(true, true, true)))
    call Probe_P("a and b == c or d =" + " " + Probe_B(Probe_E19(false, false, false, false)) + " " + Probe_B(Probe_E19(false, false, false, true)) + " " + Probe_B(Probe_E19(false, false, true, false)) + " " + Probe_B(Probe_E19(false, false, true, true)) + " " + Probe_B(Probe_E19(false, true, false, false)) + " " + Probe_B(Probe_E19(false, true, false, true)) + " " + Probe_B(Probe_E19(false, true, true, false)) + " " + Probe_B(Probe_E19(false, true, true, true)) + " " + Probe_B(Probe_E19(true, false, false, false)) + " " + Probe_B(Probe_E19(true, false, false, true)) + " " + Probe_B(Probe_E19(true, false, true, false)) + " " + Probe_B(Probe_E19(true, false, true, true)) + " " + Probe_B(Probe_E19(true, true, false, false)) + " " + Probe_B(Probe_E19(true, true, false, true)) + " " + Probe_B(Probe_E19(true, true, true, false)) + " " + Probe_B(Probe_E19(true, true, true, true)))
    call Probe_P("a == not b =" + " " + Probe_B(Probe_E20(false, false)) + " " + Probe_B(Probe_E20(false, true)) + " " + Probe_B(Probe_E20(true, false)) + " " + Probe_B(Probe_E20(true, true)))
    call Probe_P("a == not b and c =" + " " + Probe_B(Probe_E21(false, false, false)) + " " + Probe_B(Probe_E21(false, false, true)) + " " + Probe_B(Probe_E21(false, true, false)) + " " + Probe_B(Probe_E21(false, true, true)) + " " + Probe_B(Probe_E21(true, false, false)) + " " + Probe_B(Probe_E21(true, false, true)) + " " + Probe_B(Probe_E21(true, true, false)) + " " + Probe_B(Probe_E21(true, true, true)))
    call Probe_P("not a == b =" + " " + Probe_B(Probe_E22(false, false)) + " " + Probe_B(Probe_E22(false, true)) + " " + Probe_B(Probe_E22(true, false)) + " " + Probe_B(Probe_E22(true, true)))
    call Probe_P("a == b == c =" + " " + Probe_B(Probe_E23(false, false, false)) + " " + Probe_B(Probe_E23(false, false, true)) + " " + Probe_B(Probe_E23(false, true, false)) + " " + Probe_B(Probe_E23(false, true, true)) + " " + Probe_B(Probe_E23(true, false, false)) + " " + Probe_B(Probe_E23(true, false, true)) + " " + Probe_B(Probe_E23(true, true, false)) + " " + Probe_B(Probe_E23(true, true, true)))
    call Probe_P("a == b != c =" + " " + Probe_B(Probe_E24(false, false, false)) + " " + Probe_B(Probe_E24(false, false, true)) + " " + Probe_B(Probe_E24(false, true, false)) + " " + Probe_B(Probe_E24(false, true, true)) + " " + Probe_B(Probe_E24(true, false, false)) + " " + Probe_B(Probe_E24(true, false, true)) + " " + Probe_B(Probe_E24(true, true, false)) + " " + Probe_B(Probe_E24(true, true, true)))
    call Probe_P("i < j == a =" + " " + Probe_B(Probe_E25(7, 2, false)) + " " + Probe_B(Probe_E25(7, 2, true)) + " " + Probe_B(Probe_E25(2, 7, false)) + " " + Probe_B(Probe_E25(2, 7, true)) + " " + Probe_B(Probe_E25(3, 3, false)) + " " + Probe_B(Probe_E25(3, 3, true)))
    call Probe_P("a == i < j =" + " " + Probe_B(Probe_E26(7, 2, false)) + " " + Probe_B(Probe_E26(7, 2, true)) + " " + Probe_B(Probe_E26(2, 7, false)) + " " + Probe_B(Probe_E26(2, 7, true)) + " " + Probe_B(Probe_E26(3, 3, false)) + " " + Probe_B(Probe_E26(3, 3, true)))
    call Probe_P("i == j == a =" + " " + Probe_B(Probe_E27(7, 2, false)) + " " + Probe_B(Probe_E27(7, 2, true)) + " " + Probe_B(Probe_E27(2, 7, false)) + " " + Probe_B(Probe_E27(2, 7, true)) + " " + Probe_B(Probe_E27(3, 3, false)) + " " + Probe_B(Probe_E27(3, 3, true)))
    call Probe_P("i == j != a =" + " " + Probe_B(Probe_E28(7, 2, false)) + " " + Probe_B(Probe_E28(7, 2, true)) + " " + Probe_B(Probe_E28(2, 7, false)) + " " + Probe_B(Probe_E28(2, 7, true)) + " " + Probe_B(Probe_E28(3, 3, false)) + " " + Probe_B(Probe_E28(3, 3, true)))
    call Probe_P("a == b != c == d =" + " " + Probe_B(Probe_E29(false, false, false, false)) + " " + Probe_B(Probe_E29(false, false, false, true)) + " " + Probe_B(Probe_E29(false, false, true, false)) + " " + Probe_B(Probe_E29(false, false, true, true)) + " " + Probe_B(Probe_E29(false, true, false, false)) + " " + Probe_B(Probe_E29(false, true, false, true)) + " " + Probe_B(Probe_E29(false, true, true, false)) + " " + Probe_B(Probe_E29(false, true, true, true)) + " " + Probe_B(Probe_E29(true, false, false, false)) + " " + Probe_B(Probe_E29(true, false, false, true)) + " " + Probe_B(Probe_E29(true, false, true, false)) + " " + Probe_B(Probe_E29(true, false, true, true)) + " " + Probe_B(Probe_E29(true, true, false, false)) + " " + Probe_B(Probe_E29(true, true, false, true)) + " " + Probe_B(Probe_E29(true, true, true, false)) + " " + Probe_B(Probe_E29(true, true, true, true)))
    call Probe_P("i < j != a =" + " " + Probe_B(Probe_E30(7, 2, false)) + " " + Probe_B(Probe_E30(7, 2, true)) + " " + Probe_B(Probe_E30(2, 7, false)) + " " + Probe_B(Probe_E30(2, 7, true)) + " " + Probe_B(Probe_E30(3, 3, false)) + " " + Probe_B(Probe_E30(3, 3, true)))
    call Probe_P("i <= j == a =" + " " + Probe_B(Probe_E31(7, 2, false)) + " " + Probe_B(Probe_E31(7, 2, true)) + " " + Probe_B(Probe_E31(2, 7, false)) + " " + Probe_B(Probe_E31(2, 7, true)) + " " + Probe_B(Probe_E31(3, 3, false)) + " " + Probe_B(Probe_E31(3, 3, true)))
    call Probe_P("i < j == i > k =" + " " + Probe_B(Probe_E32(17, 5, 3)) + " " + Probe_B(Probe_E32(3, 5, 17)) + " " + Probe_B(Probe_E32(5, 5, 5)))
    call Probe_P("i - j - k =" + " " + I2S(Probe_E33(17, 5, 3)) + " " + I2S(Probe_E33(3, 5, 17)) + " " + I2S(Probe_E33(5, 5, 5)))
    call Probe_P("i - j + k =" + " " + I2S(Probe_E34(17, 5, 3)) + " " + I2S(Probe_E34(3, 5, 17)) + " " + I2S(Probe_E34(5, 5, 5)))
    call Probe_P("i + j - k =" + " " + I2S(Probe_E35(17, 5, 3)) + " " + I2S(Probe_E35(3, 5, 17)) + " " + I2S(Probe_E35(5, 5, 5)))
    call Probe_P("i / j * k =" + " " + I2S(Probe_E36(17, 5, 3)) + " " + I2S(Probe_E36(3, 5, 17)) + " " + I2S(Probe_E36(5, 5, 5)))
    call Probe_P("i * j / k =" + " " + I2S(Probe_E37(17, 5, 3)) + " " + I2S(Probe_E37(3, 5, 17)) + " " + I2S(Probe_E37(5, 5, 5)))
    call Probe_P("i / j / k =" + " " + I2S(Probe_E38(100, 7, 3)))
    call Probe_P("i - j * k =" + " " + I2S(Probe_E39(17, 5, 3)) + " " + I2S(Probe_E39(3, 5, 17)) + " " + I2S(Probe_E39(5, 5, 5)))
    call Probe_P("i * j - k =" + " " + I2S(Probe_E40(17, 5, 3)) + " " + I2S(Probe_E40(3, 5, 17)) + " " + I2S(Probe_E40(5, 5, 5)))
    call Probe_P("i - j / k =" + " " + I2S(Probe_E41(17, 5, 3)) + " " + I2S(Probe_E41(3, 5, 17)) + " " + I2S(Probe_E41(5, 5, 5)))
    call Probe_P("i / j - k =" + " " + I2S(Probe_E42(17, 5, 3)) + " " + I2S(Probe_E42(3, 5, 17)) + " " + I2S(Probe_E42(5, 5, 5)))
    call Probe_P("i + j < k =" + " " + Probe_B(Probe_E43(17, 5, 3)) + " " + Probe_B(Probe_E43(3, 5, 17)) + " " + Probe_B(Probe_E43(5, 5, 5)))
    call Probe_P("i < j + k =" + " " + Probe_B(Probe_E44(17, 5, 3)) + " " + Probe_B(Probe_E44(3, 5, 17)) + " " + Probe_B(Probe_E44(5, 5, 5)))
    call Probe_P("i - j == k =" + " " + Probe_B(Probe_E45(17, 5, 3)) + " " + Probe_B(Probe_E45(3, 5, 17)) + " " + Probe_B(Probe_E45(5, 5, 5)) + " " + Probe_B(Probe_E45(8, 3, 5)))
    call Probe_P("s + t == u =" + " " + Probe_B(Probe_E46("x", "y", "xy")) + " " + Probe_B(Probe_E46("xy", "x", "y")))
    call Probe_P("s == t + u =" + " " + Probe_B(Probe_E47("x", "y", "xy")) + " " + Probe_B(Probe_E47("xy", "x", "y")))
    call Probe_P("-i + j =" + " " + I2S(Probe_E48(7, 2)) + " " + I2S(Probe_E48(2, 7)) + " " + I2S(Probe_E48(3, 3)))
    call Probe_P("-i - j =" + " " + I2S(Probe_E49(7, 2)) + " " + I2S(Probe_E49(2, 7)) + " " + I2S(Probe_E49(3, 3)))
    call Probe_P("-i * j =" + " " + I2S(Probe_E50(7, 2)) + " " + I2S(Probe_E50(2, 7)) + " " + I2S(Probe_E50(3, 3)))
    call Probe_P("-i / j =" + " " + I2S(Probe_E51(7, 2)) + " " + I2S(Probe_E51(2, 7)) + " " + I2S(Probe_E51(3, 3)) + " " + I2S(Probe_E51(0x80000000, 2)))
    call Probe_P("i - -j =" + " " + I2S(Probe_E52(7, 2)) + " " + I2S(Probe_E52(2, 7)) + " " + I2S(Probe_E52(3, 3)))
    call Probe_P("i--j =" + " " + I2S(Probe_E53(7, 2)) + " " + I2S(Probe_E53(2, 7)) + " " + I2S(Probe_E53(3, 3)))
    call Probe_P("i * -j =" + " " + I2S(Probe_E54(7, 2)) + " " + I2S(Probe_E54(2, 7)) + " " + I2S(Probe_E54(3, 3)))
    call Probe_P("i * -j + i =" + " " + I2S(Probe_E55(7, 2)) + " " + I2S(Probe_E55(2, 7)) + " " + I2S(Probe_E55(3, 3)))
    call Probe_P("- -i =" + " " + I2S(Probe_E56(7)))
    call Probe_P("--i =" + " " + I2S(Probe_E57(7)))
    call Probe_P("-i == j =" + " " + Probe_B(Probe_E58(7, 2)) + " " + Probe_B(Probe_E58(2, 7)) + " " + Probe_B(Probe_E58(3, 3)) + " " + Probe_B(Probe_E58(7, -7)))
    call Probe_P("i < -j =" + " " + Probe_B(Probe_E59(7, 2)) + " " + Probe_B(Probe_E59(2, 7)) + " " + Probe_B(Probe_E59(3, 3)) + " " + Probe_B(Probe_E59(-9, 7)))
    call Probe_P("+i =" + " " + I2S(Probe_E60(7)))
    call Probe_P("i + +j =" + " " + I2S(Probe_E61(7, 2)) + " " + I2S(Probe_E61(2, 7)) + " " + I2S(Probe_E61(3, 3)))
    call Probe_P("-x / y =" + " " + R2S(Probe_E62(7., 2.)))
    call Probe_P("i % j =" + " " + I2S(Probe_E63(17, 5)) + " " + I2S(Probe_E63(-17, 5)) + " " + I2S(Probe_E63(17, -5)) + " " + I2S(Probe_E63(-17, -5)))
    call Probe_P("i%j =" + " " + I2S(Probe_E64(17, 5)))
    call Probe_P("i % j * k =" + " " + I2S(Probe_E65(17, 5, 3)))
    call Probe_P("i * j % k =" + " " + I2S(Probe_E66(17, 5, 3)))
    call Probe_P("i / j % k =" + " " + I2S(Probe_E67(17, 5, 2)))
    call Probe_P("i % j % k =" + " " + I2S(Probe_E68(100, 17, 4)))
    call Probe_P("i - j % k =" + " " + I2S(Probe_E69(17, 5, 3)))
    call Probe_P("i % j == k =" + " " + Probe_B(Probe_E70(17, 5, 2)))
endfunction

function Probe_Sides takes nothing returns nothing
    local boolean b
    set probe_seen = ""
    set b = Probe_Side("a", false) and Probe_Side("b", false) or Probe_Side("c", false)
    call Probe_P("af and bf or cf: " + probe_seen + " " + Probe_B(b))
    set probe_seen = ""
    set b = Probe_Side("a", false) and Probe_Side("b", false) or Probe_Side("c", true)
    call Probe_P("af and bf or ct: " + probe_seen + " " + Probe_B(b))
    set probe_seen = ""
    set b = Probe_Side("a", false) and Probe_Side("b", true) or Probe_Side("c", false)
    call Probe_P("af and bt or cf: " + probe_seen + " " + Probe_B(b))
    set probe_seen = ""
    set b = Probe_Side("a", false) and Probe_Side("b", true) or Probe_Side("c", true)
    call Probe_P("af and bt or ct: " + probe_seen + " " + Probe_B(b))
    set probe_seen = ""
    set b = Probe_Side("a", true) and Probe_Side("b", false) or Probe_Side("c", false)
    call Probe_P("at and bf or cf: " + probe_seen + " " + Probe_B(b))
    set probe_seen = ""
    set b = Probe_Side("a", true) and Probe_Side("b", false) or Probe_Side("c", true)
    call Probe_P("at and bf or ct: " + probe_seen + " " + Probe_B(b))
    set probe_seen = ""
    set b = Probe_Side("a", true) and Probe_Side("b", true) or Probe_Side("c", false)
    call Probe_P("at and bt or cf: " + probe_seen + " " + Probe_B(b))
    set probe_seen = ""
    set b = Probe_Side("a", true) and Probe_Side("b", true) or Probe_Side("c", true)
    call Probe_P("at and bt or ct: " + probe_seen + " " + Probe_B(b))
    set probe_seen = ""
    set b = Probe_Side("a", false) or Probe_Side("b", false) and Probe_Side("c", false)
    call Probe_P("af or bf and cf: " + probe_seen + " " + Probe_B(b))
    set probe_seen = ""
    set b = Probe_Side("a", false) or Probe_Side("b", false) and Probe_Side("c", true)
    call Probe_P("af or bf and ct: " + probe_seen + " " + Probe_B(b))
    set probe_seen = ""
    set b = Probe_Side("a", false) or Probe_Side("b", true) and Probe_Side("c", false)
    call Probe_P("af or bt and cf: " + probe_seen + " " + Probe_B(b))
    set probe_seen = ""
    set b = Probe_Side("a", false) or Probe_Side("b", true) and Probe_Side("c", true)
    call Probe_P("af or bt and ct: " + probe_seen + " " + Probe_B(b))
    set probe_seen = ""
    set b = Probe_Side("a", true) or Probe_Side("b", false) and Probe_Side("c", false)
    call Probe_P("at or bf and cf: " + probe_seen + " " + Probe_B(b))
    set probe_seen = ""
    set b = Probe_Side("a", true) or Probe_Side("b", false) and Probe_Side("c", true)
    call Probe_P("at or bf and ct: " + probe_seen + " " + Probe_B(b))
    set probe_seen = ""
    set b = Probe_Side("a", true) or Probe_Side("b", true) and Probe_Side("c", false)
    call Probe_P("at or bt and cf: " + probe_seen + " " + Probe_B(b))
    set probe_seen = ""
    set b = Probe_Side("a", true) or Probe_Side("b", true) and Probe_Side("c", true)
    call Probe_P("at or bt and ct: " + probe_seen + " " + Probe_B(b))
    set probe_seen = ""
    set b = not Probe_Side("a", true) and Probe_Side("b", false) or Probe_Side("c", true)
    call Probe_P("not at and bf or ct: " + probe_seen + " " + Probe_B(b))
    set probe_seen = ""
    set b = Probe_Side("a", true) and Probe_Side("b", false) or Probe_Side("c", false) and Probe_Side("d", true)
    call Probe_P("at and bf or cf and dt: " + probe_seen + " " + Probe_B(b))
endfunction

function Probe_ModZero takes nothing returns nothing
    local integer r = 77
    set r = 5 % probe_zero
    call Probe_P("5 % zero = " + I2S(r))
    set r = 77
    set r = -5 % probe_zero
    call Probe_P("-5 % zero = " + I2S(r))
    set r = 77
    set r = 5 % 0
    call Probe_P("5 % 0 = " + I2S(r))
endfunction

function Probe_Go takes nothing returns nothing
    call PreloadGenClear()
    call PreloadGenStart()
    call Probe_Values()
    call Probe_Sides()
    call ExecuteFunc("Probe_ModZero")
    call Probe_P("done S end")
    call PreloadGenEnd("jass-precedence.txt")
endfunction

function Probe_Start takes nothing returns nothing
    call TimerStart(CreateTimer(), 1.0, false, function Probe_Go)
endfunction
