- **Steam Deck & LAN party polish: multi-interface LAN discovery, Game Mode power pause, controller menu scrolling, and on-screen keyboard focus.**
  LAN discovery now broadcasts to every active IPv4 subnet (fixing empty game lists on docked Ethernet + Wi-Fi or VPNs),
  the launcher pauses background 3D rendering behind a running game in Steam Deck Game Mode and supports Left Stick
  navigation, the Right Stick scrolls menu lists and lobby chat at the virtual cursor, and focusing menu edit boxes or
  in-game chat updates `SDL_SetTextInputRect` and SDL text input so SteamOS's virtual keyboard opens and docks cleanly.
