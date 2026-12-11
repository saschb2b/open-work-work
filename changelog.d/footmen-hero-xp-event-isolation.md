- **Heroes now gain experience as expected in Footmen Frenzy and other Reforged custom maps.** Each region-enter
  filter and trigger condition dispatched synchronously by `CreateUnit` runs in its own error boundary like retail
  Warcraft III so an error in one trigger no longer skips later Hero-tracking triggers or aborts `CreateUnit`;
  `BlzGetAbilityStringLevelField`, `GetSpellAbility`, and `BlzGetUnitZ` are now implemented, trained units notify
  region-enter triggers on exit, and kill XP looks up each Hero owner's client by player number.
