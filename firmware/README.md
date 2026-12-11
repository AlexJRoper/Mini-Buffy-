# Buffy eyes — procedural expression engine

Buffy has a 0.96 inch white OLED where his eyes were. This firmware draws his
eyes on that screen.

The look follows the reference art. Two tall oval eyes with a bright white
sclera, a large dark pupil, and two catchlights: a big light at the upper left
and a small dot at the lower right. The eyes fill the screen. The idle face has
no floating brows, no iris rings, no hearts or stars, and no halo. The thinking,
waiting and session screens add their own marks, described below.

The physical head already has the little "w" mouth, 5.8 mm below the screen
window. The idle face draws the eyes only. The state screens add falling code,
question-mark pupils or pupil checks. None of them draws a mouth.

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

# watch the serial log at 921600 baud
arduino-cli monitor -p /dev/cu.usbserial-XXXX -c baudrate=921600
```

Use `--fqbn esp32:esp32:esp32doit-devkit-v1` if your board shows up as a DOIT
ESP32 DEVKIT V1. In the Arduino IDE, pick "ESP32 Dev Module" and click Upload.

The build uses about 81 percent of the program space and about 26 percent of the
RAM. The deck is the largest single part of the RAM; WiFi and the web server use
most of the rest.

## First setup

A new board has no WiFi. On the first boot the OLED shows:

```
BUFFY SETUP
Join Buffy-Setup
Pass buffy-1A2B
Open 192.168.4.1
```

1. Flash the board, as above.
2. On your phone, join the **Buffy-Setup** network. The OLED shows its
   password (four hex digits after `buffy-`).
3. The setup page opens by itself. If it does not, open
   `http://192.168.4.1`.
4. Pick your 2.4 GHz network, type its password and press **Save and restart
   Buffy**. The board restarts, joins your WiFi, and the hotspot turns off.

The page scans the nearby 2.4 GHz networks. The ESP32 cannot use 5 GHz. If the
password is wrong, the board starts the hotspot again; join it and try again.
The board also works on USB with no WiFi. The setup page has the steps for the
Mac bridge and the Freebuff hooks.

The board stores the WiFi name and password in its flash. You do not edit
`config.h` to change WiFi. A name in `BUFFY_WIFI_SSID` is used once for
migration and then saved to flash.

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

The arithmetic space is millions of faces. The guest deck uses 1024 different
ones at a time, so the guests stay varied for a long time. When the deck is
empty, the engine shuffles a new one. A short list of the last 48 faces stops a
repeat right after a reshuffle. The motion also changes: two faces with the
same numbers get a different spring kick and gaze path.

The test tool measured 20,000 guest expressions with the default seed:
**19,996 were unique** (four faces came back once). Other seeds are close. The
animation still differs on a repeat. Every preset builds a full deck of 1024
different faces.

## Main face and guests

Most of the time Buffy wears one stable main face: the calm neutral eyes. He
keeps it for 7 to 15 seconds and looks around the desk. The whole eye pair
sweeps about 13.5 pixels left or right and 8 pixels up or down, and each new
look point is usually far from the last one, so the pair crosses the screen.
The pupils scan quickly and wide inside the eyes at the same time.

Then a guest expression from the deck appears for 2.6 to 6.5 seconds. The guest
is one of the 22 archetypes, changed by the preset and the random modifiers. It
moves in its own way: a happy face travels farther than a bored face, a Focus
face holds a stare, and Scared or Furious move fast. Every new face also gives
the eye pair a small push in its look direction, so the change reads as body
language. When the guest ends, the main face comes back, and the eyes glide to
it instead of snapping. The preset changes the guests, not the main face.

The hold values in `config.h` set the guest time. The main face time is fixed in
the engine at 7 to 15 seconds.

The engine also does these things without a new face:

- **Blinks**: one every 6.5 to 14.5 seconds, and each blink is about 240 to
  360 ms. A second blink can follow at once, but a third cannot. Sleepy and
  bored faces blink slower; scared faces blink a little faster. A face change
  does not reset the blink timer.
