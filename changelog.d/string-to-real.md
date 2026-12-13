- **`S2R` reads decimals as Warcraft III 1.29.2 does.** A map's chat command such as `-speed 1.5` reads 1.5 again,
  not 1, and odd strings (spaces first, `1e3`, `1,5`) read what 1.29.2 makes of them.
