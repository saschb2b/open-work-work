- **Cannon Towers and artillery now match Warcraft III 1.29.2 flight timing, windup buffer, and retargeting.**
  Artillery and artillery-line shots now travel by 2D map distance, step at launch, and evaluate splash at the
  sub-tick impact instant instead of landing late behind moving waves. Towers and siege units also keep pending
  windups within `RngBuff` and switch immediately to the next in-range target when a creep leaves range or enters
  `minRange`.
