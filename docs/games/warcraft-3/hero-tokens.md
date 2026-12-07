# Hero tokens

A hero token is the "free hero" of a melee game: while a player holds one, the next hero costs no gold and no lumber.

## Contract

- The count is the player state `PLAYERSTATE_RESOURCE_HERO_TOKENS` (`common/shared.h`, slot 3 of
  `playerState_t.stats[]`), which is common.j's `PLAYER_STATE_RESOURCE_HERO_TOKENS = ConvertPlayerState(3)`. The JASS
  natives `SetPlayerState` and `GetPlayerState` store and read it like any other state; it is not clamped as gold and
  lumber are.
- Retail hands it out in `Scripts\Blizzard.j`: `bj_MELEE_STARTING_HERO_TOKENS = 1`, and every
  `MeleeStartingUnits<Race>` calls `SetPlayerState(whichPlayer, PLAYER_STATE_RESOURCE_HERO_TOKENS,
  bj_MELEE_STARTING_HERO_TOKENS)` unless the Random Hero option already gave the player a hero. Both the Reign of
  Chaos and The Frozen Throne scripts do this. A custom map may set any number.
- `G_HeroTokenPays(player, type_id)` (`games/warcraft-3/game/g_building.c`) is the one rule: the player holds at least
  one token and the type is a hero (a `UnitBalance` row with `STR`, `AGI` or `INT` above zero). Everything that
  prices a hero asks it, so they cannot disagree.

| Step | Where | With a token |
|---|---|---|
| Can it be bought | `G_ProductionResourcesAvailable` (`g_building.c`), behind `G_GetTrainCommandState` | gold and lumber are not required; food still is |
| Training at an altar | `player_pay` (`g_monster.c`) from `SP_TrainUnit` (`skills/s_train.c`) | one token is taken, no gold, no lumber; the queued hero gets `UNIT_FLAG_TRAINING_TOKEN` |
| Cancelling it in the queue | `RefundTrainingCost` (`skills/s_train.c`) | a hero with `UNIT_FLAG_TRAINING_TOKEN` returns the token and no resources |
| Hiring at a Tavern | `G_ShopPurchaseUnit` and the unit buttons of `G_GetShopButtons` (`g_stock.c`) | one token is taken, no gold, no lumber; the button is not greyed for lack of them |
| Tooltip | `UI_FormatTooltipLevel` (`hud/hud_commands.c`) | the gold and lumber icons are left out; the food icon stays |
| SC2API agent | `sc2api_unit_cost_failure` (`sc2api/sc2api_raw.c`) | a refused hero is never reported as short of gold or lumber |

A second hero queued while the first is still training costs its full price: the token is taken when the first is
queued, not when it finishes. A cancel without refund (the altar died) returns nothing. Computer players train through
the same `SP_TrainUnit`, so their first hero is free as well.

[Reviving a hero](hero-revival.md) is never paid with a token: it has its own cost and queue path.

## Saves

The count is saved with the player's `stats[]` and the flag with the queued unit's `unit_flags`; neither changed the
save's layout, so the save version did not move. `wc3_save.hero_tokens_and_the_token_paid_hero_round_trip` covers both.

## Known gaps

- `Scripts\common.ai` asks `GetUnitGoldCost` before it orders a hero (`StartUnit`), and the native answers with the
  table price, so a computer player still waits until it holds that much gold and lumber before it trains its free
  hero; it then keeps them. Retail's data does not say what its native answers while a token is held; the evidence and
  a measured game (the Hero ordered about two minutes after its Altar) are in
  [What A Computer Pays For Its Hero](player-ai-hero-cost.md).
- Retail's own tooltip for a hero bought with a token has not been captured from the retail client; the engine shows
  what it charges.

## Verification

`games/warcraft-3/game/tests/t_hero_token.c`: `tools/oww.py test wc3-engine 'wc3_hero_token.*'` (altar, second hero,
cancel, tooltip, Tavern, the JASS natives) and `tools/oww.py test wc3-engine 'wc3_save.hero_tokens*'`.
