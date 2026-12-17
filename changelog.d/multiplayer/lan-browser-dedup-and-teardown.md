- **Hosted LAN games appear once in the browser and never leave zombie lobbies behind.** Multi-homed hosts now
  deduplicate by session ID instead of listing once per network interface, stale browser entries clear on match load,
  port changes, and reopen gaps, and leaving or replacing a LAN lobby cleanly shuts down the local server, closes its
  UDP port, and refuses late non-rejoin connections after match start.
