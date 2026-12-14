# Triggers as text (`maptool -trigtext`)

`maptool -trigtext` prints a map's GUI triggers (`war3map.wtg`, `war3map.wct`) as text, one Trigger Editor row a
line, in World Editor's words. Two versions of a map then diff as words instead of bytes. World Editor 1.29.2 has no
such dump; the layout is ours, and the words are the ones the Trigger Editor draws.

```sh
build/bin/maptool -trigtext "$WC3DATA/Maps/FrozenThrone/Scenario/(4)Monolith.w3x" \
    -data "$WC3DATA/War3.mpq" -data "$WC3DATA/War3x.mpq" > before.txt
diff before.txt after.txt
```

It never writes the map. Stdout holds only the text; what is missing (a World Editor key, a trigger's category) is
logged on stderr. The exit status is 1, with the reason, when the map, the data or its triggers do not read.

## What it prints

```text
Variables
    hero[3]: unit                  name[size]: type = initial value; [] for a Reign of Chaos array (no size kept)
    count: integer = 0
Main                               a category; " [comment]" for a comment category
    Start [Enabled, Initially On]  the switches that are on (Run on Map Initialization for custom text)
        // a comment line          the trigger's comment
        Events                     the three heads, then each row four spaces deeper
            Elapsed game time is 5 seconds
        Actions
            If (All Conditions are True) then do (Then Actions) else do (Else Actions)
                If - Conditions    nested lists under World Editor's names
                    - Kill Unit    "- ": a disabled row; Unit: a parameter not set yet
    Code [Enabled, Initially On, Run on Map Initialization]
        function X takes ...       a custom text trigger's text
? [category 9]                     a trigger whose category the map lacks (logged)
Custom Script Code                 war3map.wct's comment as // lines, then the code
```

The words come from the `-data` archives: `UI\TriggerStrings.txt` for a row, `UI\TriggerData.txt` for a preset's
name, `UI\WorldEditStrings.txt` for the heads and switches (menu accelerators taken off, as the editor draws them).
A `TRIGSTR_` value shows as the map's `war3map.wts` holds it.

**TODO:** the Trigger Editor names a generated global by its object (`gg_rct_Start` as `Start <gen>`,
`ed_trigtext.c`, which reads the open document); the dump shows `gg_` names as they are. Object ids (`hfoo`) show
as ids in both, as the [function rows](trigger-functions.md) note.

## Code and checks

| File | What |
|---|---|
| `games/warcraft-3/common/w3_trigtext.c`, `w3_trigtext.h` | `W3_TrigFuncText` (a row, moved from `ed_trigger.c`), `W3_TrigDump` (the whole text); the caller gives the strings and a value's words (`w3TrigWords_t`) |
| `games/warcraft-3/editor/ed_trigger.c` | `Ed_TrigFuncText`: the Trigger Editor's rows through `W3_TrigFuncText`, with `Ed_Resolve` and `Ed_TrigValueText` |
| `tools/maptool_trigtext.inc` | `-trigtext`: the data, the map, stdout |

`editor_trigdump.triggers_dump_as_the_trigger_editor_shows_them` (`games/warcraft-3/tests/test_editor_trigdump.c`,
in `make test-commands`) dumps triggers built in the test with made-up words: every line above, a cut row, the
fallback to a key. Run against the 1.29.2 install: all 187 maps under `Maps/` print with exit 0.
