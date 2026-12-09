# Buffy eyes — procedural expression engine

Buffy has a 0.96 inch white OLED where his eyes were. This firmware draws his
eyes on that screen.

The look follows the reference art. Two tall oval eyes with a bright white
sclera, a large dark pupil, and two catchlights: a big light at the upper left
and a small dot at the lower right. The eyes fill the screen. There are no
floating brows, no iris rings, no hearts or stars, and no halo or ripple in the
background.

The physical head already has the little "w" mouth, 5.8 mm below the screen
window. The firmware draws the eyes only. It does not draw a mouth.

A base archetype gives each emotion its eye shape. Random modifiers make every
face different. The engine builds a deck of **1024 expressions with no
duplicates**, shuffles it, and deals it. It builds a new deck when the old one
is empty. You do not see the same expression twice in one deck.

## Hardware

| Part | What it is |
|------|------------|
| Screen | 0.96 inch white OLED, 128 x 64 pixels, SSD1306 controller, I2C |
| Board | ESP32U (ESP32-WROOM-32U module on an ESP32 DevKit board) |
| Library | U8g2 (drives the SSD1306) |

The module has 128 x 64 pixels, white on black, and answers at I2C address 0x3C
by default (0x3D if the jumper on the back is bridged). The pin order is GND,
VCC, SCL, SDA.

The window in the 3D model is 24 x 13.5 mm. The active area of this screen is
about 21.7 x 10.9 mm, so the whole 128 x 64 picture is visible.

## Wiring

| OLED pin | ESP32 pin | Note |
|----------|-----------|------|
| GND | GND | Any GND pin |
| VCC | 3V3 | 3V3 is safe for this module |
| SCL | GPIO22 | I2C clock |
| SDA | GPIO21 | I2C data |

Check three things before you power up:

1. Read the labels on your screen. Some modules swap GND and VCC.
2. Find GPIO21 and GPIO22 on your board. If your board uses other pins, change
   `I2C_SDA` and `I2C_SCL` in `buffy_eyes.ino`.
3. Connect the screen to 3V3, not 5V, unless the label says 5V only.

Do not connect or remove the screen while the board has power.

## Build and upload

This project was built with `arduino-cli` 1.5.1, ESP32 core 3.3.11 and U8g2
2.36.19.

```
# once
arduino-cli lib install U8g2

# build
cd firmware/buffy_eyes
arduino-cli compile --fqbn esp32:esp32:esp32

# upload (find your port with: arduino-cli board list)
arduino-cli upload --fqbn esp32:esp32:esp32 -p /dev/cu.usbserial-XXXX

# watch the serial log at 115200 baud
arduino-cli monitor -p /dev/cu.usbserial-XXXX -c baudrate=115200
```

Use `--fqbn esp32:esp32:esp32doit-devkit-v1` if your board shows up as a DOIT
ESP32 DEVKIT V1. In the Arduino IDE, pick "ESP32 Dev Module" and click Upload.

The build uses about 25 percent of the program space and about 19 percent of the
RAM. The deck is the largest part of the RAM.

## How one expression is made

Each expression is a small set of numbers. The engine picks a base archetype,
then changes it with random modifiers:

| Part | Values | What it does |
|------|--------|--------------|
| Lids | 0 to 26 rows on each eye | How open each eye is |
| Lid slant | -6 to 6 on each eye | Angry or sad corner |
| Lid bow | 0 to 4 rows | Soft arch in the upper lid |
| Lid style | flat, arch, kink | Brow attitude without a brow |
| Bottom lid | 0 to 5 rows | Squint from below |
| Pupil | 0 to 4 | Pupil size, small to huge |
| Gaze | -3 to 3 in each direction | Where he looks |
| Divergence | -2 to 2 | Crossed or wall eyes |
| Eye body | 5 sizes, 3 aspects, left/right asymmetry | Big, small, tall, wide |
| Effect | shake, glitch, flash, zoom | Screen gag |
| Bounce | 0 to 4 | How much he bobs |
| Tempo | 0 to 3 | Speed of the pupil pulse and the bob |

All of these are in one `ExpParams` record. The record has 21 bytes. The engine
hashes the whole record. Two records with the same hash are the same face, and
the deck never holds two of them.

