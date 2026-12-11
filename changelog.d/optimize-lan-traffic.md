- **LAN and online network traffic cut by over 50%.** Sequenced UDP and online (EOS) packets now use fast stateless
  deflate compression before fragmentation, entity deltas pack position, facing, and animation-frame steps more
  tightly, and per-tick HUD/fog unicasts coalesce with each snapshot — reducing bandwidth by ~60% in gameplay and ~57%
  at map join (protocol 38; all multiplayer participants need the updated build).