- **Pupil pop**: the pupil springs out at the start of a face.
- **Bounce**: a spring with a kick, plus a slow breathing bob.
- **Gaze**: on the main face a new pupil point comes every 0.3 to 1.1 seconds.
  On a guest it comes every 0.3 to 0.9 seconds, and faster on a Scared face.
  The pupil travel is wider, and more than half the time the pupils look toward
  the new head target.
- **Eye drift**: the main face scans about 13.5 pixels left or right and 8
  pixels up or down on a quick spring. A guest scans 10.5 to 13.7 pixels left or
  right and 5.6 to 8 pixels up or down, scaled by its bounce.
- **Shake**: a short tremble of the eye pair, about 3 pixels, that fades out
  in under a second. It reads as tension, not as a broken screen.
- **Pupil pulse**: a slow size change at the face's own tempo.

## The 22 archetypes

| Name | Look |
|------|------|
| neutral | Calm, centred eyes |
| happy | Open top, strong lower-lid smile |
| skeptical | One eye half down, one arched, hard side look |
| shocked | Widest eyes, tiny pupils, straight stare |
| furious | Heavy kinked lids, pin pupils, glare down |
| sad | Outside corners down, look down |
| sleepy | Almost shut, look down |
| love | Tall eyes, biggest pupils |
| mischief | One eye wide, one shut, hard side look |
| dramatic | Tall stage eyes, medium pupils, look up |
| glitch | Mismatched lids, crossed gaze |
| dazed | Uneven lids, loose side look |
| focus | Narrow eyes, pin pupils, straight stare |
| laugh | Full lower-lid squint, huge pupils, bouncy |
| smug | Both eyes half shut, big pupils, side look |
| scared | Wide eyes, small pupils, look up |
| bored | Flat heavy lids, look away |
| hypno | Wide eyes, huge pupils, mild cross-eye |
| confused | One lid up, one down, eyes cross and look up |
| excited | Wide tall eyes, big pupils, bouncy, look up |
| proud | Calm half lids, big pupils, look up and away |
| shy | Small eyes, look down and to one side, small pupils |

## Agent states and the automatic bridge

Buffy follows the Freebuff agent on this Mac. A small bridge sends the state,
model and time over USB. You do not pick a mode or type the model and the time.

The bridge reads the active model from the Freebuff project database and the
time from the Freebuff session endpoint. The agent writes its state to
`~/Library/Application Support/Buffy/buffy_state.json` (see `AGENTS.md`). The
bridge is the login service `~/Library/LaunchAgents/com.buffy.bridge.plist`; it
starts at login and reconnects to the board's USB port by itself.

| State | Face and motion |
|-------|-----------------|
| Idle | The main face and its short guests, with blinks and desk looks. |
| Thinking | A focused, narrow-eyed face, with small code glyphs falling down the screen behind the eyes. |
| Waiting | An open, balanced face that looks at you, with a question mark as each pupil. |
| Error | The shocked face, then the glitched face, about every 1.4 seconds. |
| Done | A happy face with a black check mark in each pupil, for 10 seconds. |

The thinking rain is a set of small code glyphs and dots that fall behind the
eyes, like the Matrix. The waiting mark is a question mark in each pupil, so
the face reads as "I need an answer". The done checks replace the pupils; the
eyes and lids stay the same. These marks belong to their state only. Idle
keeps the clean Buffy look.

The check eyes appear only when the turn really ends. The agent writes `done`
to `buffy_state.json` when the request is complete and checked. The checks
stay for 10 seconds, then the face returns to idle. The bridge never guesses
`done` from a quiet time, because Freebuff's only runnable hooks are the two
tool hooks. If a turn goes quiet without a `done` write, the thinking face
returns to the calm face after `BUFFY_TURN_QUIET` seconds. The screen follows
the agent, with no model pop-up. The model and time are on the dashboard.

