//===========================================================================
// PROBE (#3103, #3120): which spells that only lay a buff raise EVENT_UNIT_DAMAGED on their target, and whether it answers.
// Lost Temple without its creeps. One scene each 3 s in the open south-west: a disarmed caster ('Abun') casts once at a
// unit of Player 0 450 west of it. The target and a friend 200 north of it acquire nothing beyond 100, so only a hit can
// draw them. The caster is an enemy ("foe", Player 1), an ally ("ally", Player 2, the Blizzard.j alliance), a player who is
// only passive ("passive", Player 3) or Player 0's own ("own"). Its mana is gone after the first cast.
// Rows: name, side, the order's answer | each event: amount @ the target's life then, b = buff already there, ! = not by
// the caster | the buff's level, life, owner, order and steps east of the target, then order and steps of the friend.
// globals
//     unit be_target = null
//     unit be_friend = null
//     unit be_caster = null
//     integer be_at = 0
//     integer be_want = 0
//     integer be_buff = 0
//     integer be_events = 0
//     boolean be_ok = false
//     string be_name = ""
//     string be_log = ""
//     trigger be_trigger = null
// endglobals
//===========================================================================
function BE_Unit takes unit u returns string
    return I2S(GetUnitCurrentOrder(u)) + "," + I2S(10 * R2I((GetUnitX(u) + 2700.0) / 10.0))
endfunction

function BE_Damaged takes nothing returns nothing
    set be_events = be_events + 1
    if be_events > 4 then
        return
    endif
    set be_log = be_log + " " + R2SW(GetEventDamage(), 1, 1) + "@" + R2SW(GetWidgetLife(be_target), 1, 0)
    if GetUnitAbilityLevel(be_target, be_buff) > 0 then
        set be_log = be_log + "b"
    endif
    if GetEventDamageSource() != be_caster then
        set be_log = be_log + "!"
    endif
endfunction

function BE_Spent takes nothing returns nothing
    if GetTriggerUnit() == be_caster then
        call SetUnitState(be_caster, UNIT_STATE_MANA, 0.0)
    endif
endfunction

// The scene's units. `side` is the caster's owner: 1 foe, 2 ally, 3 passive, 0 own.
function BE_Scene takes string name, integer side, integer target, integer caster, integer skill, integer buff returns nothing
    set be_name = name
    if side == 1 then
        set be_name = be_name + " foe"
    elseif side == 2 then
        set be_name = be_name + " ally"
    elseif side == 3 then
        set be_name = be_name + " passive"
    else
        set be_name = be_name + " own"
    endif
    set be_buff = buff
    set be_target = CreateUnit(Player(0), target, -2700.0, -3000.0, 0.0)
    set be_friend = CreateUnit(Player(0), 'hfoo', -2700.0, -2800.0, 0.0)
    call SetUnitAcquireRange(be_target, 100.0)
    call SetUnitAcquireRange(be_friend, 100.0)
    call SetWidgetLife(be_target, 200.0)
    set be_caster = CreateUnit(Player(side), caster, -2250.0, -3000.0, 180.0)
    call UnitAddAbility(be_caster, 'Abun')
    if IsUnitType(be_caster, UNIT_TYPE_HERO) then
        call SetHeroLevel(be_caster, 6, false)
        call SelectHeroSkill(be_caster, skill)
    elseif skill != 0 then
        call UnitAddAbility(be_caster, skill)
    endif
    call SetUnitState(be_caster, UNIT_STATE_MANA, 1000.0)
    set be_trigger = CreateTrigger()
    call TriggerRegisterUnitEvent(be_trigger, be_target, EVENT_UNIT_DAMAGED)
    call TriggerAddAction(be_trigger, function BE_Damaged)
endfunction

function BE_At takes string name, integer side, integer skill, string order, integer buff returns nothing
    call BE_Scene(name, side, 'hfoo', 'hsor', skill, buff)
    set be_ok = IssueTargetOrder(be_caster, order, be_target)
endfunction

function BE_Hero takes string name, integer side, integer hero, integer skill, string order, integer buff returns nothing
    call BE_Scene(name, side, 'hfoo', hero, skill, buff)
    set be_ok = IssueTargetOrder(be_caster, order, be_target)
endfunction

function BE_Is takes nothing returns boolean
    set be_want = be_want + 1
    return be_at == be_want
endfunction

