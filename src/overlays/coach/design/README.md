# Coach Overlay: image layers

`coach.html` is the source of the Coach Overlay's three image layers. Open it with `#chrono-base`,
`#chrono-glass` or `#oled-base` to see each, add `-preview` to see it over a backdrop, and add `-text`
for sample rows. The OBS plugin embeds the PNGs (`src\overlays\coach\coach.rc`) and draws the live parts
from the tables below (`src\overlays\coach\coach_theme.cpp`). The bezel, the face and the glass are the
performance overlay's (`src\overlays\performance\design\README.md`), in a taller box.

| Term | Meaning |
|---|---|
| zone | The part of the track around one corner: from halfway between the previous corner and this corner, to halfway between this corner and the next corner |
| zone pass | One pass of the car through a zone, from the zone's start to its end |
| best pass | The fastest zone pass through a zone. A pass with 2 or more wheels off the road at any point does not count |

| File | What it holds |
|---|---|
| `coach.html` | The layers, drawn in HTML and CSS with the performance overlay's tokens |
| `coach_chrono_base.png` | Chrono: the bezel with its shadow, the sunken face and the band round the trace's line |
| `coach_chrono_glass.png` | Chrono: the glass band over the face's top half. The plugin draws it **last**, over the trace and the text |
| `coach_oled_base.png` | OLED: the black display with its 1 px edge, dark halo and shadow, and the band round the line. OLED has no glass |

Each is 624 × 400 px, the 312 × 200 box at 2×, transparent outside the overlay and its shadow. Edge
renders them at 2× from `coach.html` (the dev skill, "4a. Take a design into the plugin"). Below, sizes
are design px: canvas px on a 1080-pixel canvas at the design's size. The plugin shows the box at two
thirds of that (208 × 133 on 1080p). In the Box and Face rows and in the ink values, x and y are in the
box. In the other rows, they are from the face's top left, at (46, 46) in the box.

## Fixed geometry (in the layers)

| Part | Where |
|---|---|
| Box | 312 × 200. The bezel 232 × 104 at (40, 40), radius 14, with 40 px of room left, right and above and 56 below for the shadow |
| Face | 220 × 92 at (46, 46), radius 9 |
| Band | The at-the-limit band round the line: x 10 to 210, y 26 to 38.7. White at 7 % (Chrono), 10 % (OLED) |

## Drawn live (between the layers)

| Part | Spec |
|---|---|
| Trace | x 10 to 210, one 1 px column for each 1/200 of the last 12 s. x 210 is the moment shown. Over: red `#ff5a4e`, up to 14 above the line. Under: amber `#ffb020`. At the limit: green `#3ddc84`. Not rated: white at 16 %. These three go down to 19 below the line, and are at least 1 high |
| Line | x 10 to 210, 0.8 high, centred on y 33. White at 45 %, over the trace |
| Stage line | 0.8 high, centred on y 12, from the lift (x 10 at the earliest) to the moment shown (x 210) or to the corner's end. White at 30 % |
| Notches | 0.8 × 3.6, centred on the stage line. White at 70 % |
| Finding's stage | 1.2 high on the stage line, between its notches, in the finding's colour, over the notches |
| Label | UNDER at y 56, OVER at y 72, from x 10. Bahnschrift Regular 9 px, letter spacing 0.1 em, white at 85 %. Ink middle 110.75 (126.75 for OVER) |
| Detail | From x 51 (after the label's 36 and a gap of 5). Bahnschrift SemiCondensed 11 px, white at 60 %. Ink top 106.0 (122.0 for OVER) |
| Share | Right-aligned at x 210, with its %. Bahnschrift SemiBold 15 px, tabular figures, a whole number, white, or the state's colour when one stage holds 0.3 s or more. Digits' ink middle 108.75. The % is 1 after the digits, Bahnschrift Regular 9 px, white at 85 %, ink middle 110.75 |
| Verdict | In the rows' place, from x 10. What happened: the detail's font in the finding's colour, with its share as the rows' share. What to do: the detail's font, white at 85 % |
| Time | In the share's position in the verdict, after the car leaves the corner's zone. The time against the zone's best pass, to 2 decimals, in the share's font, with "s" in place of the % |

The time has + for slower and an en dash for faster, because Bahnschrift has no minus sign.

The ink values are measured on `coach.html#chrono-base-text` rendered at 2×. Below 9 px on screen, text
is drawn one weight heavier, as the G-meter's is.
