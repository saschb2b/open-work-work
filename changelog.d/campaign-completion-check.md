- **Every campaign mission is now played to its end by an automated check.** `make audit-wc3-campaign-complete`
  plays both campaigns, the prologue and The Founding of Durotar headless and records per mission whether it was won
  and handed over to the next one ([campaign completion](docs/games/warcraft-3/campaign-completion.md)). With
  `sv_cheats 1` the console gains `status`, `roster`, `fog on|off` and `god all on|off`.
