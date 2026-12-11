#!/usr/bin/env python3
"""Build Buffy.json — Mini Buffy with the 0.96" OLED screen and dumbbell.

Proportions follow the user's reference drawing: the body under the head is
short and wide (0.75 x head width, half the head height) and the weights sit
at the head bottom. The head keeps its size. All face features are placed from
HEAD_Z, so moving the head down moves the whole face with it.

Run from anywhere:  python3 source/build_buffy.py
"""
import json, math, os

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
os.chdir(ROOT)

# --------------------------------------------------------------- key numbers
HEAD_W, HEAD_D, HEAD_H, HEAD_Z = 44, 34, 44, 30
HEAD_R, HEAD_TOP_R, HEAD_BOT_R = 9, 6, 2.5
BODY_W, BODY_D, BODY_H, BODY_Z = 33, 20, 22, 8
BODY_R, BODY_BOT_R = 9, 6
FOOT_W, FOOT_D, FOOT_H, FOOT_X = 14, 18, 8, 9
FOOT_R, FOOT_BOT_R = 4.0, 0.8
ARM_D, ARM_X, ARM_Y, ARM_Z = 4.5, 14.5, -4, 24
HAND_D, HAND_X, HAND_Y, HAND_Z = 10, 18, -16, 24
BAR_Y, BAR_Z = -16.4, 24
BAND_Z, BAND_H, BAND_PROUD = HEAD_Z + 32, 5.5, 0.8      # 62.0
CAV_W, CAV_H, CAV_Z = 29.5, 29, HEAD_Z + 20.1          # 50.1
CAV_R = 1.5
PKT_W, PKT_H, PKT_Z = 27.9, 24.6, 52.0                # glass pocket
PKT_D = 2.0
WIN_W, WIN_H = 24, 13.5
REB_W, REB_H = 31.5, 31
COVER_T, COVER_GAP = 2, 0.2
COVER_Z0 = HEAD_Z + 4.8                                # 34.8
CABLE_W, CABLE_H, CABLE_Z = 10, 5, CAV_Z              # slot in the panel
CABLE_R = 1
SCREEN_TILT = 0                                          # flat face
SCREEN_Y = 1.45
SCREEN_Z = 52.05
PANEL_W, PANEL_H, PANEL_D = 20, 18, 0.5

C = []


def cmd(cid, **p):
    C.append({"command": cid, "params": p})


def par(name, value, comment=""):
    cmd("parameters.add", name=name, value=value, comment=comment)


# ------------------------------------------------------------------ parameters
par("head_w", f"{HEAD_W} mm", "Head width")
par("head_d", f"{HEAD_D} mm", "Head depth")
par("head_h", f"{HEAD_H} mm", "Head height")
par("head_z", f"{HEAD_Z} mm", "Head bottom height")
par("head_r", f"{HEAD_R} mm", "Head corner radius")
par("head_top_r", f"{HEAD_TOP_R} mm", "Head top fillet")
par("head_bot_r", f"{HEAD_BOT_R} mm", "Head bottom fillet")
par("body_w", f"{BODY_W} mm", "Body width")
par("body_d", f"{BODY_D} mm", "Body depth")
par("body_h", f"{BODY_H} mm", "Body height")
par("body_z", f"{BODY_Z} mm", "Body bottom height")
par("body_r", f"{BODY_R} mm", "Body corner radius")
par("body_bot_r", f"{BODY_BOT_R} mm", "Body bottom fillet")
par("foot_w", f"{FOOT_W} mm", "Foot width")
par("foot_d", f"{FOOT_D} mm", "Foot depth")
par("foot_h", f"{FOOT_H} mm", "Foot height")
par("foot_x", f"{FOOT_X} mm", "Foot from the middle")
par("foot_r", f"{FOOT_R} mm", "Foot corner radius")
par("foot_bot_r", f"{FOOT_BOT_R} mm", "Foot bottom fillet")
par("band_z", f"{BAND_Z} mm", "Band bottom height")
par("band_h", f"{BAND_H} mm", "Band height")
par("band_proud", f"{BAND_PROUD} mm", "Band proud of the head")
par("cavity_w", f"{CAV_W} mm", "Screen cavity width")
par("cavity_h", f"{CAV_H} mm", "Screen cavity height")
par("cavity_z", f"{CAV_Z} mm", "Screen cavity centre height")
par("cavity_r", f"{CAV_R} mm", "Screen cavity corner radius")
par("pocket_w", f"{PKT_W} mm", "Screen pocket width")
par("pocket_h", f"{PKT_H} mm", "Screen pocket height")
par("pocket_z", f"{PKT_Z} mm", "Screen pocket centre height")
par("pocket_d", f"{PKT_D} mm", "Screen pocket depth")
par("window_w", f"{WIN_W} mm", "Window width")
par("window_h", f"{WIN_H} mm", "Window height")
par("window_z", f"{CAV_Z} mm", "Window centre height")
par("rebate_w", f"{REB_W} mm", "Cover rebate width")
par("rebate_h", f"{REB_H} mm", "Cover rebate height")
par("cover_t", f"{COVER_T} mm", "Cover thickness")
par("cover_gap", f"{COVER_GAP} mm", "Cover clearance")
par("panel_d", f"{PANEL_D} mm", "Cover panel depth")
par("cable_w", f"{CABLE_W} mm", "Cable slot width")
par("cable_h", f"{CABLE_H} mm", "Cable slot height")
par("screen_tilt", f"{SCREEN_TILT} deg", "Screen tilt up")
par("arm_d", f"{ARM_D} mm", "Arm diameter")
par("arm_x", f"{ARM_X} mm", "Arm from the middle")
par("arm_y", f"{ARM_Y} mm", "Arm at the body")
par("arm_z", f"{ARM_Z} mm", "Arm height")
par("hand_d", f"{HAND_D} mm", "Hand diameter")
par("hand_x", f"{HAND_X} mm", "Hand from the middle")
par("hand_y", f"{HAND_Y} mm", "Hand depth")
par("hand_z", f"{HAND_Z} mm", "Hand height")
par("bar_y", f"{BAR_Y} mm", "Bar depth")
par("bar_z", f"{BAR_Z} mm", "Bar height")