function BE_Foes takes nothing returns nothing
    if BE_Is() then
        call BE_Scene("nothing", 1, 'hfoo', 'hsor', 0, 0)
    elseif BE_Is() then
        call BE_Scene("a script's zero", 1, 'hfoo', 'hsor', 0, 0)
        set be_ok = UnitDamageTarget(be_caster, be_target, 0.0, false, false, ATTACK_TYPE_NORMAL, DAMAGE_TYPE_MAGIC, WEAPON_TYPE_WHOKNOWS)
    elseif BE_Is() then
        call BE_At("Slow", 1, 'ACsw', "slow", 'Bslo')
    elseif BE_Is() then
        call BE_At("Sleep", 1, 'ACsl', "sleep", 'BUsl')
    elseif BE_Is() then
        call BE_Scene("Silence", 1, 'hfoo', 'hsor', 'ACsi', 'BNsi')
        set be_ok = IssuePointOrder(be_caster, "silence", -2700.0, -3000.0)
    elseif BE_Is() then
        call BE_At("Hex", 1, 'AChx', "hex", 'BOhx')
    elseif BE_Is() then
        call BE_Hero("Polymorph", 1, 'hmpr', 'ACpy', "polymorph", 'Bply')
    elseif BE_Is() then
        call BE_At("Curse", 1, 'ACcs', "curse", 'Bcrs')
    elseif BE_Is() then
        call BE_At("Cripple", 1, 'ACcr', "cripple", 'Bcri')
    elseif BE_Is() then
        call BE_At("Faerie Fire", 1, 'ACff', "faeriefire", 'Bfae')
    elseif BE_Is() then
        call BE_At("Ensnare", 1, 'ACen', "ensnare", 'Beng')
    elseif BE_Is() then
        call BE_Scene("Web", 1, 'hgry', 'hsor', 'ACwb', 'Bweb')
        set be_ok = IssueTargetOrder(be_caster, "web", be_target)
    elseif BE_Is() then
        call BE_Scene("Aerial Shackles", 1, 'hgry', 'hsor', 'Amls', 'Bmlt')
        set be_ok = IssueTargetOrder(be_caster, "magicleash", be_target)
    elseif BE_Is() then
        call BE_At("Entangling Roots", 1, 'Aenr', "entanglingroots", 'BEer')
    elseif BE_Is() then
        call BE_At("Cyclone", 1, 'ACcy', "cyclone", 'Bcyc')
    elseif BE_Is() then
        call BE_At("Purge", 1, 'ACpu', "purge", 'Bprg')
    elseif BE_Is() then
        call BE_At("Banish", 1, 'ACbn', "banish", 'BHbn')
    elseif BE_Is() then
        call BE_Hero("Drunken Haze", 1, 'Npbm', 'ANdh', "drunkenhaze", 'BNdh')
    elseif BE_Is() then
        call BE_Scene("Howl of Terror", 1, 'hfoo', 'hsor', 'Acht', 'BNht')
        set be_ok = IssueImmediateOrder(be_caster, "howlofterror")
    elseif BE_Is() then
        call BE_Hero("Soul Burn", 1, 'Nfir', 'ANso', "soulburn", 'BNso')
    elseif BE_Is() then
        call BE_Hero("Acid Bomb", 1, 'Nalc', 'ANab', "acidbomb", 'BNab')
    elseif BE_Is() then
        call BE_Hero("Doom", 1, 'Nplh', 'ANdo', "doom", 'BNdo')
    elseif BE_Is() then
        call BE_At("Parasite", 1, 'ACpa', "parasite", 'BNpa')
    elseif BE_Is() then
        call BE_At("Unholy Frenzy", 1, 'ACuf', "unholyfrenzy", 'BUhf')
    elseif BE_Is() then
        call BE_At("Anti-magic Shell", 1, 'ACam', "antimagicshell", 'Bam2')
    elseif BE_Is() then
        call BE_At("Lightning Shield", 1, 'ACls', "lightningshield", 'Blsh')
    elseif BE_Is() then
        call BE_At("Charm", 1, 'ACch', "charm", 0)
    elseif BE_Is() then
        call BE_Hero("Possession", 1, 'uban', 'Aps2', "possession", 'Bpos')
    elseif BE_Is() then
        call BE_Scene("Taunt", 1, 'hfoo', 'hsor', 'Atau', 0)
        set be_ok = IssueImmediateOrder(be_caster, "taunt")
    elseif BE_Is() then
        call BE_Scene("Dispel Magic", 1, 'hfoo', 'hsor', 'ACdm', 0)
        set be_ok = IssuePointOrder(be_caster, "dispel", -2700.0, -3000.0)
    elseif BE_Is() then
        call BE_Scene("Devour Magic", 1, 'hfoo', 'hsor', 'Advm', 0)
        call UnitAddAbility(be_target, 'Binf')
        set be_ok = IssuePointOrder(be_caster, "devourmagic", -2700.0, -3000.0)
    elseif BE_Is() then
        call BE_Hero("Hero's Sleep", 1, 'Udre', 'AUsl', "sleep", 'BUsl')
    elseif BE_Is() then
        call BE_Scene("Earthquake", 1, 'hfoo', 'Ofar', 'AOeq', 'BOea')
        set be_ok = IssuePointOrder(be_caster, "earthquake", -2700.0, -3000.0)
    elseif BE_Is() then
        call BE_Scene("Cloud of Fog", 1, 'hgtw', 'hdhw', 0, 'Bclf')
        set be_ok = IssuePointOrder(be_caster, "cloudoffog", -2700.0, -3000.0)
    elseif BE_Is() then
        call BE_Hero("Slow of an orb", 1, 'hmpr', 'AIos', "slow", 'Bslo')
    elseif BE_Is() then
        call BE_Scene("Roar", 1, 'hfoo', 'hsor', 'ACro', 'Broa')
        set be_ok = IssueImmediateOrder(be_caster, "roar")
    elseif BE_Is() then
        call BE_Hero("Shadow Strike", 1, 'Ewar', 'AEsh', "shadowstrike", 'BEsh')
    elseif BE_Is() then
        call BE_Scene("Mana Burn", 1, 'hsor', 'hmpr', 'Amnb', 0)
        set be_ok = IssueTargetOrder(be_caster, "manaburn", be_target)
    endif
