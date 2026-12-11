# Mini Buffy — the model

Mini Buffy is the Freebuff mascot with a 0.96&Prime; OLED screen in his face
and a dumbbell in his hands. The design is one SolidCraft file. Every number
is a named parameter, so the model follows a value you change.

The files live in `Mini Buffy Scratch/`. The model has its own README in that
folder.

## Sizes

All values in millimetres, measured from the built model.

| Part | Size | Where |
| --- | --- | --- |
| Whole figure | 45.6 wide, 38.8 deep, 74 tall | with the band |
| With the dumbbell | 77 wide | bar at z 24 |
| Head | 44 &times; 34 &times; 44 | z 30 to 74, corner radius 9 |
| Band | 45.6 &times; 35.6 &times; 5.5 | z 62 to 67.5, 0.8 proud, 0.6 chamfer |
| Body | 33 &times; 20 &times; 22 | z 8 to 30, no neck |
| Feet | 2 &times; 14 &times; 18 &times; 8 | centres x &plusmn;9, flat soles |
| Hands | balls, &Oslash;10 | centres x &plusmn;18, y &minus;16, z 24 |
| Dumbbell | 77 &times; 16 &times; 16 | weights &Oslash;16 |
| Screen window | 24 &times; 13.5 &times; 1.1 deep | centre z 50.1 |
| Mouth groove | 14 wide, 0.7 deep | z 34 to 37.8 |
| Cover plate | 31.1 &times; 30.6 &times; 2 | press fit in the back |

## Files

| File | What it is |
| --- | --- |
| `Mini Buffy Scratch/Buffy.sc` | The SolidCraft design. Two bodies: `Buffy` and `Cover`. |
| `Mini Buffy Scratch/Buffy.json` | The command script. 133 commands, named parameters. |
| `Mini Buffy Scratch/Buffy.stl` | The body, ready to print. |
| `Mini Buffy Scratch/Cover.stl` | The back cover, ready to print. |
| `Mini Buffy Scratch/parts/Screen.stl` | The OLED module, 27.5 &times; 28 &times; 17.3. |
| `Mini Buffy Scratch/parts/dumbbell.stl` | The dumbbell, 77 &times; 16 &times; 16. |
| `Mini Buffy Scratch/drawings/` | The A3 1:1 sheet, in SVG, PNG and PDF. |
| `Mini Buffy Scratch/source/build_buffy.py` | Builds the command script. |
| `Mini Buffy Scratch/source/make_drawing.py` | Builds the drawing. |

Earlier versions stay in `V1 screen/`, `V1 screen reference/` and `Original/`.

## Parameters

Open `Mini Buffy Scratch/Buffy.sc` and change a value in the parameter table.
The model rebuilds itself.

| Name | Value | What it controls |
| --- | --- | --- |
| `head_w`, `head_d`, `head_h` | 44, 34, 44 | head box |
| `head_z` | 30 | head bottom, from the soles |
| `head_r`, `head_top_r`, `head_bot_r` | 9, 6, 2.5 | head corner and top and bottom fillets |
| `body_w`, `body_d`, `body_h` | 33, 20, 22 | body box |
| `body_z` | 8 | body bottom |
| `body_r`, `body_bot_r` | 9, 6 | body corner and bottom fillet |
| `foot_w`, `foot_d`, `foot_h` | 14, 18, 8 | one foot pad |
| `foot_x` | 9 | foot centre, X |
| `foot_r`, `foot_bot_r` | 4, 0.8 | foot corner and sole fillet |
| `band_z`, `band_h`, `band_proud` | 62, 5.5, 0.8 | band |
| `cavity_w`, `cavity_h`, `cavity_z` | 29.5, 29, 50.1 | screen cavity |
| `cavity_r` | 1.5 | screen cavity corners |
| `pocket_w`, `pocket_h`, `pocket_z` | 27.9, 24.6, 52.0 | glass pocket |
| `pocket_d` | 2 | glass pocket depth |
| `window_w`, `window_h` | 24, 13.5 | window in the face |
| `rebate_w`, `rebate_h` | 31.5, 31 | cover rebate |
| `cover_t`, `cover_gap` | 2, 0.2 | cover plate and its clearance |
| `panel_d` | 0.5 | recess on the back of the cover |
| `cable_w`, `cable_h` | 10, 5 | cable slot in the cover |
| `screen_tilt` | 0 deg | screen tilt. Keep it at 0. |
| `arm_d`, `arm_x`, `arm_y`, `arm_z` | 4.5, 14.5, &minus;4, 24 | arms |
| `hand_d`, `hand_x`, `hand_y`, `hand_z` | 10, 18, &minus;16, 24 | hands |
| `bar_y`, `bar_z` | &minus;16.4, 24 | dumbbell bar |

