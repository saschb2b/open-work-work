// #2939: weapons with an empty or 0 field, one attack order at a paused enemy for 4 s. Lost Temple's creeps are
// removed first; four lanes 700 apart. Every EW_Type line makes a custom type (empty-unit-fields.py); "hit" types deal
// exactly 100 before the armor table. The "v." types are victims of 5000 life and no armor points with each armor type.
// Rows: "<attacker> at <victim> <distance>: takes <the order's answer>/<the order right after>, attacked <events>,
// hits <count> of <damage of the first>, <time from the attack event to the first hit> after it, gap <centre distance
// at the first hit>, then <place along the lane> order <order> at 4 s".
// The "fly" rows: GetUnitFlyHeight as made and after SetUnitFlyHeight 0 and 50.
// Run: python3 tools/parity/probes/empty-unit-fields.py tools/parity/probes/empty-weapon-fields.j
// globals
//     integer array ew_att
//     integer array ew_vic
//     real array ew_far
//     string array ew_name
//     integer ew_count = 0
//     integer ew_at = 0
//     unit array ew_a
//     unit array ew_v
//     integer array ew_attacked
//     integer array ew_hits
//     real array ew_dmg
//     real array ew_t0
//     real array ew_t1
//     real array ew_gap
//     string array ew_order
//     timer ew_clock = null
//     trigger ew_hit = null
//     trigger ew_swing = null
// endglobals

function EW_Type takes integer id, string name returns nothing
endfunction

function EW_Types takes nothing returns nothing
    call EW_Type('h000', "hfoo.udef=0;uhpm=5000;udty=small")
    call EW_Type('h001', "hfoo.udef=0;uhpm=5000;udty=medium")
    call EW_Type('h002', "hfoo.udef=0;uhpm=5000;udty=large")
    call EW_Type('h003', "hfoo.udef=0;uhpm=5000;udty=fort")
    call EW_Type('h004', "hfoo.udef=0;uhpm=5000;udty=normal")
    call EW_Type('h005', "hfoo.udef=0;uhpm=5000;udty=hero")
    call EW_Type('h006', "hfoo.udef=0;uhpm=5000;udty=divine")
    call EW_Type('h007', "hfoo.udef=0;uhpm=5000;udty=none")
    call EW_Type('h008', "hfoo.udef=0;uhpm=5000;udty=")
    call EW_Type('h009', "hfoo.ua1d=1;ua1s=1;ua1b=99;ua1t=")
    call EW_Type('h00A', "hfoo.ua1d=1;ua1s=1;ua1b=99;ua1t=pierce")
    call EW_Type('h00B', "hfoo.ua1d=1;ua1s=1;ua1b=99;ua1w=")
    call EW_Type('h00C', "hrif.ua1d=1;ua1s=1;ua1b=99;ua1w=")
    call EW_Type('e000', "earc.ua1d=1;ua1s=1;ua1b=99;ua1w=")
    call EW_Type('h00D', "hfoo.ua1d=1;ua1s=1;ua1b=99;ua1g=")
    call EW_Type('h00E', "hrif.ua1d=1;ua1s=1;ua1b=99;ua1g=")
    call EW_Type('h00F', "hfoo.ua1d=1;ua1s=1;ua1b=99;ua1r=0")
    call EW_Type('h00G', "hfoo.ua1d=1;ua1s=1;ua1b=99;ua1r=0;urb1=0")
    call EW_Type('h00H', "hrif.ua1d=1;ua1s=1;ua1b=99;ua1r=0")
    call EW_Type('h00I', "hfoo.ua1d=1;ua1s=1;ua1b=99;ua1r=30")
    call EW_Type('e001', "earc.ua1d=1;ua1s=1;ua1b=99;ua1z=0")
    call EW_Type('e002', "earc.ua1d=1;ua1s=1;ua1b=99;ua1z=1")
    call EW_Type('h00J', "hfoo.ua1d=0;uaen=2;ua2d=1;ua2s=1;ua2b=99;ua2r=90;ua2c=1;ua2t=normal;ua2w=normal;ua2g=ground")
    call EW_Type('h00K', "hfoo.ua1d=1;ua1s=0;ua1b=0")
    call EW_Type('h00L', "hgry.umvh=0")
    call EW_Type('h00M', "hfoo.umvf=50")
    call EW_Type('h00N', "hfoo.utar=")
    call EW_Type('h00O', "hfoo.umvh=50")
    call EW_Type('h00P', "hfoo.ua1d=1;ua1s=1;ua1b=99;ua1t=PIERCE")
    call EW_Type('h00Q', "hfoo.ua1d=1;ua1s=1;ua1b=99;ua1t=none")
    call EW_Type('h00R', "hfoo.ua1d=1;ua1s=1;ua1b=99;ua1t=_")
    call EW_Type('h00S', "hfoo.ua1d=1;ua1s=1;ua1b=99;ua1t=foo")
    call EW_Type('h00T', "hfoo.ua1d=1;ua1s=1;ua1b=99;ua1w=NORMAL")
    call EW_Type('h00U', "hfoo.ua1d=1;ua1s=1;ua1b=99;ua1w=none")
    call EW_Type('h00V', "hfoo.ua1d=1;ua1s=1;ua1b=99;ua1w=foo")
    call EW_Type('h00W', "hfoo.ua1d=1;ua1s=1;ua1b=99;ua1g=_")
    call EW_Type('h00X', "hfoo.ua1d=1;ua1s=1;ua1b=99;ua1g=none")
    call EW_Type('h00Y', "hfoo.ua1d=1;ua1s=1;ua1b=99;ua1g=enemies")
    call EW_Type('h00Z', "hfoo.ua1d=1;ua1s=1;ua1b=99;ua1g=GROUND")
    call EW_Type('h010', "hfoo.udef=0;uhpm=5000;udty=SMALL")
    call EW_Type('h011', "hfoo.udef=0;uhpm=5000;udty=foo")
