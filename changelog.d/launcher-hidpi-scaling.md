- **HiDPI desktop scaling for the launcher.** Respects the desktop UI scale (`Xft.dpi / 96` on X11/XWayland, matching
  the map editor, or `cl_launcher_scale`) when sizing the launcher window, resize borders, minimum size, and rounded
  font sizes so text and controls stay crisp and readable on high-DPI displays instead of shrinking to half size.
