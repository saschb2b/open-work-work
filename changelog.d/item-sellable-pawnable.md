- **Maps can ask whether an item is sellable or pawnable.** `IsItemSellable` and `IsItemPawnable` were missing, so
  a trigger that called them stopped: in Thien Kiem v6.5 an item ordered by a hero with a full bag was never sent
  back to the base.