endfunction

function EW_Add takes integer att, integer vic, real far, string name returns nothing
    set ew_att[ew_count] = att
    set ew_vic[ew_count] = vic
    set ew_far[ew_count] = far
    set ew_name[ew_count] = name
    set ew_count = ew_count + 1
endfunction

function EW_Scenes takes nothing returns nothing
    call EW_Add('hfoo', 'h002', 110.0, "Footman at large")
    call EW_Add('h009', 'h000', 110.0, "no attack type at small")
    call EW_Add('h009', 'h001', 110.0, "no attack type at medium")
    call EW_Add('h009', 'h002', 110.0, "no attack type at large")
    call EW_Add('h009', 'h003', 110.0, "no attack type at fort")
    call EW_Add('h009', 'h004', 110.0, "no attack type at normal")
    call EW_Add('h009', 'h005', 110.0, "no attack type at hero")
    call EW_Add('h009', 'h006', 110.0, "no attack type at divine")
    call EW_Add('h009', 'h007', 110.0, "no attack type at none")
    call EW_Add('h00A', 'h004', 110.0, "pierce at normal")
    call EW_Add('h00A', 'h007', 110.0, "pierce at none")
    call EW_Add('h00A', 'h008', 110.0, "pierce at empty")
    call EW_Add('h00B', 'h002', 110.0, "melee no weapon type")
    call EW_Add('h00C', 'h002', 300.0, "instant no weapon type")
    call EW_Add('e000', 'h002', 300.0, "missile no weapon type")
    call EW_Add('h00D', 'h002', 110.0, "no targets at Footman")
    call EW_Add('h00D', 'hgtw', 130.0, "no targets at tower")
    call EW_Add('h00D', 'osp2', 110.0, "no targets at ward")
    call EW_Add('h00D', 'hgry', 110.0, "no targets at flyer")
    call EW_Add('h00E', 'hgry', 300.0, "instant no targets at flyer")
    call EW_Add('hfoo', 'hgry', 300.0, "Footman at flyer")
    call EW_Add('hfoo', 'h00N', 300.0, "Footman at no target type")
    call EW_Add('hrif', 'h00N', 300.0, "Rifleman at no target type")
    call EW_Add('h00D', 'h00N', 110.0, "no targets at no target type")
    call EW_Add('h00F', 'h002', 110.0, "range 0")
    call EW_Add('h00F', 'h002', 300.0, "range 0 far")
    call EW_Add('h00G', 'h002', 300.0, "range 0 buffer 0")
    call EW_Add('h00H', 'h002', 300.0, "instant range 0")
    call EW_Add('h00I', 'h002', 300.0, "range 30")
    call EW_Add('hfoo', 'h002', 300.0, "Footman far")
    call EW_Add('e001', 'h002', 110.0, "missile speed 0 near")
    call EW_Add('e001', 'h002', 450.0, "missile speed 0")
    call EW_Add('e002', 'h002', 450.0, "missile speed 1")
    call EW_Add('earc', 'h002', 450.0, "Archer")
    call EW_Add('h00J', 'h002', 110.0, "only weapon 2")
    call EW_Add('h00K', 'h002', 110.0, "no damage")
    call EW_Add('hmtm', 'h002', 110.0, "Mortar too near")
    call EW_Add('hmtm', 'h002', 400.0, "Mortar")
    call EW_Add('h00L', 'h002', 300.0, "Gryphon low")
    call EW_Add('hgry', 'h002', 300.0, "Gryphon")
    call EW_Add('h00P', 'h000', 110.0, "attack type PIERCE at small")
    call EW_Add('h00Q', 'h003', 110.0, "attack type none at fort")
    call EW_Add('h00R', 'h003', 110.0, "attack type _ at fort")
    call EW_Add('h00S', 'h003', 110.0, "attack type foo at fort")
    call EW_Add('h00T', 'h002', 110.0, "weapon type NORMAL")
    call EW_Add('h00U', 'h002', 110.0, "weapon type none")
    call EW_Add('h00V', 'h002', 110.0, "weapon type foo")
    call EW_Add('h00Z', 'h002', 110.0, "targets GROUND")
    call EW_Add('h00W', 'h002', 110.0, "targets _ at Footman")
    call EW_Add('h00W', 'osp2', 110.0, "targets _ at ward")
    call EW_Add('h00X', 'h002', 110.0, "targets none at Footman")
    call EW_Add('h00X', 'h00N', 110.0, "targets none at no target type")
    call EW_Add('h00Y', 'h002', 110.0, "targets enemies at Footman")
    call EW_Add('h00Y', 'osp2', 110.0, "targets enemies at ward")
    call EW_Add('h00Y', 'hgtw', 130.0, "targets enemies at tower")
    call EW_Add('h00Y', 'hgry', 110.0, "targets enemies at flyer")
    call EW_Add('h00A', 'h010', 110.0, "pierce at SMALL")
    call EW_Add('h00A', 'h011', 110.0, "pierce at foo")
