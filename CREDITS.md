# Credits: The God Experiment

All data structures and algorithms that are graded (core/dsa, BFS, Dijkstra, A*, reverse BFS on the
cause graph, family-tree BFS) are written by hand for this project. The pieces below are third-party.

| Component | Used for | Licence |
|---|---|---|
| FastNoiseLite 1.1 (Jordan Peck and contributors) | island height/moisture noise in world generation | MIT (`third_party/FastNoiseLite/LICENSE`) |
| nlohmann/json 3.11.3 (Niels Lohmann) | reading templates, scenarios and save files | MIT (licence header in `third_party/nlohmann/json.hpp`) |
| doctest 2.4.12 (Viktor Kirilov) | unit tests only; not part of the program | MIT (licence header in `third_party/doctest/doctest.h`) |
| Microsoft MFC and GDI+ | window, controls and 2-D drawing (part of Visual Studio / Windows) | Visual Studio / Windows licence |
| Cascadia Mono (Microsoft), `data/fonts/CascadiaMono.ttf` | numbers, handles and pseudocode in the Lens and the feed; loaded privately with `AddFontResourceEx`, Consolas fallback | SIL OFL 1.1 (`data/fonts/CascadiaMono-OFL.txt`) |
| Kenney Tiny Town + Tiny Farm, `data/sprites/` | 16x16 terrain, trees, crops, animals and villager sprites on the map | CC0 (`data/sprites/Kenney-LICENSE.txt`) |
| Fluent UI System Icons (Microsoft), `data/icons/` | toolbar and Lens button icons (PNG, tinted per half) | MIT (`third_party/FluentUI-Icons-LICENSE.txt`) |

Water and mountain-peak tiles are our own 16x16 pixel art in the Kenney palette (the packs ship
none); without `data/sprites` the map falls back to fully procedural tiles. Icons were rasterised
from the official SVGs at 16/20 px; no icon is modified beyond a flat tint.

Results come from our model's own rules; they say nothing about real societies.
