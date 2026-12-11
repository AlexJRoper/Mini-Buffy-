<div align="center">

<img src="previews/buffy_iso.png" width="430" alt="Mini Buffy: a rounded green robot with a screen face, holding a dumbbell">

# Mini Buffy

**The Freebuff mascot, alive on your desk.**

74 mm of green plastic, one ESP32, one 0.96&Prime; OLED screen.
His eyes follow what your agent does, and the little screen face reacts in real time.

<a href="LICENSE"><img src="https://img.shields.io/badge/license-Apache%202.0-2563eb?style=flat-square" alt="Apache 2.0"></a>
<img src="https://img.shields.io/badge/design-SolidCraft-7c3aed?style=flat-square" alt="SolidCraft design">
<img src="https://img.shields.io/badge/board-ESP32-e11d48?style=flat-square" alt="ESP32">
<img src="https://img.shields.io/badge/screen-0.96%E2%80%B3%20OLED-0f172a?style=flat-square" alt="0.96 inch OLED">
<img src="https://img.shields.io/badge/fit-checked%20in%20CAD-059669?style=flat-square" alt="Screen fit checked in CAD">

<a href="#build-it">Build it</a> &middot;
<a href="#the-model">The model</a> &middot;
<a href="#wiring">Wiring</a> &middot;
<a href="#firmware">Firmware</a> &middot;
<a href="#files">Files</a>

</div>

---

## What it is

Mini Buffy is the Freebuff mascot as a small desk robot. He prints as one
green body with a wide flat base, so he stands up on his own. A 0.96&Prime; OLED
module slides in from the back of his head and shows his face. The printed
"w" mouth sits under the window. A back cover seals the screen inside.

A dumbbell presses into the round hands. The firmware runs on an ESP32 and
draws the eyes: two tall ovals with soft catchlights. The board also runs a
WiFi setup page, so you can join it to your network from a phone.

| | |
| --- | --- |
| Height | **74 mm** |
| Width | **45.6 mm** across the head, **77 mm** with the dumbbell |
| Depth | **38.8 mm** |
| Screen window | 24 &times; 13.5 mm, active area 21.7 &times; 10.9 mm |
| Body print | one piece, 50.7 cm&sup3;, no supports |
| Cover print | one piece, 3.3 cm&sup3;, lies flat |
| Design | SolidCraft `.sc`, 129 steps, all named parameters |

## Build it

### What you need

| Part | Detail | Cost |
| --- | --- | --- |
| Body, cover, dumbbell | Print from the STL files in this repo | a few grams of filament |
| Screen | 0.96&Prime; white OLED, 128 &times; 64, SSD1306, I2C, 4 pins, 27.5 &times; 28 &times; 17.3 mm | about $2 |
| Board | ESP32 DevKit, ESP32-WROOM-32U module | about $5 |
| Wires | 4 short jumper wires | - |
| Paint, optional | white for the band, hands and feet, pink for the cheeks | - |

### 1. Print

| File | Part | Notes |
| --- | --- | --- |
| `Mini Buffy Scratch/Buffy.stl` | body, feet, arms, hands | stand it upright on the feet |
| `Mini Buffy Scratch/Cover.stl` | back cover | already lying flat |
| `Mini Buffy Scratch/dumbbellDONE.stl` | dumbbell | print on its side |

- 0.4 mm nozzle, 0.2 mm layers. 0.12 mm or finer gives a nicer face.
- No supports. The soles are flat, and the screen cavity opens to the back.
- The head overhangs the body. If your printer sags there, add a little
  support under the chin.
- Sand the cover edges if it is tight in its rebate. Do not sand the panel.

### 2. Wire

| OLED pin | ESP32 pin | Note |
| --- | --- | --- |
| GND | GND | any ground pin |
| VCC | 3V3 | 3V3 is safe for this module |
| SCL | GPIO22 | I2C clock |
| SDA | GPIO21 | I2C data |

Read the labels on your module first: some boards swap GND and VCC. Never
plug or unplug the screen while the board has power.

### 3. Flash

Open `firmware/buffy_eyes/buffy_eyes.ino` in the Arduino IDE, pick
"ESP32 Dev Module", install the U8g2 library, and upload.
On the first boot the screen shows a **Buffy-Setup** hotspot. Join it from
your phone, pick your 2.4 GHz network, and type the password. The board
restarts and joins your WiFi.

`firmware/` has the command line steps, the state list and the Mac bridge
that sends the live agent state to the board. See
[`firmware/README.md`](firmware/README.md).

### 4. Assemble

1. Push the screen into the open back of the head, glass first.
2. Push it forward until it sits flat in its pocket. It has no tilt.
3. Run the four wires out through the &Oslash;5 mm hole in the cover.
4. Press the cover into the rebate. It sits flush with the back.
5. Press the dumbbell bar into the open slots in the hands.
6. Paint the band, hands and feet white if you want the render look. The
   cheeks are two pink circles, about 9 mm across.

<div align="center">
<img src="previews/buffy_front.png" width="300" alt="Front view: screen window, w mouth, dumbbell, two flat feet">
<img src="previews/buffy_left.png" width="300" alt="Left view: deep foot under the rounded body, dumbbell weight">
</div>

## The model

