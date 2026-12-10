# Buffy with a 0.96" screen

Buffy with a screen in his face. The proportions come from the two reference
images: the original flat art and the 3D render. Every shape is the same:
head, band, body, arms, hands, legs, feet, mouth, and the barbell grip.

Size: **87.0 mm tall, 71.0 mm wide, 52.4 mm deep** (the width includes the
hands). The head is 61.0 mm wide, 47.0 mm deep and 49.0 mm high. The body is
60.0 mm wide and 46.0 mm deep.

Only the face changed:

- The two eyes are gone. A **screen window** is in their place.
- The back of his head is **open**. You put the screen in from the back.
- A **cover** presses into the back. It has one slot for the wires.

## Files

| File | What it is |
| --- | --- |
| `BuffyScreenv1.sc` | The source model (SolidCraft). 3 bodies, 8 sketches, 78 parameters. |
| `build_buffy.py` | Rebuilds `BuffyScreenv1.sc` from the named parameters. |
| `backup/BuffyScreenv1-before-proportions.sc` | The earlier model, before the proportions changed. |
| `V1 screen/` | The earlier model's `.forma` sources and STLs. |
| `V1 screen reference/` | The earlier model exported for Fusion 360: STEP, STL and previews. |

The STL files in `V1 screen/` and `V1 screen reference/` are the **earlier**
model. To print the current one, export STL from `BuffyScreenv1.sc`.

## The screen

Your `Screen.stl` module: PCB 27.5 × 28.0 × 2.1 mm, glass 26.7 × 23.4 × 1.8 mm,
4-pin header 10 × 12 × 3 mm at the bottom edge.

In Buffy:

- **Window** in the face: 24 × 13.5 mm, at z 49.75 to 63.25 mm.
- **Glass recess**: 26.9 × 23.6 × 1.8 mm, right behind the window.
- **Pocket** for the PCB: 28.2 × 29 mm, open at the back, z 40 to 69 mm.
- The pocket is 0.4 mm below the band, so the band stays whole.
- The pins point to the back and down.

The screen goes in from the back. The glass sits in the recess. The PCB stops
on the front wall. No glue and no clips: the cover holds it.

The window centre is 56.5 mm from the feet, 65 % of the height. The eyes sit
where the reference puts them.

## The mouth

The squiggle mouth is the same shape as your original: the little "w" smile.
It is a **groove 1.2 mm deep** in the face, 1.8 mm wide, at z 44.5 to 46 mm.
A groove shows in one-colour resin. A raised mouth of the same colour would
look flat. The wall behind it is 3.0 mm thick, so the groove is strong. The
face is vertical in the print, so the groove needs no support.

## Assembly

1. Push the screen into the open back. Glass first.
2. Let the 4 pins point to the back.
3. Push the wires through the 12 mm slot at the bottom of the cover.
4. Press the cover into the back until it is flush.
5. To open: put a 3 mm pin in the hole near the top of the cover and pull.

## Print

Export the body and the cover from `BuffyScreenv1.sc` as STL, then place them
on the plate.

- **Body**: upright, feet on the plate. The soles are flat, so the feet need
  no support. The face is vertical, so the window edge and the mouth stay
  sharp.
- **Cover**: flat, outside face down. 3.6 mm high, 12 layers. No support.
- Add supports under the chin, under the hands and arms, under the lower rim
  of the band, and under the **ceiling of the head pocket** (z 69 mm).
  You can reach the pocket through the open back.
- 0.04 to 0.05 mm layers. Normal or high-speed resin.
- Height is 87.0 mm: 1740 layers at 0.05 mm, 2175 at 0.04.
- Resin is about 166 cm³ for both parts (body 163.6, cover 2.8).
- The cover is 29.4 mm wide in a 29.8 mm rebate. Sand the edges a little if it
  is tight. Do not sand the slot.

Why upright: this height gives the fewest layers that still keep the face
vertical. Lying down would be shorter but the face would then point down, and
the window edge and the mouth would come out rough.

## Notes

- The barbell grip: hand bore Ø4.03 mm. Your old bar is Ø4.0 mm, so it will be
  a tight press fit. Sand the bar a little.
- `Screen.stl` cannot be loaded by Sculta, so the fit was checked with a box
  model of the module. Check the real screen in the printed part.
