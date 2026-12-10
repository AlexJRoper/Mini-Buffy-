# V1 screen — Fusion 360 and STL models

The V1 screen Buffy, ready for Autodesk Fusion 360, plus the print files.
All sizes are millimetres, Z-up, feet on z = 0.

## Files

| File | What it is |
| --- | --- |
| `buffy_screen_body.step` | The body with the screen window and the open back. Solid, not a mesh. |
| `buffy_screen_body.stl` | The same body, for the printer. |
| `buffy_screen_cover.step` | The back cover. Solid. |
| `buffy_screen_cover.stl` | The same cover, for the printer. |
| `dumbbell.step` | The barbell. Solid. |
| `dumbbell.stl` | The same barbell, for the printer. |
| `buffy_screen_assembly.step` | Body and cover in one file, in their correct places. |
| `*_preview.png` | One view of each part. |

## How to open the CAD files

A STEP file (`.step`) is a CAD file. Fusion 360 opens it at full size with real
faces, edges and holes. You can then measure, edit and change it. Use
**Insert → Insert from file** (or drag the file into Fusion).

A native Fusion file (`.f3d`) can only be written by Fusion. So open the STEP,
then use **File → Save as** to keep your own `.f3d`. The STEP is the model that
goes in.

The body STEP is 36 MB, because the rounded head and torso are made of many
small faces. It opens in Fusion, but give it a minute.

## The sizes

- Body: 49.45 × 38.77 × 87.00 mm. Watertight, 1 shell.
- Cover: 29.40 × 3.60 × 29.60 mm. Watertight, 1 shell.
- Dumbbell: 77.00 × 15.98 × 15.98 mm. Watertight, 1 shell.

Body features: window 24 × 13.5 mm, glass recess 26.9 × 23.6 × 1.8 mm,
PCB pocket 28.2 × 29 mm open at the back, mouth groove 1.4 mm deep,
barbell bore Ø4.03 mm with an open slot. Cover: 12 × 6 mm wire slot and a
Ø3 mm pull hole. See `../MODEL.md` for the full description and the print
notes.

## Where the source is

The source models are still in `../V1 screen`:

- `buffy_screen.forma` — body and cover, together.
- `dumbbell.forma` — the barbell.

A `.forma` file holds text for the Sculta tool, so you can rebuild any file
here. In the folder with the `.forma` files:

```bash
# body only: keep "buffy", drop "cover"
cp "buffy_screen.forma" /tmp/base.sculta
{ cat /tmp/base.sculta; printf '\ndel("cover")\n'; } > /tmp/body.sculta

npx -y -p sculta-3d sculta eval --strict --scene \
  --out buffy_screen_body.step /tmp/body.sculta
npx -y -p sculta-3d sculta eval --strict --scene \
  --out buffy_screen_body.stl /tmp/body.sculta
```

Swap `del("cover")` for `del("buffy")` to get the cover. Use `--scene` to keep
every named part, and check `WT=ok NM=0` in the output.

## Print

Use the STL files. These are the same shapes as `../V1 screen`:

- Body: upright, feet on the plate, face vertical. Supports under the chin,
  the hands, the lower rim of the band and the ceiling of the head pocket.
- Cover: flat, outer face down. No support.
- Dumbbell: on its side, a few supports at mid-span.
- Resin, 0.04 to 0.05 mm layers.
