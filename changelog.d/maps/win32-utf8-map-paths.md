- **Maps with Chinese and other non-ASCII filenames now appear on Windows.** Directory enumeration and loose/MPQ file
  I/O on Windows now use UTF-16 Win32/CRT APIs with UTF-8 conversion instead of narrow ANSI calls, so custom maps with
  Unicode filenames show up in the map list and load without renaming.
