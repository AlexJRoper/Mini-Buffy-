# Mini-Buffy-

Meet Mini Buffy. The Freebuff mascot comes alive. All you need is a 3D printer,
an ESP32 and a 0.96 inch OLED screen (about $2 on AliExpress).

To make your own:

1. print the models
2. connect the ESP32 to the screen:

   | OLED pin | ESP32 pin |
   | --- | --- |
   | GND | GND |
   | VCC | 3V3 |
   | SCL | GPIO22 |
   | SDA | GPIO21 |

3. put it all together
4. flash the firmware with the Arduino IDE

Now you have your Mini Buffy.

## The model

- `BuffyScreenv1.sc` is the current model. It is a SolidCraft file with 78
  named parameters.
- `build_buffy.py` rebuilds that file from the parameters.
- `MODEL.md` gives the sizes, the screen pocket and the print notes.
- `V1 screen/` and `V1 screen reference/` hold the earlier model: `.forma`
  sources, STLs, and the Fusion 360 STEP exports.
- `backup/` holds the model from before the proportions changed.

## The firmware

`firmware/` has the ESP32 sketch, the WiFi setup page, and the Mac bridge that
sends the face state to the board. See `firmware/README.md`.