The whole design is one SolidCraft file: `Mini Buffy Scratch/Buffy.sc`.
Every number is a named parameter, so you can change a size and let the
model follow. `Mini Buffy Scratch/source/build_buffy.py` builds the command
script from those numbers, and `source/make_drawing.py` draws the sheet.

| Part | Size | Detail |
| --- | --- | --- |
| Head | 44 &times; 34 &times; 44 mm | corner radius 9, domed band on top |
| Body | 33 &times; 20 &times; 22 mm | no neck, sits under the head |
| Feet | 2 pads, 14 &times; 18 &times; 8 mm | centres at &plusmn;9 mm, flat soles |
| Hands | balls, &Oslash;10 mm | centres at &plusmn;18 mm, dumbbell bar between them |

**Standing.** The two feet are wide and deep, with a flat sole and a small
bottom fillet. With an even density the centre of mass sits near the middle
of the feet, so he tips at about 9.6&deg; forward, 12.6&deg; back and
20&deg; to the side. He does not fall over on a level desk.

**Screen fit.** The screen is a real 27.5 &times; 28 &times; 17.3 mm module
with a 14 mm pin header, so the head has three spaces:

- **Window**: 24 &times; 13.5 mm, centre height 50.1 mm.
- **Glass pocket**: 27.9 &times; 24.6 mm, 2 mm deep, flat.
- **Cavity**: 29.5 &times; 29 mm, open to the back, corner radius 1.5 mm.

The module goes in flat, with no tilt. The cavity is big enough for the
square corners of the board and for the pins. A full check of the screen
model against the body found **0 of 6,401 screen points inside the solid**.
That check runs in CAD, not on a printed part.

### Drawing

A 1:1 A3 sheet with five views, the sizes and the notes.

<a href="Mini%20Buffy%20Scratch/drawings/Buffy_drawing.pdf">Open the PDF</a> &middot;
<a href="Mini%20Buffy%20Scratch/drawings/Buffy_drawing.svg">SVG source</a>

<a href="Mini%20Buffy%20Scratch/drawings/Buffy_drawing.pdf">
<img src="previews/buffy_drawing.png" width="900" alt="Engineering drawing: front, back, top, left and isometric views with sizes">
</a>

## Wiring

```
        ESP32                     OLED 0.96"
    +-----------+              +-------------+
    |      3V3  +--------------+  VCC        |
    |      GND  +--------------+  GND        |
    |  GPIO22   +--------------+  SCL        |
    |  GPIO21   +--------------+  SDA        |
    +-----------+              +-------------+
```

The screen runs at I2C address 0x3C, or 0x3D if the jumper on the back is
bridged. The firmware finds the address by trying both.

## Firmware

The sketch keeps a deck of 1024 different expressions and deals them one by
one, so you do not see the same face twice in a row. The state that the
agent sends picks the mood.

| State | What you see |
| --- | --- |
| `idle` | calm eyes, slow blinks |
| `thinking` | narrow eyes, small code glyphs falling behind them |
| `waiting` | question-mark pupils, a look up at you |
| `done` | a short check |
| `error` | a flat, worried face |

<div align="center">
<img src="firmware/face_sheet.png" width="420" alt="Sheet of Buffy's OLED faces">
<img src="firmware/bridge_dashboard.png" width="420" alt="The Mac bridge dashboard">
</div>

The board also serves a WiFi setup page. The Mac bridge reads the agent state
and posts it to the board over your network, or over USB.

<div align="center">
<img src="docs/setup-page-bridge.png" width="420" alt="Setup page, bridge step">
<img src="docs/setup-page-mobile.png" width="220" alt="Setup page on a phone">
</div>

Full details: [`firmware/README.md`](firmware/README.md).

## Files

```
Mini Buffy Scratch/
  Buffy.sc                   the SolidCraft design (editable)
  Buffy.json                 the build script the CLI runs
  Buffy.stl                  body, ready to print
  Cover.stl                  back cover, ready to print
  dumbbellDONE.stl           dumbbell, ready to print
  drawings/                  A3 sheet: SVG, PNG, PDF
  parts/                     the screen and dumbbell models
  source/build_buffy.py       builds Buffy.json
  source/make_drawing.py      builds the drawing
firmware/
  buffy_eyes/                the ESP32 sketch
  bridge/                    the Mac bridge
  README.md                  wiring, flash steps, states
docs/                        setup page screenshots
previews/                    the renders on this page
V1 screen/, V1 screen reference/, Original/, backup/
                             earlier versions, kept for reference
MODEL.md                     sizes, parameters and print notes
```

Rebuild the model and the drawing:

```
cd "Mini Buffy Scratch"
python3 source/build_buffy.py
/Applications/SolidCraft.app/Contents/MacOS/solidcraft-cli run Buffy.json --save Buffy.sc
python3 source/make_drawing.py
```

Export `Buffy.stl` and `Cover.stl` from `Buffy.sc` with `file.export_stl`
(quality fine).

## Status and limits

- Both STL files are watertight: every edge is shared by two triangles.
- The screen fit and the standing margin are checked in the CAD model.
  They are not checked on a printed part yet.
- The feet reach about 1 mm past the body outline at the back corners. This
  is the cost of the wider base.
- `MODEL.md` holds the parameter table, the screen spaces and the print
  notes.

## License

Apache 2.0. See [LICENSE](LICENSE). Buffy is the Freebuff mascot; this
project is a fan build for your own desk.
