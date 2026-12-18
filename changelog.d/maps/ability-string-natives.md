- **`GetAbilitySound` no longer stops a map's script.** It and the other ability functions that take a text
  (`GetAbilityEffect`, `AddSpellEffect`) now find nothing, as in 1.29.2. `GetAbilityEffectById` gives the last picture
  of the list for an index past its end.