The bridge reads the state file and the Freebuff thread's turn state, and it
watches the tool hooks. A `pre_tool` with no `post_tool` yet holds the thinking
face through a long command. A post hook also keeps thinking: the tool ended,
but the reply may still be coming. Freebuff sends no hook for its question
tool, so the agent writes `waiting` just before it asks. A post hook keeps a
fresh `waiting`, `error` or `done` write. The next tool call writes `thinking`
after the answer; the agent writes `thinking` itself after a text-only reply.
The agent writes waiting and done, and the bridge never invents either one.

The board also accepts `POST /status` from the WiFi bridge in
`firmware/status_bridge/`. The JSON states are idle, working, blocked,
completed and error. Its tool hooks stay working after a tool post and go
idle after 45 seconds of quiet; only its chat log finish marker, or an
explicit `completed`, shows the checks. After the first WiFi POST, the board
ignores the USB AUTO state until the next boot. This lets a Buffy on a wall charger follow the
WiFi bridge even when the old USB dashboard bridge is running.

Start the WiFi bridge with `python3 firmware/status_bridge/buffy_bridge.py`.
It listens on `127.0.0.1:8766` and reads the board's `/status` every 5 seconds,
so it can resend the current state after a board reboot. Its `ESP32_IP`
defaults to `buffy.local`. The USB dashboard reads the same `/status`, so its
state label matches the face.

### Set up the bridge

The bridge runs on the Mac where Freebuff runs. The installer is macOS only;
the board's setup page works on any phone.

1. Open Terminal.
2. Run:

       curl -fsSL https://raw.githubusercontent.com/AlexJRoper/Mini-Buffy-/main/firmware/bridge/install.sh | bash

   The script downloads the bridge from GitHub, writes the login service,
   starts it, and prints the hook command. From a local clone you can also run
   `./firmware/bridge/install.sh`.
3. In Freebuff, open **Settings > Hooks**. Add this command to **PreToolUse**
   and **PostToolUse**:

       curl -s -m 2 -o /dev/null -X POST http://127.0.0.1:8791/hook \
         -H 'Content-Type: application/json' --data-binary @-

4. Plug the board into USB. The face follows the agent.

The Mac dashboard is `http://127.0.0.1:8791`; the bridge prints the LAN address
in `~/Library/Logs/buffy-bridge.log`. The board's own dashboard is
`http://buffy.local` on the same network.

The bridge learns the board's IP from the USB link, so a new board needs no IP
setting. Without USB it reads `http://buffy.local/status`. If your network
blocks mDNS, set `BUFFY_BOARD_URL` to the board's IP before you start the
bridge.

### The automatic bridge and live dashboard

The Mac bridge at `firmware/bridge/buffy_bridge.py` is installed as the login
service `~/Library/LaunchAgents/com.buffy.bridge.plist`. It starts at login and
reconnects to the board's USB port by itself. It reads the model from the
Freebuff project database and the time from the Freebuff session endpoint. The
agent writes its state to
`~/Library/Application Support/Buffy/buffy_state.json` (see `AGENTS.md`).

The dashboard is at `http://<this Mac's LAN IP>:8790`; the bridge prints the
exact URL in `~/Library/Logs/buffy-bridge.log`. The same page is on
`http://127.0.0.1:8791` on the Mac. It has no buttons and no model or time fields:

- The current state, the active model and the Freebuff time.
- A live 128 x 64 preview. The bridge streams the display buffer, so the screen
  is in the preview.

The time is the session time when a Freebuff session is running; when no session
is running, it is the daily quota reset. The model is the model of the current
Freebuff thread. The dashboard always shows the model and time. The OLED shows
only the agent face, except the setup screen in setup mode.

