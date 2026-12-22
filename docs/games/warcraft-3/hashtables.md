# Hashtables

The hashtables of patch 1.24: `InitHashtable`, `Save...`, `Load...`, `HaveSaved...`, `RemoveSaved...`,
`FlushChildHashtable` and `FlushParentHashtable`. Measured in 1.29.2 with `hashtable-entries.j`, `hashtable-ended.j`,
`hashtable-ended-when.j` and `hashtable-flush-order.j` in `tools/parity/probes/`.

## What an entry holds

An entry has two integers as its keys, the parent and the child key. The five kinds of values, integers, reals, booleans,
strings and handles, do not touch each other: one pair of keys can have one entry of each.

- An entry holds its object as a variable does. An object that only an entry names lives on with its number and
  everything the script gave it, for all 36 types measured. Ours kept a bare pointer: a point, a rect or a force that no
  variable named any more was freed under its entry, and the next load gave freed memory.
- A string comes back whole, measured up to 4096 characters. Ours kept 255. A string saved as null loads as null, but
  the entry is there.
- A table takes any number of entries, measured up to 100,000. Ours stopped at 65,536.
- A map can have 256 hashtables and `InitHashtable` gives null for one more. A flushed one makes room for another at
  once. Ours gave its place to none for the rest of the game.
- `Save...Handle` takes neither null nor an object that is gone. It returns false then, and the entry keeps what it had.
- `Load...Handle` gives null for an object of another type. What counts is what the object is: a unit saved with
  `SaveWidgetHandle` or `SaveAgentHandle` also loads with `LoadUnitHandle`, and so does the one that `GetTriggerWidget`
  or `GetOrderTarget` answered.

## When an entry loads as null

An object's end does not remove its entries. `HaveSavedHandle` stays true, and the entry
[holds the number](handle-numbers.md#when-a-number-is-used-again) until it is removed, flushed or saved over. But the
load gives null, while a variable of the object never becomes null.

| Object | From when on its entry loads as null |
|---|---|
| Location, rect, region, group, force, timer, trigger, item, destructable, dialog, timer dialog, leaderboard, multiboard, fog modifier, defeat condition, unit pool, item pool, hashtable | the call that destroys it |
| Buttons of a cleared or destroyed dialog, items of a destroyed quest, a released multiboard item, a removed action, a removed or cleared condition, the expression of `DestroyBoolExpr` | the call |
| Unit, and the items it carries | the first timer started after `RemoveUnit`, see below |
| Unit that was killed | when its corpse goes, or the unit itself if it leaves none |
| Events and conditions of a destroyed trigger | the next whole 5 ms, when their numbers come back |
| Effect | 5 s after `DestroyEffect` |
| Killed Hero, killed item or destructable, used tome, item after its last charge, actions of a destroyed or cleared trigger, the expression of `DestroyCondition` or `DestroyFilter`, items of a destroyed multiboard, quest, sound, text tag, lightning, image, ubersplat | never |

`RemoveUnit` works as if it had started a timer of 0.0 for the rest. The function that called it, the triggers it runs,
every timer due at the same time and a timer of 0.0 started before it still load the unit. A timer of 0.0 started after
it and a thread that waited 0.0 s do not. So a script that removes a unit and then reads its entry to clean up, such as
`FlushChildHashtable(ht, GetHandleId(LoadUnitHandle(ht, 1, 1)))`, works in the same function and not in a later timer.

## One table for each machine

Every machine has its own tables in 1.29.2. What a script saves, removes or flushes with `FlushChildHashtable` in
`if GetLocalPlayer() == ...` is this player's alone. An entry here keeps the players that have it and a value for each,
as [variables](jass-local-player.md) do, and `HaveSaved...` answers for each player. `FlushParentHashtable` ends the
table for all of them.

## In which order a flush lets go

When an entry was the last to hold a destroyed object's number, a flush frees the number, and the one freed last goes to
the next object. So the order of a flush shows in every `GetHandleId` after it.

In 1.29.2 a hashtable has one table of its parents, and each parent has one table for each kind of value. All of them
work in the same way:

- A table starts with 4 chains. The lowest bits of a key say which chain it is in, and a new key goes to its front.
- The chains double when they are too full, up to 8192. Each new key takes 3 off a count, not below 0, and adds 1 for
  every key it meets in its chain. Above 13 the count starts again at 0 and every chain splits into two, which keep their
  order.
- A flush goes through the chains from the first to the last, and through each from its front.
- A parent without entries keeps its place. `FlushChildHashtable` ends it.

Saving 8 locations under the child keys 1 to 8 and flushing the parent frees 8, 4, 5, 1, 6, 2, 7, 3, so the next object
gets the third one's number. The probe has 16 such rows.

## How it is built

- `jass/jtable.c` has the contents: the chains above with a `jassVar_t` in each entry, which is set like a variable. So
  an entry holds its object, its number and a value for each player. A load finds it in a few steps, where ours went
  through every entry of the table.
- `core/g_hashtable.c` has the 256 slots that the handles name. Each new table in a slot has another `serial`, so a
  flushed table's handle never reaches the next one ([#1919](https://github.com/saschb2b/open-work-work/issues/1919)).
- `api/api_hashtable.h` has the natives.
- `jass_objectgone` (`jass/jnumber.c`) decides whether a load gives null. `script/handle_reuse.c` keeps `gone_at` with
  each number: every destroy native sets it, in ticks of the timers (`G_TimerMoment`) and the order of their starts, as a
  moment between two timers of one tick counts.
- The objects themselves can go later than their entries: ours frees a removed unit at the end of its 0.1 s frame.

## Saves

The tables are in the script machine's snapshot since version 325 of the [save](save-load.md). Each is written chain by
chain with its count, so a flush after the load frees the numbers in the same order. The slots with their serials are in
the level's fields.

## Tests

`wc3_hashtable_entries.*`, `wc3_hashtable_flush_order.*` and `wc3_hashtable_stale_handle.*`, and for the single natives
`wc3_api.hashtable_*`, `wc3_jass_hashtable_handle_types.*`, `wc3_jass_flush_tables.*` and `wc3_jass_stored_strings.*`.
