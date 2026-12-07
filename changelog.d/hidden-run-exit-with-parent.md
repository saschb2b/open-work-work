- **Hidden and scripted runs end with the program that started them.** A game started with `vid_hidden 1` (and the
  test program) now quits within about a second when the script, terminal or tool that launched it is gone, instead
  of running on unseen; `+set com_exit_with_parent 0` keeps it. A game you play is not affected. `+vid_hidden 1`
  now hides the window as documented (it needed `+set`).