The bridge also takes hooks at `POST /hook` on both preview ports: the LAN
address on 8790 and the Mac-only address on 8791. The body is JSON with the
`application/json` content type. It accepts `{"event": "pre_tool"}`,
`{"event": "post_tool"}` or a state in `{"state": "..."}`. A pre tool event
sets `thinking`. A post tool event also sets `thinking`, unless the agent
wrote `waiting`, `error` or `done` in the last 5 seconds; then the bridge
keeps that state. Freebuff has no end-of-turn hook that runs today, so the
bridge does not guess `done`. The agent writes `done` when the turn is
complete; the check eyes stay for 10 seconds, then the face returns to idle.
A `thinking` face with no signal returns to idle after `BUFFY_TURN_QUIET`
seconds (45 by default). `BUFFY_DONE_HOLD` sets the check hold.
`BUFFY_DONE_ON_QUIET=1` brings back the old quiet-to-done guess.
`BUFFY_TOOL_STALE` (900 seconds) drops a tool that never sends its post hook.
An explicit `{"state": "done"}` is immediate. A valid state is
idle, thinking, waiting, error or done; working, blocked and completed are
aliases. The bridge writes `buffy_state.json` and sends the state to the board
over USB when the cable is connected. A Freebuff hook can call it:

    curl -s -m 2 -o /dev/null -X POST http://127.0.0.1:8791/hook \
      -H 'Content-Type: application/json' --data-binary @-

The answer is 200 when the state was saved, 400 for an empty body or an unknown
state, and 415 for another content type. The bridge starts without a USB cable:
it logs one line and keeps the dashboard and the WiFi face running. If port 8790
is already served by this bridge, a second copy says so and exits 0, so a
restart is safe.

After the board gets one WiFi state from the WiFi bridge, it ignores USB states
until the next boot. Then the WiFi bridge owns the face, and this hook writes
the state file and the USB link without a visible change. Reboot the board to
let the USB dashboard drive the face again.

The board stores the WiFi name and password in flash. With no stored WiFi, or
when the saved network does not answer, it starts the **Buffy-Setup** WPA2
hotspot (the password is on the screen) and a captive portal:
join it, or open `http://192.168.4.1`, and the setup page asks for the WiFi
name and password. The board saves them, restarts and joins the network; the
hotspot turns off. A wrong password brings the hotspot back. The setup page
also has the bridge and hook steps. The board works on USB with no WiFi. The
USB bridge is the normal control path; the WiFi bridge is optional.

### Web endpoints

| Path | What it does |
|------|--------------|
| `/` | The live dashboard when WiFi is connected (with a WiFi setup link); the setup page in setup mode |
| `/setup` | The setup page. WiFi saving works only on the setup hotspot. |
| `/scan` | GET: a JSON list of nearby 2.4 GHz networks |
| `/save` | POST: save the SSID and password from the setup hotspot, then restart |
| `/status` | GET: JSON state, IP, fps, WiFi mode, setup flag and SSID. POST: set a state from the WiFi bridge. |
| `/frame` | The 1024 byte screen buffer |
| `/set?state=idle` | Test a state: idle, thinking, waiting, error, done |

The setup page uses `/setup` and `/scan`; `/save` works only on the hotspot. The automatic bridge does
not use them. The serial state commands remain for testing. While the bridge is
connected it re-sends the agent state every second.

## Personality presets

The preset changes the mix of guest archetypes and the chance of a modifier. It
does not change the main face, the palette, the shape controls or the timing.

| Preset | Mood | Asymmetry | Effects | Weird | Lid style |
|--------|------|-----------|---------|-------|-----------|
| `sphere` | The full show. Big drama and comedy. | 25% | 20% | 8% | 25% |
| `deadpan` | Dry, bored, unimpressed. | 25% | 4% | 6% | 10% |
| `goblin` | Chaos. Silly faces and glitches. | 65% | 35% | 45% | 55% |
| `teddy` | Soft, sleepy, friendly. | 20% | 5% | 8% | 15% |
| `showman` | Big reactions, big faces. | 35% | 35% | 15% | 35% |
| `glitch` | Broken robot. Errors and odd eyes. | 55% | 45% | 55% | 65% |

The clean presets, including the default `sphere`, do not use the row-sliced
glitch effect. That gag is for `goblin` and `glitch` only. The glitch face can
still appear in a clean preset, with crossed eyes and no slices.

## Controls

### In `config.h`

Change a value, then upload again.