endfunction

function EW_X takes integer lane returns real
    return -3700.0 + 700.0 * lane
endfunction

function EW_Lane takes nothing returns integer
    local integer lane = 0
    loop
        exitwhen lane > 3 or ew_v[lane] == GetTriggerUnit()
        set lane = lane + 1
    endloop
    return lane
endfunction

function EW_Swung takes nothing returns nothing
    local integer lane = EW_Lane()
    if lane > 3 then
        return
    endif
    if ew_attacked[lane] == 0 then
        set ew_t0[lane] = TimerGetElapsed(ew_clock)
    endif
    set ew_attacked[lane] = ew_attacked[lane] + 1
endfunction

function EW_Hurt takes nothing returns nothing
    local integer lane = EW_Lane()
    if lane > 3 then
        return
    endif
    if ew_hits[lane] == 0 then
        set ew_t1[lane] = TimerGetElapsed(ew_clock)
        set ew_dmg[lane] = GetEventDamage()
        set ew_gap[lane] = GetUnitX(ew_v[lane]) - GetUnitX(ew_a[lane])
    endif
    set ew_hits[lane] = ew_hits[lane] + 1
endfunction

function EW_Round takes real r, integer step returns string
    return I2S(step * (R2I(r / step + 100.5) - 100))
endfunction

function EW_End takes integer lane returns nothing
    local string s = "PROBE " + ew_name[ew_at + lane] + " " + I2S(R2I(ew_far[ew_at + lane])) + ": takes " + ew_order[lane]
    set s = s + ", attacked " + I2S(ew_attacked[lane]) + ", hits " + I2S(ew_hits[lane])
    if ew_hits[lane] > 0 then
        set s = s + " of " + R2SW(ew_dmg[lane], 1, 1) + ", " + R2SW(ew_t1[lane] - ew_t0[lane], 1, 1) + " after it, gap " + EW_Round(ew_gap[lane], 10)
    endif
    call Preload(s + ", then " + EW_Round(GetUnitX(ew_a[lane]) - EW_X(lane), 20) + " order " + I2S(GetUnitCurrentOrder(ew_a[lane])) + " aatk " + I2S(GetUnitAbilityLevel(ew_a[lane], 'Aatk')))
    call RemoveUnit(ew_a[lane])
    call RemoveUnit(ew_v[lane])
