# Open Work Work (PortMaster)

Open Work Work is an open-source reimplementation of the Warcraft III engine in C.
It ships no copyrighted game data; bring your own Warcraft III files.

## Installation

1. Extract `Open-Work-Work-*-portmaster-aarch64.zip` into your PortMaster `ports/`
   directory so `open-work-work.sh` sits next to the `open-work-work/` folder
   (or install the zip via PortMaster's **Install from ZIP**).
2. Copy your **Warcraft III 1.29.2 Legacy** archives into
   `ports/open-work-work/gamefiles/warcraft-3/`:
   - Reign of Chaos: `War3.mpq` and `War3Local.mpq`
   - The Frozen Throne (optional): `War3x.mpq` and `War3xLocal.mpq`
   - Campaign cinematics (optional): copy the `Movies/` folder alongside the MPQs
   - Alternatively, place original disc `.iso` files in `ports/open-work-work/gamefiles/`
     for first-launch native import (see `WC3-ISO-IMPORT.md`).
3. Launch **Open Work Work** from PortMaster.

## Controls

Open Work Work uses native SDL2 controller input (`SDL_GAMECONTROLLERCONFIG` from
PortMaster). `gptokeyb` runs in exit-hotkey-only mode (for example **Select + Start**
on most devices) so it never fights native gamepad controls.

- **Left stick**: pan camera (or move cursor in menus)
- **L3 (left-stick click)**: toggle centred cursor vs. free right-stick aim
- **A / B / X / Y**: select / cancel / contextual order / ten-sector command radial
  (`cl_gamepad_nintendo 1` is enabled by default for handheld ABXY layouts; set
  `seta cl_gamepad_nintendo "0"` in `conf/warcraft-3/config.cfg` for Xbox labels)
- **Hold LT / L2** (in free cursor mode): show direct command-card button prompts
- **Start + D-pad up/down**: quick save / quick load

## Files and logs

- Config, saves, and downloaded maps: `open-work-work/conf/warcraft-3/`
- Launch log: `open-work-work/log.txt`
- Licenses (Open Work Work MIT, `EULA.txt`, LGPL 2.1 FFmpeg): `open-work-work/licenses/`