# ----------------------------------------------------------------------- feet
for sx, nm in ((-1, "left"), (1, "right")):
    cmd("sketch.create", plane="XY", offset="0", name=f"Foot{nm}")
    cmd("sketch.draw.dimensioned",
        command="sketch.rectangle.rounded",
        params={"p0": [sx * FOOT_X - FOOT_W / 2, -FOOT_D / 2],
                "p1": [sx * FOOT_X + FOOT_W / 2, FOOT_D / 2], "radius": "foot_r"},
        dimensions={"width": "foot_w", "height": "foot_d"})
    cmd("sketch.finish")
    cmd("solid.extrude", distance="foot_h", operation="new",
        body_name=f"Foot_{nm[0].upper()}", name=f"Foot {nm}")
    cmd("solid.fillet", edges=[[sx * FOOT_X, -FOOT_D / 2, 0]], radius="foot_bot_r",
        name=f"Foot {nm} base")

# ----------------------------------------------------------------------- body
cmd("sketch.create", plane="XY", offset="body_z", name="BodySketch")
cmd("sketch.draw.dimensioned",
    command="sketch.rectangle.rounded",
    params={"p0": [-BODY_W / 2, -BODY_D / 2], "p1": [BODY_W / 2, BODY_D / 2],
            "radius": "body_r"},
    dimensions={"width": "body_w", "height": "body_d"})
cmd("sketch.finish")
cmd("solid.extrude", distance="body_h", operation="new", body_name="Body", name="Body")
cmd("solid.fillet", edges=[[0, -BODY_D / 2, BODY_Z]], radius="body_bot_r",
    name="Body base")

# ----------------------------------------------------------------------- head
cmd("sketch.create", plane="XY", offset="head_z", name="HeadSketch")
cmd("sketch.draw.dimensioned",
    command="sketch.rectangle.rounded",
    params={"p0": [-HEAD_W / 2, -HEAD_D / 2], "p1": [HEAD_W / 2, HEAD_D / 2],
            "radius": "head_r"},
    dimensions={"width": "head_w", "height": "head_d"})
cmd("sketch.finish")
cmd("solid.extrude", distance="head_h", operation="new", body_name="Head", name="Head")
cmd("solid.fillet", edges=[[0, -HEAD_D / 2, HEAD_Z + HEAD_H]], radius="head_top_r",
    name="Head top")
cmd("solid.fillet", edges=[[0, -HEAD_D / 2, HEAD_Z]], radius="head_bot_r",
    name="Head bottom")

# ----------------------------------------------------------------------- band
cmd("sketch.create", plane="XY", offset="band_z", name="BandSketch")
cmd("sketch.draw.dimensioned",
    command="sketch.rectangle.rounded",
    params={"p0": [-(HEAD_W / 2 + BAND_PROUD), -(HEAD_D / 2 + BAND_PROUD)],
            "p1": [HEAD_W / 2 + BAND_PROUD, HEAD_D / 2 + BAND_PROUD],
            "radius": "head_r + band_proud"},
    dimensions={"width": "head_w + 2*band_proud", "height": "head_d + 2*band_proud"})
