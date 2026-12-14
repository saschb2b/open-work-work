- **Region triggers for a unit a script creates run after the script goes on.** A unit made by `CreateUnit` still
  passes its region filters at once, so unit indexers work as before, but the trigger's conditions and actions now
  run after the script's following lines, as in Warcraft III 1.29.2.
