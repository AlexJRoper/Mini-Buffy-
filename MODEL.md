# Buffy with a 0.96" screen

Your original Buffy, scaled down by the same amount in every direction.
Every shape is the same: head, band, body, arms, hands, legs, feet, mouth,
and the barbell grip.

Size: **87.0 mm tall, 49.44 mm wide, 38.77 mm deep**.
The head is 87.0 mm from the feet. The head alone is 43.96 mm high.

Only the face changed:

- The two eyes are gone. A **screen window** is in their place.
- The back of his head is **open**. You put the screen in from the back.
- A **cover** presses into the back. It has one slot for the wires.

## Files

| File | What it is |
| --- | --- |
| `buffy_screen.forma` | The source. |
| `buffy_screen_body.stl` | The body with the window and the open back. |
| `buffy_screen_cover.stl` | The back cover. |
| `buffy_print_plate.stl` | Body and cover, already placed for the printer. |
| `buffy_screen_preview.png` | Front, side, back, and print plate. |

## The screen

Your `Screen.stl` module: PCB 27.5 × 28.0 × 2.1 mm, glass 26.7 × 23.4 × 1.8 mm,
4-pin header 10 × 12 × 3 mm at the bottom edge.

In Buffy:

- **Window** in the face: 24 × 13.5 mm, at z 57.25 to 70.75 mm.
- **Glass recess**: 26.9 × 23.6 × 1.8 mm, right behind the window.
- **Pocket** for the PCB: 28.2 × 29 mm, open at the back, z 47.53 to 76.53 mm.
- The pocket is 0.4 mm below the band, so the band stays whole.
- The pins point to the back and down.

The screen goes in from the back. The glass sits in the recess. The PCB stops
on the front wall. No glue and no clips: the cover holds it.

The window is as high as the band allows. It is 5.8 mm above the mouth.

## The mouth

The squiggle mouth is the same shape as your original: the little "w" smile.
It is a **groove 1.4 mm deep** in the face, 1.8 mm wide, at z 49.1 to 51.4 mm.
A groove shows in one-colour resin. A raised mouth of the same colour would
look flat. The wall behind it is 2.8 mm thick, so the groove is strong. The
face is vertical in the print, so the groove needs no support.

## Assembly

1. Push the screen into the open back. Glass first.
2. Let the 4 pins point to the back.
3. Push the wires through the 12 mm slot at the bottom of the cover.
4. Press the cover into the back until it is flush.
5. To open: put a 3 mm pin in the hole near the top of the cover and pull.

## Print

Use `buffy_print_plate.stl`: both parts in one file, already in the print
position. It is 82.3 × 38.8 × 87.0 mm. The plate is 153.4 × 87 × 165 mm.

- **Body**: upright, feet on the plate. The soles are flat, so the feet need
  no support. The face is vertical, so the window edge and the mouth stay
  sharp.
- **Cover**: flat, outside face down. 3.6 mm high, 12 layers. No support.
- Add supports under the chin, under the hands and arms, under the lower rim
  of the band, and under the **ceiling of the head pocket** (z 76.5 mm).
  You can reach the pocket through the open back.
- 0.04 to 0.05 mm layers. Normal or high-speed resin.
- Height is 87.0 mm: 1740 layers at 0.05 mm, 2175 at 0.04 mm.
- Resin is about 62 cm³ for both parts.
- The cover is 29.4 mm wide in a 29.6 mm rebate. Sand the edges a little if it
  is tight. Do not sand the slot.

Why upright: this height gives the fewest layers that still keep the face
vertical. Lying down would be shorter but the face would then point down, and
the window edge and the mouth would come out rough.

## Notes

- The barbell grip is the same shape, only smaller: hand bore Ø4.03 mm
  (Ø4.4 at the old size). Your old bar is Ø4.0 mm, so it will be a tight
  press fit. Sand the bar a little, or print a dumbbell at 0.916 scale.
- `Screen.stl` cannot be loaded by Sculta, so the fit was checked with a box
  model of the module. Check the real screen in the printed part.
