- **Tower and unit projectiles now launch from the shooter, scale with `scaleProjectiles`, and fly smoothly.** Scaled
  towers and units no longer multiply launch offsets by their model scale, attack and spell missiles now honor
  `scaleProjectiles` (`uscb`), fast tower shots interpolate smoothly from the tower without a first-frame jump or freeze,
  and Normal/Slow game speeds keep projectile ribbon trails continuous across server ticks.