The arithmetic space is millions of faces. The deck uses 1024 different ones at
a time. That is enough for about one hour at 3 seconds per face, or more when a
face stays longer. When the deck is empty, the engine shuffles a new one. A
short list of the last 48 faces stops a repeat right after a reshuffle. The
motion also changes: two faces with the same numbers get a different spring
kick, gaze path and blink time.

The test tool measured 20,000 expressions (about one day at 4.3 seconds each)
with the default seed: **19,999 were unique**. One face came back a second time.
Other seeds are close. The animation still differs on the repeats. Every preset
builds a full deck of 1024 different faces.

The engine also does these things without a new face:

- **Blinks**: 130 to 220 ms, with double blinks now and then. Sleepy and bored
  faces blink slower. Scared faces blink faster.
- **Pupil pop**: the pupil springs out at the start of a face.
- **Bounce**: a spring with a kick, plus a slow breathing bob.
- **Gaze**: a new point every 0.3 to 1.8 seconds, with a spring and a small
  drift. Some faces look around more than others.
- **Pupil pulse**: a slow size change at the face's own tempo.

## The 18 archetypes

| Name | Look |
|------|------|
| neutral | Open eyes, small changes |
| happy | Open, lower lids up, soft arch |
| skeptical | One eye lower, one lid arched, look to the side |
| shocked | Wide open, huge pupils, tall eyes |
| furious | Heavy kinked lids, small pupils, glare down |
| sad | Heavy lids, outside corners down, look down |
| sleepy | Heavy lids, slow blinks |
| love | Big soft eyes, biggest pupils |
| mischief | One eye squinted, look to the side |
| dramatic | Big open eyes, tall, big pupil |
| glitch | Uneven lids, crossed gaze, broken slices |
| dazed | Uneven lids, loose gaze |
| focus | Narrow steady eyes, small pupils |
| laugh | Squeezed from below, bouncy |
| smug | One eye half shut, look to the side |
| scared | Wide eyes, huge pupils, tall |
| bored | Flat heavy lids, look away |
| hypno | Soft round eyes, slow float |

## Personality presets

The preset changes the mix of archetypes and the chance of a modifier. It does
not change the palette, the shape controls or the timing.

| Preset | Mood | Asymmetry | Effects | Weird |
|--------|------|-----------|---------|-------|
| `sphere` | The full show. Big drama and comedy. | 35% | 20% | 12% |
| `deadpan` | Dry, bored, unimpressed. | 25% | 4% | 6% |
| `goblin` | Chaos. Silly faces and glitches. | 65% | 35% | 45% |
| `teddy` | Soft, sleepy, friendly. | 20% | 5% | 8% |
| `showman` | Big reactions, big faces. | 35% | 35% | 15% |
| `glitch` | Broken robot. Errors and odd eyes. | 55% | 45% | 55% |

## Controls

### In `config.h`

Change a value, then upload again.

| Name | Default | What it does |
|------|---------|--------------|
| `BUFFY_PRESET` | `PRESET_SPHERE` | Personality preset |
| `BUFFY_PALETTE` | `PAL_BOLD` | Ink palette |
| `BUFFY_SEED` | `0` | 0 means a new deck on every boot |
| `BUFFY_EYE_SCALE` | `1.00` | Eye size, 0.70 to 1.25 |
| `BUFFY_EYE_GAP` | `52` | Distance between eye centres, 34 to 62 |
| `BUFFY_EYE_Y` | `31` | Eye row, 24 to 40 |
| `BUFFY_EYE_ROUND` | `2.05` | 2 is an oval, 3 is a soft-cornered rectangle |
| `BUFFY_PUPIL_SCALE` | `1.00` | Pupil size, 0.85 to 1.15 |
| `BUFFY_HOLD_MIN_MS` | `2200` | Shortest time on a face |
| `BUFFY_HOLD_MAX_MS` | `6200` | Longest time on a face |
| `BUFFY_ENERGY` | `1.00` | Blink and bounce speed, 0.6 to 1.4 |
| `BUFFY_EFFECTS` | `1` | 0 removes screen effects |
| `BUFFY_FPS` | `30` | Frame cap |

### Over serial

Type `help` for the list. The console works at 115200 baud.

