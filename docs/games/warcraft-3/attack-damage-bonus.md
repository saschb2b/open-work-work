# The damage bonus of auras and statuses

What Trueshot Aura, Command Aura, War Drums, Roar, Inner Fire, Cripple, Howl of Terror and Soul Burn do to a weapon hit,
and the green or red number they put beside a unit's damage in the info panel. Measured in 1.29.2 for
[#3125](https://github.com/saschb2b/open-work-work/issues/3125) and
[#3124](https://github.com/saschb2b/open-work-work/issues/3124). The rest of a hit is in [attack damage](attack-damage.md).

## The rule

1.29.2 works the bonus out once, as a whole number, from the **average** of the weapon's white range. The panel shows
that number, and every hit deals its white roll plus it.

- **Each source gives its own whole number**, `average × share` rounded half up, and the numbers are added. On a weapon
  that always rolls 41, Trueshot's 26% and Roar's 16% give 11 + 7. Rounding their sum would give one less.
- **A loss is rounded the same way before it is taken off:** 50% of a Knight's 34 is 17 less under Cripple or Soul Burn.
- **Howl of Terror takes one less than that.** It rounds its negative share half up: 9 less for 30% of 34.
- **`DataD` (Flat Bonus)** of the three attack auras adds `DataA` itself.
- **Two auras of one family give one number,** the higher `DataA`'s: 10 as a flat bonus beats 10%.
- **Equipment stands outside.** Claws of Attack add to the same number but no share counts them.
- **It belongs to the launch.** A status or aura that comes or goes while a missile flies changes the next shot.

| Unit, white range | On it | 1.29.2 shows | Ours showed |
| --- | --- | ---: | ---: |
| Footman 12–13 | Command Aura 10% | +1 | nothing |
| Footman | Command Aura, 20 as Flat Bonus | +20 | nothing, and hit for 20 times |
| Footman | Howl of Terror 30, 40, 50% | −3, −4, −5 | +-29%, +-39%, +-49%, in green |
| Rifleman 18–24 | Command Aura and War Drums, 10% each | +4 | nothing |
| Knight 30–38 | War Drums 30% | +10 | nothing |
| Knight | Roar 25% | +9 | +7 |
| Knight | Soul Burn 50% | −17 | nothing |
| Knight | Inner Fire 10% | +3 | +10% |
| Paladin 24–34, Claws +12 | War Drums 30% | +21 | +12 |
| Paladin, Claws +12 | Inner Fire 10% | +15 | +10% |

The Knight under Soul Burn hit for 14 and 20, which are rolls of 31 and 37 less 17. Ours took half of each roll, 16 and
19. All 23 stages are in the probe and in `t_attack_bonus.c`.

## Code

| What | Where |
| --- | --- |
| The average and the number | `S_AttackAverage`, `S_AttackBonus` (`skills/s_attack_bonus.c`) |
| The hit: roll, number and equipment, never below 0 | `attack_launch_damage` (`skills/s_attack.c`) |
| The panel's line and its tooltip | `AttackDamageBonus`, `FormatAttackDamage` (`hud/hud_infopanel.c`) |
| Shares | The [aura's running help](aura-targets-and-overlays.md#when-an-aura-helps), Roar's applying ability at the rank saved on `Broa`, the status's `WC3_STATUS_MOD_ATTACK_DAMAGE_PERCENT` |

Locust Swarm's own hits keep one combined multiplier (`attack_hit_lands`), which nobody has measured.

```sh
python3 tools/oww.py test wc3-engine 'wc3_attack_bonus.*'
python3 tools/oww.py test wc3-engine 'wc3_attack_percent.*'
python3 tools/parity/probes/input-probe.py tools/parity/probes/input-damage-bonus.j tools/parity/probes/input-damage-bonus.txt --stock "$PWD/build/bonus.w3m"
```

The probe needs a map with three abilities of its own; its head says how to make `build/bonus.w3m`.
`wc3_attack_percent.*` covers fixed dice, changes in flight, a saved missile, defenses and secondary hits (#2265).