| Name | Default | What it does |
|------|---------|--------------|
| `BUFFY_PRESET` | `PRESET_SPHERE` | Personality preset |
| `BUFFY_PALETTE` | `PAL_BOLD` | Ink palette |
| `BUFFY_SEED` | `0` | 0 means a new deck on every boot |
| `BUFFY_EYE_SCALE` | `1.00` | Eye size, 0.70 to 1.25 |
| `BUFFY_EYE_GAP` | `58` | Distance between eye centres, 34 to 62 |
| `BUFFY_EYE_Y` | `31` | Eye row, 24 to 40 |
| `BUFFY_EYE_ROUND` | `2.05` | 2 is an oval, 3 is a soft-cornered rectangle |
| `BUFFY_PUPIL_SCALE` | `1.00` | Pupil size, 0.85 to 1.15 |
| `BUFFY_HOLD_MIN_MS` | `2600` | Shortest time on a guest face |
| `BUFFY_HOLD_MAX_MS` | `6500` | Longest time on a guest face |
| `BUFFY_ENERGY` | `1.00` | Blink and bounce speed, 0.6 to 1.4 |
| `BUFFY_EFFECTS` | `1` | 0 removes screen effects |
| `BUFFY_FPS` | `30` | Frame cap |
| `BUFFY_WIFI_SSID` | empty | Leave empty for the setup hotspot. The board stores WiFi in flash; a name here is used once for migration. |
| `BUFFY_WIFI_PASS` | empty | Only used with a name above, for migration. |
| `BUFFY_AP_SSID` | `Buffy-Setup` | Name of the setup hotspot |
| `BUFFY_AP_PASS` | empty | Leave empty for a unique password from the board, shown on the screen. Set 8 or more characters to choose one. |

### Over serial

Type `help` for the list. The console works at 921600 baud. The bridge uses
`AUTO|<state>` and `STREAM|1` on the same port; you do not need them by hand.

```
next              jump to the next expression
freeze / play     hold the current expression / resume
state <name>      idle thinking waiting error done
preset <name>     sphere deadpan goblin teddy showman glitch
palette <name>    bold soft ghost invert scan
eyes <0.7..1.25>  eye size
gap <34..62>      distance between eye centres
pupils <0.85..1.15>  pupil size inside the eye
round <2..3.5>    eye corner roundness
speed <0.6..1.4>  bounce and blink energy
seed <number>     rebuild the deck from a new seed
effects <on|off>  screen effects
stats             preset, face, deck position, home/guest, fps and heap
scan              list the I2C devices on the bus
wifi              show the stored network and WiFi mode
wifi set <name> [password]  store a network and restart
wifi forget       clear the stored WiFi and start the setup hotspot
setup             start the hotspot and show the setup screen (WiFi kept)
setup off         stop the hotspot and go back to the face
```

`stats` also prints the frame time and whether Buffy is on his main face
(`home yes`) or a guest (`home no`). Use it to check the speed on your board.
`scan` must show `0x3C` (or `0x3D`) when the screen is connected.

### Palettes and colour

The SSD1306 has **one ink colour: white**. It cannot show red, green or blue.
The palette therefore changes the ink style, not a hue.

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
| `buffy_eyes.ino` | Setup, loop, OLED output, serial console, WiFi setup and the web dashboard |
| `setup_page.h` | The setup page served on the hotspot |
| `bridge/buffy_bridge.py` | The Mac bridge: Freebuff data, USB link and live dashboard |
| `bridge/install.sh` | One-command macOS installer for the bridge and login service |
| `config.h`, `config.cpp` | All user controls, presets and palettes |
| `expression.h`, `expression.cpp` | Archetypes, modifiers, deck, springs |
| `render.h`, `render.cpp` | The 128 x 64 renderer, no Arduino calls |
| `../expression_sheet.png` | 22 clean reference faces, then 14 deck guests |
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
frames and the manifest. The sheet script reads those files and writes the
sheet, the palette strip and the GIF. The sheet script needs Pillow
(`python3 -m pip install pillow`).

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