endfunction

function EW_Begin takes integer lane returns nothing
    local integer n = ew_at + lane
    local real x = EW_X(lane)
    set ew_a[lane] = CreateUnit(Player(0), ew_att[n], x, -2880.0, 0.0)
    set ew_v[lane] = CreateUnit(Player(1), ew_vic[n], x + ew_far[n], -2880.0, 180.0)
    call SetUnitPathing(ew_v[lane], false)
    call SetUnitX(ew_v[lane], x + ew_far[n])
    call SetUnitY(ew_v[lane], -2880.0)
    call PauseUnit(ew_v[lane], true)
    set ew_attacked[lane] = 0
    set ew_hits[lane] = 0
    call TriggerRegisterUnitEvent(ew_swing, ew_v[lane], EVENT_UNIT_ATTACKED)
    call TriggerRegisterUnitEvent(ew_hit, ew_v[lane], EVENT_UNIT_DAMAGED)
    set ew_order[lane] = I2S(IntegerTertiaryOp(IssueTargetOrder(ew_a[lane], "attack", ew_v[lane]), 1, 0)) + "/" + I2S(GetUnitCurrentOrder(ew_a[lane]))
endfunction

function EW_Next takes nothing returns nothing
    local integer lane = 0
    if ew_at >= 0 then
        loop
            exitwhen lane > 3 or ew_at + lane >= ew_count
            call EW_End(lane)
            set lane = lane + 1
        endloop
    endif
    set ew_at = ew_at + 4
    if ew_at >= ew_count then
        call PauseTimer(GetExpiredTimer())
        call Preload("PROBE done S end")
        call PreloadGenEnd("empty-weapon-fields.txt")
        return
    endif
    call TimerStart(ew_clock, 100.0, false, null)
    set lane = 0
    loop
        exitwhen lane > 3 or ew_at + lane >= ew_count
        call EW_Begin(lane)
        set lane = lane + 1
    endloop
endfunction

function EW_Fly takes integer id, string name returns nothing
    local unit u = CreateUnit(Player(0), id, -3700.0, -2880.0, 0.0)
    local string s = "PROBE fly " + name + " " + R2SW(GetUnitFlyHeight(u), 1, 1) + "/" + R2SW(GetUnitDefaultFlyHeight(u), 1, 1)
    call SetUnitFlyHeight(u, 0.0, 0.0)
    set s = s + " set 0 " + R2SW(GetUnitFlyHeight(u), 1, 1)
    call SetUnitFlyHeight(u, 50.0, 0.0)
    call Preload(s + " set 50 " + R2SW(GetUnitFlyHeight(u), 1, 1))
    call RemoveUnit(u)
endfunction

function EW_Remove takes nothing returns nothing
    call RemoveUnit(GetEnumUnit())
endfunction

function Probe_Start takes nothing returns nothing
    local group g = CreateGroup()
    call PreloadGenClear()
    call PreloadGenStart()
    call FogEnable(false)
    call FogMaskEnable(false)
    call GroupEnumUnitsInRange(g, 0.0, 0.0, 20000.0, null)
    call ForGroup(g, function EW_Remove)
    call DestroyGroup(g)
    call EW_Scenes()
    call EW_Fly('hgry', "Gryphon")
    call EW_Fly('h00L', "Gryphon.umvh=0")
    call EW_Fly('hfoo', "Footman")
    call EW_Fly('h00M', "Footman.umvf=50")
    call EW_Fly('h00O', "Footman.umvh=50")
    set ew_clock = CreateTimer()
    set ew_hit = CreateTrigger()
    set ew_swing = CreateTrigger()
    call TriggerAddAction(ew_hit, function EW_Hurt)
    call TriggerAddAction(ew_swing, function EW_Swung)
    set ew_at = -4
    call TimerStart(CreateTimer(), 4.0, true, function EW_Next)
endfunction
