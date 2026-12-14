- **Find any map on disk from a scrap of it.** The LAN Create Game and Custom Game map lists have a search box:
  a word of the name, the author, a folder or the description finds the map in every folder, typos included
  ("tmple" finds Lost Temple), with the folder shown beside each result. On the LAN screen, Sort and Players popups
  order and filter the list ([finding a map](docs/map-browser.md#finding-a-map-on-disk)).
- **Online Maps downloads are sorted by category.** A map from epicwar.com now goes to
  `Maps\epicwar\<category>\<map>\`, so hundreds of downloads stay browsable.
- **Map lists open fast with hundreds of maps.** Each map is read from its file once and remembered until it
  changes, instead of every map being read each time the list opens or the window gets the focus back. Collections
  of up to 8192 maps in deep folder trees are listed, where about 300 deep paths or 1024 maps were the end before.
