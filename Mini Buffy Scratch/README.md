# Mini Buffy — files

Mini Buffy is the Freebuff mascot with a 0.96" OLED screen and a dumbbell.
The model is 74 mm tall. The build is fully parametric in SolidCraft.

## Print files

- `Buffy.stl` — body, feet, arms, hands, band. Print upright on the feet.
- `Cover.stl` — back cover for the screen cavity. Press it in from the back.
- `dumbbellDONE.stl` — the dumbbell. Press the bar into the slots in the hands.

The `*DONE.stl` files are older exports. Print `Buffy.stl` and `Cover.stl`.

## Model

- `Buffy.sc` — the SolidCraft design. Open it in SolidCraft to edit.
- `Buffy.json` — the generated build script (129 commands, named parameters).

## Drawing

- `drawings/Buffy_drawing.pdf` — A3, 1:1, five views and the title block.
- `drawings/Buffy_drawing.png`, `drawings/Buffy_drawing.svg` — same sheet.

## Source

- `source/build_buffy.py` — makes `Buffy.json`. All numbers live at the top.
- `source/make_drawing.py` — makes `drawings/Buffy_drawing.svg`.

## Parts

- `parts/Screen.stl` — the 0.96" OLED module, 27.5 x 28 x 17.3 mm.
- `parts/dumbbell.stl` — the dumbbell, 77 x 16 x 16 mm.

## Archive

- `archive/Buffy.sc.bak` — older design file, kept for reference.

## Rebuild

Run these from this folder:

    python3 source/build_buffy.py
    /Applications/SolidCraft.app/Contents/MacOS/solidcraft-cli run Buffy.json --save Buffy.sc
    python3 source/make_drawing.py

Export both STL files from `Buffy.sc` with `file.export_stl` (quality fine).