endfunction

// Spells that hurt by themselves: whether a zero comes first there too.
function BE_Harms takes nothing returns nothing
    if BE_Is() then
        call BE_Hero("Storm Bolt", 1, 'Hmkg', 'AHtb', "thunderbolt", 'BPSE')
    elseif BE_Is() then
        call BE_At("Fire Bolt", 1, 'Awfb', "firebolt", 'BPSE')
    elseif BE_Is() then
        call BE_Hero("Chain Lightning", 1, 'Ofar', 'AOcl', "chainlightning", 0)
    elseif BE_Is() then
        call BE_Hero("Frost Nova", 1, 'Ulic', 'AUfn', "frostnova", 'Bfro')
    elseif BE_Is() then
        call BE_Hero("Life Drain", 1, 'Nbrn', 'ANdr', "drain", 'Bdtl')
    elseif BE_Is() then
        call BE_At("Finger of Death", 1, 'Afod', "fingerofdeath", 0)
    elseif BE_Is() then
        call BE_Hero("Death Coil", 1, 'Udea', 'AUdc', "deathcoil", 0)
    elseif BE_Is() then
        call BE_Scene("Holy Light at a Ghoul", 1, 'ugho', 'Hpal', 'AHhb', 0)
        set be_ok = IssueTargetOrder(be_caster, "holybolt", be_target)
    elseif BE_Is() then
        call BE_Scene("Siphon Mana", 1, 'hsor', 'Hblm', 'AHdr', 'Bdtm')
        set be_ok = IssueTargetOrder(be_caster, "drain", be_target)
    elseif BE_Is() then
        call BE_Hero("Transmute", 1, 'Nalc', 'ANtm', "transmute", 0)
    endif
endfunction

function BE_Friends takes integer side returns nothing
    if BE_Is() then
        call BE_Hero("Heal", side, 'hmpr', 0, "heal", 'Bhea')
    elseif BE_Is() then
        call BE_Hero("Holy Light", side, 'Hpal', 'AHhb', "holybolt", 0)
    elseif BE_Is() then
        call BE_Hero("Healing Wave", side, 'Oshd', 'AOhw', "healingwave", 0)
    elseif BE_Is() then
        call BE_At("Rejuvenation", side, 'ACrj', "rejuvination", 'Brej')
    elseif BE_Is() then
        call BE_At("Inner Fire", side, 'ACif', "innerfire", 'Binf')
    elseif BE_Is() then
        call BE_At("Bloodlust", side, 'ACbl', "bloodlust", 'Bblo')
    elseif BE_Is() then
        call BE_At("Frost Armor", side, 'ACfa', "frostarmor", 'BUfa')
    elseif BE_Is() then
        call BE_At("Lightning Shield", side, 'ACls', "lightningshield", 'Blsh')
    elseif BE_Is() then
        call BE_At("Anti-magic Shell", side, 'ACam', "antimagicshell", 'Bam2')
    elseif BE_Is() then
        call BE_At("Unholy Frenzy", side, 'ACuf', "unholyfrenzy", 'BUhf')
    elseif BE_Is() then
        call BE_Hero("Invisibility", side, 'hmpr', 'Aivs', "invisibility", 'Binv')
    elseif BE_Is() then
        call BE_At("Spirit Link", side, 'Aspl', "spiritlink", 'Bspl')
    elseif BE_Is() then
        call BE_At("Purge", side, 'ACpu', "purge", 'Bprg')
    elseif BE_Is() then
        call BE_At("Banish", side, 'ACbn', "banish", 'BHbn')
    elseif BE_Is() then
        call BE_Scene("Roar", side, 'hfoo', 'hsor', 'ACro', 'Broa')
        set be_ok = IssueImmediateOrder(be_caster, "roar")
    elseif BE_Is() then
        call BE_Scene("Replenish", side, 'hfoo', 'hsor', 'Arpl', 'Brpl')
        set be_ok = IssueImmediateOrder(be_caster, "replenishlife")
    elseif BE_Is() then
        call BE_Scene("Tranquility", side, 'hfoo', 'Ekee', 'AEtq', 'BEtr')
        set be_ok = IssueImmediateOrder(be_caster, "tranquility")
    elseif BE_Is() then
        call BE_Scene("Healing Spray", side, 'hfoo', 'Nalc', 'ANhs', 'BNhs')
        set be_ok = IssuePointOrder(be_caster, "healingspray", -2700.0, -3000.0)
    elseif BE_Is() then
        call BE_Scene("Death Coil", side, 'ugho', 'Udea', 'AUdc', 0)
        set be_ok = IssueTargetOrder(be_caster, "deathcoil", be_target)
    endif