```
next              jump to the next expression
freeze / play     hold the current expression / resume
preset <name>     sphere deadpan goblin teddy showman glitch
palette <name>    bold soft ghost invert scan
eyes <0.7..1.25>  eye size
gap <34..62>      distance between eye centres
pupils <0.85..1.15>  pupil size inside the eye
round <2..3.5>    eye corner roundness
speed <0.6..1.4>  bounce and blink energy
seed <number>     rebuild the deck from a new seed
effects <on|off>  screen effects
stats             current preset, face, deck position, fps and heap
scan              list the I2C devices on the bus
```

`stats` also prints the frame time. Use it to check the speed on your board.
`scan` must show `0x3C` (or `0x3D`) when the screen is connected.

### Palettes and colour

The SSD1306 has **one ink colour: white**. It cannot show red, green or blue.
The palette therefore changes the ink style and the brightness, not a hue.

| Palette | Look |
|---------|------|
| `bold` | Solid white, hard edge. The default and the sharpest look. |
| `soft` | Solid white with a fine 8 x 8 dither on the edge only. |
| `ghost` | Outlines only, like a hologram. |
| `invert` | White screen, black eyes. |
| `scan` | Solid white with CRT scan lines. |

If you move to a colour OLED later, the palette table is the one place to add
the colours. The shapes and the engine do not depend on it.

## Files

| File | What it is |
|------|------------|
| `buffy_eyes.ino` | Setup, loop, screen output and serial console |
| `config.h`, `config.cpp` | All user controls, presets and palettes |
| `expression.h`, `expression.cpp` | Archetypes, modifiers, deck, springs |
| `render.h`, `render.cpp` | The 128 x 64 renderer, no Arduino calls |
| `../expression_sheet.png` | 36 faces from one deck |
| `../palette_strip.png` | One face in the five palettes |
| `../expression_motion.gif` | 1.5 seconds of one face |
| `../tools/preview.cpp` | Host renderer and self-test |
| `../tools/sheet.py` | Builds the sheet, strip and GIF |

The screen pocket in `../buffy_screen.forma` takes this screen from the back.
The window is 24 x 13.5 mm and sits where the eyes were. The firmware only
changes what the screen shows; the model did not change.

## Preview without the board

The renderer is pure C++. It runs on a computer, so you can see new faces
without an upload. It uses the same engine and the same renderer as the board.

```
clang++ -std=c++17 -O2 -I firmware/buffy_eyes \
  firmware/tools/preview.cpp firmware/buffy_eyes/expression.cpp \
  firmware/buffy_eyes/render.cpp firmware/buffy_eyes/config.cpp \
  -o /tmp/buffy_preview

/tmp/buffy_preview 96 20261209 /tmp/buffy_frames
python3 firmware/tools/sheet.py /tmp/buffy_frames
```

The tool prints the deck check and the 20,000 face check. It writes the raw
frames, the manifest, the sheet, the palette strip and the GIF. The sheet script
needs Pillow (`python3 -m pip install pillow`).

## If the screen stays black

1. Check the GND and VCC order on the module again. This is the most common
   fault.
2. The firmware checks 0x3C and 0x3D at boot, and it switches to 0x3D when that
   address answers. The 0x3C path is tested. The 0x3D path is not. If the console
   says `WARNING: no oled`, type `scan` to see what answers. A good screen shows
   `0x3C` or `0x3D` in the list.
3. Check the solder joints on the header pins of the screen.
4. If the picture is shifted or broken, the controller may not be an SSD1306.
   Send a photo of the back of the module.

## If the frame rate is low

The sketch sends the whole 128 x 64 frame each time. That is 1024 bytes. On the
test board one frame takes about 40 ms: about 5 ms to draw the face and about
33 ms to send it over I2C at 400 kHz. That gives about 24 frames per second.
`stats` prints both parts.

- The 30 fps cap is above the bus speed, so the bus sets the real rate.
- Set `BUFFY_FPS` to 20 for a steady rate and a little less power.
- A faster bus is the only way to go much above 25 frames per second.
- The I2C clock is the `display.setBusClock(400000)` line in `setup()`. U8g2
  sets the bus clock from that value on every transfer, so `Wire.setClock()` has
  no effect here. You can try `800000`. This is above the SSD1306 data sheet
  limit, the picture can get faults, and it is not tested here. Set it back to
  `400000` if the picture breaks.
