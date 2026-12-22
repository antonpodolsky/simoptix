# Working on the overlays

Terms: `reference\terms.md`. What the overlays show and how they are drawn: `src\overlays\README.md`.
The designs that were tried and dropped, and the reasons for each specification:
`findings\overlays.md`.

## Overlay size

An overlay covers the same fraction of the canvas on each canvas size. Each overlay sets its size as
the G-meter does:
- Its size in OBS is its size on a 1920 × 1080 px canvas. This is the source's width and height
  before the scene item's scale. The G-meter's size is 300 × 300 px. The overlay scales its own
  design to that size (the G-meter's 480 px design board to 300 px).
- A new overlay's scene item gets only the canvas's scale, canvas height / 1080. Its position is its
  position on a 1920 × 1080 px canvas, scaled by the same factor
  (`src\overlays\common\overlay_box.*`). A smaller or larger default size is a smaller or larger size
  in OBS, never a different item scale.
- When the canvas changes, OBS scales the scene item with it. The overlay never sets its size in OBS
  from the canvas size.
- The overlay draws its pixels at the size that the canvas shows it at. It reads this size from the
  scene item's scale while it draws, so it stays sharp at all sizes.

## Taking a design into the plugin

`src\overlays\gmeter\design\` contains the source files of the G-meter's themes. Its README has the
layers of each theme, and the size, position and colour of each live part.
`src\overlays\performance\design\` contains the performance overlay's source files in the same way. Its
`perf.html` draws the layers (`#chrono-base`, `#chrono-glass`, `#oled-base`, rendered with
`--window-size=312,164`), and its README has the live parts. `src\overlays\coach\design\` contains the
Coach Overlay's source files in the same way. Its `coach.html` draws the same three layers, rendered
with `--window-size=312,200`. The steps below are for the G-meter, and they apply to the other two
overlays in the same way.

Change the design folder first, then the plugin. Record the designs that were tried and dropped, and
the reasons for each specification, in `findings\overlays.md` ("The G-meter's design").

- **The static parts are images.** Each theme has an HTML file that draws its static parts, but not
  its live parts: `meter.html` for Chrono (its base and its glass reflection) and `meter_oled.html`
  for OLED (its base). Open one with `#base`, `#glass` (Chrono), or `#preview` for its layers over a
  background. To change the static parts, change the HTML. Then render each layer at 2× with Edge,
  transparent outside the meter:

  ```
  msedge --headless=new --disable-gpu --hide-scrollbars --user-data-dir=<scratch folder>
    --default-background-color=00000000 --force-device-scale-factor=2 --window-size=480,480
    --screenshot=<src\overlays\gmeter\design\gmeter_<layer>.png>
    "file:///<repo>/src/overlays/gmeter/design/<meter.html or meter_oled.html>#<layer>"
  ```

  For the OLED base, the file name is `gmeter_oled_base.png`, not `gmeter_base.png`.

  Edge is at `C:\Program Files (x86)\Microsoft\Edge\Application\msedge.exe`. Check each layer with a
  script:
  - alpha 0 outside the meter
  - the highest alpha as intended
  - each layer that must not change is identical to the committed file, pixel for pixel

  Then look at `#preview`.
- **The plugin embeds the images** by name. `src\overlays\gmeter\gmeter.rc` embeds them as RCDATA:
  `GMETER_BASE` is `gmeter_base.png`, `GMETER_GLASS` is `gmeter_glass.png` and `GMETER_OLED_BASE` is
  `gmeter_oled_base.png`. `src\overlays\common\meter_image.cpp` reads them. The build compiles the
  `.rc` (`src\overlays\obs_plugin\CMakeLists.txt`), and compiles it again when an image in its
  `DEPENDS` list changes. So after you render a layer again, build and install the plugin
  (`SKILL.md`, steps 3 and 4). A new layer (for example, a different reflection) needs its own RCDATA
  line, its own `MeterImage` in its theme's header (`meter_chrono.h`, `meter_oled.h`), and its image
  in the `.rc`'s `DEPENDS` list. If the user can select it, it also needs a setting, and
  `src\overlays\README.md` changes.
- **The live parts are code.** Each theme draws them (`meter_chrono.cpp`, `meter_oled.cpp`) from
  constants in design pixels. These constants are on the 480 px board, with its centre at
  (240, 240), and with angles clockwise from up (as in `meter_draw.h`). Keep those constants and the
  tables in `src\overlays\gmeter\design\README.md` the same, and change both at the same time.
- **A new theme** is a `MeterTheme` (`meter_theme.h`) in its own `meter_<theme>.h/.cpp`, with its
  layers in the design folder. It adds one choice to the Theme list, and one case in `MakeTheme`
  (`gmeter_source.cpp`). It also adds its `.cpp` to `src\overlays\obs_plugin\CMakeLists.txt`.
- **Text** is drawn live and is never in an image. In an image, the text becomes smaller with the
  image and becomes soft. DirectWrite (`src\shared\text_raster.cpp`) rasterises it at the size that
  the canvas shows. `meter_text.cpp` makes labels from it, and puts them by their ink to a fraction
  of a pixel. Numbers use the font's tabular figures. Measure a label change at 1:1 (sharpness,
  position) before you look in OBS.
- **Verify** as for each visual change (`SKILL.md`, step 5). Take a screenshot of the OBS preview at
  1:1. Measure it against the theme's `#preview`, rendered in the same way: positions, gaps, glare
  strength. Then correct the centring and the spacing until they look correct, not until they measure
  correct ("Centring and spacing are optical", below).

## Centring and spacing are optical

The goal is that an item *looks* centred, or *looks* equally spaced, not that it measures so.
Geometric centring is only the start.

- These items make a layout look incorrect, also when the measurements show that it is centred:
  - a box's inner shadow or highlight, which moves the box's visible edge
  - the shapes of the glyphs: an "A" leans away from its neighbour, a "1" is narrow in a tabular
    cell, and round letters overshoot
  - the position of the ink's weight
- Measure first. Then correct the layout until it looks correct at 1:1. The user's eye decides, so
  ask the user to look at 1:1, and to tell you in which direction it is incorrect.
- Put the correction in design pixels, so that it scales with the meter. Put it in a named constant,
  with a comment that describes what it corrects and what was measured. Also put it in
  `src\overlays\gmeter\design\README.md`.
- Move in small steps. When one step looks incorrect in one direction and the next step looks
  incorrect in the other, use the value halfway between them.
- For example, the live G is about 0.5 design px higher than its window's box, because of the box's
  inner shadow, and 0.8 design px to the right of the window's centre. Both values are halfway
  between two steps that looked incorrect (`src\overlays\gmeter\design\README.md`, "Live G").
