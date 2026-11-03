# m4.3 — Free game start: fog of war, tribe GUI, start resources (2026-11-03)

| Original (s4ref, AllGreen, Vikings) | PowerBook G3, software |
|---|---|
| ![s4ref](s4ref-freegame.png) | ![PowerBook](powerbook-freegame.png) |

Minimap at the start (s4ref | PowerBook): the fog leaves the same area
around the castle.
![minimap](minimap-freegame-s4ref-powerbook.png)

| Tutorial 1, original | Tutorial 1, PowerBook (after `Tutorial.RWM`) |
|---|---|
| ![s4ref](s4ref-tutorial1.png) | ![PowerBook](powerbook-tutorial1.png) |

Comparison of the free game (Windows | PowerBook | differences):
![free game](compare-freegame-side.png)

- Machine: PowerBook G3 Lombard, Mac OS 9.2.2, 800x600 RGB555, software
  renderer. Build: `retro68/build-german-debug` (Tutorial 1) and
  `retro68/build-profile` (free game and timing), commit of this
  milestone. Scripts: `tests/autotest/m4-freegame.txt` and
  `m4-tutorial1.txt` (both result=pass); s4ref ran the same clicks
  (`.s4ref-out/m3/gs-game.png`, `.s4ref-out/m4/t1-start.png`).
- What is new since m4.2/m5.1:
  - Free games start with what the map's script and
    `StartResources.txt` ask for: the castle with its soldiers, the
    other buildings, settlers and goods (Lua `Goods`, `Settlers`,
    `Buildings`, `Game` functions, the AI table).
  - The tribe's music plays in the game instead of the menu's.
  - Fog of war (CFogging): black where the player has never looked, the
    sight of soldiers and military buildings, soft edges that fade in;
    Tutorial 1 reveals the whole map as the original does.
  - The game's GUI pictures come from the player's tribe (Vikings: their
    own build menu icons); the tutorial text window only opens with a
    text.
- Pixels: the whole-screen compare reports 34 %: the software landscape's
  texels are not exact yet (the areas' mean colours match within
  0.5/255; polish list). GUI, build menu, castle and minimap fog match.
  PowerBook vs. host: 96.6 % (animation timing).
- Timing (profile build, free game, 345 frames): logic tick 1.07 ms mean
  (with the fog), landscape updates 1.2 ms mean (fog rows redrawn as a
  band, the start's full picture 125 ms), frame median 74.8 ms on the
  original's 71 ms loop.
- Not yet: territories (their border on the minimap, the fog's
  territory part), settlers on the minimap, the AI, building roles
  other than military/castle/eye catcher, random maps.