The screen sizes do not scale with the figure. They match the real module.

## The screen

Your module: 27.5 &times; 28 &times; 17.3 mm board, glass face, a 14 mm 4-pin
header on the back, I2C address 0x3C.

The screen goes in from the back, flat. Its face sits 1.15 mm behind the
front of the head, against the back of the window rim.

- **Window** in the face: 24 &times; 13.5 mm, centre height 50.1, 1.1 mm deep.
  The active area of the module is 21.7 &times; 10.9 mm, so the picture is
  fully visible.
- **Glass pocket**: 27.9 &times; 24.6 mm, 2 mm deep, centre height 52.0. It
  takes the raised glass and the small bumps on the front of the board.
- **Cavity**: 29.5 &times; 29 mm, centre height 50.1, corner radius 1.5, open
  to the back. It takes the square board and the pins.
- **Cover rebate**: 31.5 &times; 31 &times; 2 mm, open to the back. The cover
  is 0.2 mm smaller than the rebate on each side.

The cable slot is 10 &times; 5 mm, with 1 mm rounded corners. It sits in the
middle of the 20 &times; 18 mm panel on the back of the cover, so 5 mm of
plate stays on each side of it and 6.5 mm above and below. It takes a
4-pin header and four wires.

The old screen recess was 26.9 &times; 23.6 mm and was 1.5&deg; tilted. The board did
not fit, and the glass pushed into the front wall. The current spaces are
bigger and the screen lies flat.

The fit was checked against the built body: 6,401 points of the screen model,
no point inside the solid. Run the same test after you change `cavity_*` or
`pocket_*`.

## Standing

The two feet are 14 &times; 18 mm with a flat sole. With an even density the
centre of mass sits at y &minus;1.1, z 41.8. The tipping angles are about
9.6&deg; forward, 12.6&deg; back and 20&deg; to the side. The forward margin
was about 4.2&deg; with the old 12 &times; 13 mm feet, so the new base is
twice as safe.

The feet reach about 1 mm past the body outline at the back corners. This is
the cost of the wider base, and it is hidden in the front view.

## Timeline

1. `Footleft`, `Footright` sketches, extrude, sole fillet.
2. `BodySketch`, extrude, `Body base` fillet.
3. `HeadSketch`, extrude, `Head top` and `Head bottom` fillets.
4. `BandSketch`, extrude, `Band edges` chamfer.
5. `Buffy solid` join.
6. `Hollow head` cut, `Glass pocket`, `Screen window`, `Cover rebate`.
7. `Arm left`, `Arm right`, `Hand left`, `Hand right`, `Bar bore`, `Bar slot`.
8. `Mouth groove`.
9. `Place screen`, `Place dumbbell`.
10. `Cover base`, `Cover step`, `Cover spigot`, `Cover panel`, `Cable slot`.
11. Colours: body `#B7E7BC`, cover `#9CCFA4`, screen `#2B3A55`, dumbbell
    `#7C8A93`.

## Print

- **Body**: upright, feet on the plate. No supports. The cavity opens to the
  back, so nothing holds the screen pocket up.
- **Cover**: already lying flat. 2 mm plate, 4 mm with the spigot.
- 0.4 mm nozzle, 0.12 to 0.2 mm layers. Resin also works; the window rim is
  the part that shows.
- Volume: body 50.7 cm&sup3;, cover 3.2 cm&sup3;. Both meshes are watertight.
- The head overhangs the body by 5.5 mm on each side. Add a little support
  under the chin if your printer sags on that overhang.
- Sand the cover edges if it is tight in the rebate. Do not sand the recessed
  panel; it is only 0.5 mm deep.

## Assembly

1. Push the screen into the open back of the head, glass first.
2. Push it forward until the board sits in the cavity. Do not tilt it.
3. Put the four wires through the 10 &times; 5 mm slot in the cover.
4. Press the cover into the rebate. The panel faces out.
5. Press the dumbbell bar into the open slots in the hands.

## Paint

The model prints in one colour. Paint the body #b8e7bc. Paint the band, the two
hands and the two feet #547d58. The "w" mouth groove is black. The eyes come
from the screen, not from paint. There are no cheeks to paint.