endfunction

function BE_Next takes nothing returns nothing
    if be_at > 0 then
        if be_ok then
            set be_name = be_name + " ok"
        else
            set be_name = be_name + " no"
        endif
        call Preload("PROBE " + I2S(be_at) + " " + be_name + " | " + I2S(be_events) + be_log + " | " + I2S(GetUnitAbilityLevel(be_target, be_buff)) + " life " + R2SW(GetWidgetLife(be_target), 1, 0) + " p" + I2S(GetPlayerId(GetOwningPlayer(be_target))) + " " + BE_Unit(be_target) + " " + BE_Unit(be_friend))
        call RemoveUnit(be_target)
        call RemoveUnit(be_friend)
        call RemoveUnit(be_caster)
        call DestroyTrigger(be_trigger)
    endif
    set be_at = be_at + 1
    set be_want = 0
    set be_log = ""
    set be_events = 0
    set be_ok = false
    set be_target = null
    call BE_Foes()
    if be_target == null then
        call BE_Harms()
    endif
    if be_target == null then
        call BE_Friends(2)
    endif
    if be_target == null then
        call BE_Friends(3)
    endif
    if be_target == null then
        call BE_Friends(0)
    endif
    if be_target == null then
        call PauseTimer(GetExpiredTimer())
        call Preload("PROBE done S end")
        call PreloadGenEnd("buff-events.txt")
    endif
endfunction

function BE_Remove takes nothing returns nothing
    call RemoveUnit(GetEnumUnit())
endfunction

function Probe_Start takes nothing returns nothing
    local group g = CreateGroup()
    local trigger t = CreateTrigger()
    local integer i = 1
    call PreloadGenClear()
    call PreloadGenStart()
    call FogEnable(false)
    call FogMaskEnable(false)
    call SetFloatGameState(GAME_STATE_TIME_OF_DAY, 12.0)
    call SuspendTimeOfDay(true)
    call SetPlayerAllianceStateBJ(Player(0), Player(1), bj_ALLIANCE_UNALLIED)
    call SetPlayerAllianceStateBJ(Player(1), Player(0), bj_ALLIANCE_UNALLIED)
    call SetPlayerAllianceStateBJ(Player(0), Player(2), bj_ALLIANCE_ALLIED)
    call SetPlayerAllianceStateBJ(Player(2), Player(0), bj_ALLIANCE_ALLIED)
    call SetPlayerAllianceStateBJ(Player(0), Player(3), bj_ALLIANCE_UNALLIED)
    call SetPlayerAllianceStateBJ(Player(3), Player(0), bj_ALLIANCE_UNALLIED)
    call SetPlayerAlliance(Player(0), Player(3), ALLIANCE_PASSIVE, true)
    call SetPlayerAlliance(Player(3), Player(0), ALLIANCE_PASSIVE, true)
    call SetPlayerTechResearched(Player(1), 'Rhcd', 1)
    call SetPlayerTechResearched(Player(1), 'Ruba', 2)
    call TriggerRegisterPlayerUnitEvent(t, Player(0), EVENT_PLAYER_UNIT_SPELL_EFFECT, null)
    loop
        exitwhen i > 3
        call TriggerRegisterPlayerUnitEvent(t, Player(i), EVENT_PLAYER_UNIT_SPELL_EFFECT, null)
        set i = i + 1
    endloop
    call TriggerAddAction(t, function BE_Spent)
    call GroupEnumUnitsInRange(g, 0.0, 0.0, 20000.0, null)
    call ForGroup(g, function BE_Remove)
    call DestroyGroup(g)
    call TimerStart(CreateTimer(), 3.0, true, function BE_Next)
endfunction