cmd("sketch.finish")
cmd("solid.extrude", distance="band_h", operation="new", body_name="Band", name="Band")
cmd("solid.chamfer", edges=[[0, -(HEAD_D / 2 + BAND_PROUD), BAND_Z + BAND_H],
                            [0, -(HEAD_D / 2 + BAND_PROUD), BAND_Z]],
    distance="0.6", name="Band edges")

cmd("solid.combine", target="Body", tools=["Head", "Foot_L", "Foot_R", "Band"],
    operation="join", name="Buffy solid")
cmd("body.rename", bodies=["Body"], name="Buffy")

# ------------------------------------------------------------------- hollowing
cmd("sketch.create", plane="XZ", offset="-13.9", name="Cavity")
cmd("sketch.draw.dimensioned",
    command="sketch.rectangle.rounded",
    params={"p0": [-CAV_W / 2, -(CAV_Z + CAV_H / 2)],
            "p1": [CAV_W / 2, -(CAV_Z - CAV_H / 2)], "radius": "cavity_r"},
    dimensions={"width": "cavity_w", "height": "cavity_h"})
cmd("sketch.finish")
cmd("solid.extrude", distance="33", operation="cut", name="Hollow head")

# glass pocket: the display face sits 1.1 mm behind the front face, in a
# shallow recess that clears the glass and the raised picture
cmd("sketch.create", plane="XZ", offset="-15.9", name="GlassPocket")
cmd("sketch.draw.dimensioned",
    command="sketch.rectangle.rounded",
    params={"p0": [-PKT_W / 2, -(PKT_Z + PKT_H / 2)],
            "p1": [PKT_W / 2, -(PKT_Z - PKT_H / 2)], "radius": "1"},
    dimensions={"width": "pocket_w", "height": "pocket_h"})
cmd("sketch.finish")
cmd("solid.extrude", distance="pocket_d", operation="cut", name="Glass pocket")

cmd("sketch.create", plane="XZ", offset="-17", name="Window")
cmd("sketch.draw.dimensioned",
    command="sketch.rectangle.two_point",
    params={"p0": [-WIN_W / 2, -(CAV_Z + WIN_H / 2)],
            "p1": [WIN_W / 2, -(CAV_Z - WIN_H / 2)]},
    dimensions={"width": "window_w", "height": "window_h"})
cmd("sketch.finish")
cmd("solid.extrude", distance="1.1", operation="cut", name="Screen window")

cmd("sketch.create", plane="XZ", offset="15", name="Rebate")
cmd("sketch.draw.dimensioned",
    command="sketch.rectangle.rounded",
    params={"p0": [-REB_W / 2, -(CAV_Z + REB_H / 2)],
            "p1": [REB_W / 2, -(CAV_Z - REB_H / 2)], "radius": "4"},
    dimensions={"width": "rebate_w", "height": "rebate_h"})
cmd("sketch.finish")
cmd("solid.extrude", distance="2", operation="cut", name="Cover rebate")

# ----------------------------------------------------------------------- arms
for sx, nm in ((-1, "left"), (1, "right")):
    cmd("solid.cylinder", diameter="arm_d", height="11",
        base=[sx * ARM_X, ARM_Y, ARM_Z], axis=[sx * 0.4, -0.917, 0],
        operation="join", name=f"Arm {nm}")
    cmd("solid.sphere", diameter="hand_d", center=[sx * HAND_X, HAND_Y, HAND_Z],
        operation="join", name=f"Hand {nm}")

# grip: bore for the bar plus an open slot above it
cmd("solid.cylinder", diameter="4.4", height="48", base=[-24, BAR_Y, BAR_Z],
    axis=[1, 0, 0], operation="cut", name="Bar bore")
cmd("solid.box", length="48", width="4.6", height="5",
    center=[0, BAR_Y, BAR_Z + 3.5], operation="cut", name="Bar slot")

# ---------------------------------------------------------------------- mouth
mouth = [(-7, 7.8), (-3.64, 5.2), (0, 7.2), (3.64, 5.2), (7, 7.8),
         (7, 6.6), (3.64, 4.0), (0, 6.0), (-3.64, 4.0), (-7, 6.6)]
cmd("sketch.create", plane="XZ", offset="-17", name="Mouth")
cmd("sketch.line", closed=True, points=[[x, -(HEAD_Z + z)] for x, z in mouth])
cmd("sketch.finish")
cmd("solid.extrude", distance="0.7", operation="cut", name="Mouth groove")

# --------------------------------------------------------------------- screen
c = math.cos(math.radians(SCREEN_TILT))
s = math.sin(math.radians(SCREEN_TILT))
cmd("file.insert_mesh", path="parts/Screen.stl", name="Screen")
cmd("solid.move", bodies=["Screen"],
    matrix=[[-1, 0, 0, 0.25],
            [0, -s, -c, SCREEN_Y],
            [0, -c, s, SCREEN_Z],
            [0, 0, 0, 1]],
    name="Place screen")

# ------------------------------------------------------------------- dumbbell
cmd("file.insert_mesh", path="parts/dumbbell.stl", name="Dumbbell")
cmd("solid.move", bodies=["dumbbell"], translate=[0, 3.1, BAR_Z - 37],
    name="Place dumbbell")

# ---------------------------------------------------------------------- cover
cmd("sketch.create", plane="XZ", offset="15", name="CoverPlate")
cmd("sketch.draw.dimensioned",
    command="sketch.rectangle.rounded",
    params={"p0": [-(REB_W / 2 - COVER_GAP), -(CAV_Z + 15.3)],
            "p1": [REB_W / 2 - COVER_GAP, -(CAV_Z - 15.3)], "radius": "3.8"},
    dimensions={"width": "rebate_w - 2*cover_gap", "height": "rebate_h - 2*cover_gap"})
cmd("sketch.finish")
cmd("solid.extrude", distance="2", operation="new", body_name="Cover", name="Cover base")

cmd("sketch.create", plane="XZ", offset="16", name="CoverTop")
cmd("sketch.draw.dimensioned",
    command="sketch.rectangle.rounded",
    params={"p0": [-14, -(CAV_Z + 13.8)], "p1": [14, -(CAV_Z - 13.8)],
            "radius": "3.4"},
    dimensions={"width": "rebate_w - 2*cover_gap - 3.1",
                "height": "rebate_h - 2*cover_gap - 3.1"})
cmd("sketch.finish")
cmd("solid.extrude", distance="1", operation="join", name="Cover step")

cmd("sketch.create", plane="XZ", offset="13", name="CoverSpigot")
cmd("sketch.draw.dimensioned",
    command="sketch.rectangle.rounded",
    params={"p0": [-14.55, -(CAV_Z + 14.3)], "p1": [14.55, -(CAV_Z - 14.3)],
            "radius": "3"},
    dimensions={"width": "cavity_w - 2*cover_gap", "height": "cavity_h - 2*cover_gap"})
cmd("sketch.finish")
cmd("solid.extrude", distance="2", operation="join", name="Cover spigot")

# recessed panel: cut from the back face (y 17) inwards to y 16.5
cmd("sketch.create", plane="XZ", offset="16.5", name="CoverPanel")
cmd("sketch.draw.dimensioned",
    command="sketch.rectangle.rounded",
    params={"p0": [-PANEL_W / 2, -(CAV_Z + 9)],
            "p1": [PANEL_W / 2, -(CAV_Z - 9)], "radius": "3"},
    dimensions={"width": f"{PANEL_W}", "height": f"{PANEL_H}"})
cmd("sketch.finish")
cmd("solid.extrude", distance="panel_d", operation="cut", name="Cover panel")

cmd("sketch.create", plane="XZ", offset="12.5", name="CableSlot")
cmd("sketch.draw.dimensioned",
    command="sketch.rectangle.rounded",
    params={"p0": [-CABLE_W / 2, -(CABLE_Z + CABLE_H / 2)],
            "p1": [CABLE_W / 2, -(CABLE_Z - CABLE_H / 2)], "radius": f"{CABLE_R}"},
    dimensions={"width": "cable_w", "height": "cable_h"})
cmd("sketch.finish")
cmd("solid.extrude", distance="6", operation="cut", name="Cable slot")

# --------------------------------------------------------------------- colour
cmd("appearance.assign", bodies=["Buffy"], color="#B7E7BC")
cmd("appearance.assign", bodies=["Cover"], color="#9CCFA4")
cmd("appearance.assign", bodies=["Screen"], color="#2B3A55")
cmd("appearance.assign", bodies=["dumbbell"], color="#7C8A93")

json.dump({"commands": C}, open("Buffy.json", "w"), indent=2)
print("wrote Buffy.json with", len(C), "commands")
