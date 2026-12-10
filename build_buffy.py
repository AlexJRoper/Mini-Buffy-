import json

cmds = []
add = lambda c, p: cmds.append({"command": c, "params": p})

# ---------------------------------------------------------------------------
# Proportions measured from the two references (H = 87 mm):
#   width / height        0.70   (ref 1: 0.71, ref 2: 0.69)
#   head share of height  0.56   (ref 2: 0.55)
#   band bottom           10 %   from the top, 8.8 mm thick (ref 2: 11 %)
#   eye centre            65 %   from the bottom (ref 1: 72 %, ref 2: 65 %)
#   mouth centre          52 %   from the bottom (ref 2: 53 %)
#   hand diameter         15 %   of height (ref 1: 16 %, ref 2: 16 %)
#   foot width            18 %   of height (ref 2: 19 %)
# ---------------------------------------------------------------------------
P = [
    ("head_w", "61 mm", "head width"),
    ("head_d", "47 mm", "head depth"),
    ("head_h", "49 mm", "head height"),
    ("head_z", "38 mm", "head bottom, from the feet"),
    ("head_corner", "14 mm", "head corner radius"),
    ("head_top_fillet", "8 mm", "round on the top of the head"),
    ("head_bottom_fillet", "1 mm", "round under the head"),
    ("band_w", "61.8 mm", "band width"),
    ("band_d", "47.8 mm", "band depth"),
    ("band_h", "8.8 mm", "band height"),
    ("band_z", "69.4 mm", "band bottom"),
    ("band_corner", "14.4 mm", "band corner radius"),
    ("torso_w", "60 mm", "torso width"),
    ("torso_d", "46 mm", "torso depth"),
    ("torso_h", "26 mm", "torso height"),
    ("torso_z", "13 mm", "torso bottom"),
    ("torso_corner", "12 mm", "torso corner radius"),
    ("arm_r", "5 mm", "arm radius"),
    ("arm_len", "12 mm", "arm length"),
    ("arm_x", "24 mm", "arm centre, X"),
    ("arm_y", "-19 mm", "arm centre, Y"),
    ("arm_z", "34 mm", "arm centre, Z"),
    ("arm_angle", "48 deg", "arm angle from X"),
    ("hand_r", "6.5 mm", "hand radius"),
    ("hand_x", "29 mm", "hand centre, X"),
    ("hand_y", "-22 mm", "hand centre, Y"),
    ("leg_r", "5.5 mm", "leg radius"),
    ("leg_h", "9 mm", "leg height"),
    ("leg_z", "6 mm", "leg bottom"),
    ("leg_x", "10.5 mm", "leg centre, X"),
    ("foot_rx", "8 mm", "foot radius, X"),
    ("foot_ry", "11 mm", "foot radius, Y"),
    ("foot_rz", "7.5 mm", "foot radius, Z"),
    ("foot_x", "12 mm", "foot centre, X"),
    ("foot_y", "-1.5 mm", "foot centre, Y"),
    ("foot_z", "6.5 mm", "foot centre, Z"),
    ("foot_angle", "10 deg", "foot splay"),
    ("face_y", "-head_d/2", "front of the face"),
    ("head_back", "head_d/2", "back of the head"),
    ("front_wall", "4.2 mm", "face wall in front of the screen glass"),
    ("window_w", "24 mm", "screen window width"),
    ("window_h", "13.5 mm", "screen window height"),
    ("glass_w", "26.9 mm", "glass recess width"),
    ("glass_h", "23.6 mm", "glass recess height"),
    ("pocket_w", "28.2 mm", "screen board pocket width"),
    ("pocket_h", "29 mm", "screen board pocket height"),
    ("rebate_w", "29.6 mm", "cover rebate width"),
    ("rebate_h", "29.8 mm", "cover rebate height"),
    ("rebate_d", "3.8 mm", "cover rebate depth"),
    ("pcb_zc", "band_z - 0.4 mm - pocket_h/2", "middle of the screen board"),
    ("cover_zc", "pcb_zc - 0.1 mm", "middle of the cover and its rebate"),
    ("glass_zc", "pcb_zc + 2 mm", "middle of the glass and the window"),
    ("mouth_zc", "glass_zc - 11.5 mm", "middle of the mouth"),
    ("mouth_dia", "1.8 mm", "width of the mouth groove"),
    ("grip_dia", "4.03 mm", "barbell bar bore"),
    ("cover_w", "29.4 mm", "back cover width"),
    ("cover_t", "3.6 mm", "back cover thickness"),
    ("cover_h", "29.6 mm", "back cover height"),
    ("slot_w", "12 mm", "wire slot width"),
    ("slot_d", "6 mm", "wire slot depth"),
    ("slot_h", "8 mm", "wire slot height"),
    ("pull_hole", "3 mm", "pull hole diameter"),
    ("bar_y", "-26 mm", "barbell axis, Y"),
    ("bar_z", "arm_z", "barbell axis, Z"),
    ("bar_r", "2 mm", "bar radius"),
    ("bar_len", "93 mm", "bar length"),
    ("hub_r", "4.5 mm", "hub radius"),
    ("hub_h", "4.5 mm", "hub length"),
    ("hub_x", "38 mm", "hub centre, X"),
    ("plate_r", "8 mm", "plate radius"),
    ("plate_h", "5 mm", "plate length"),
    ("plate_x", "42.5 mm", "plate centre, X"),
    ("cap_r", "5 mm", "end cap radius"),
    ("cap_h", "2.5 mm", "end cap length"),
    ("cap_x", "46.5 mm", "end cap centre, X"),
]
for n, e, c in P:
    p = {"name": n, "expression": e, "comment": c}
    if n in ("arm_angle", "foot_angle"):
        p["unit"] = "deg"
    add("parameters.add", p)

# ---- head ----
add("sketch.create", {"plane": "XY", "offset": "head_z", "name": "HeadSketch"})
add("sketch.rectangle.rounded", {"p0": ["-head_w/2", "-head_d/2"],
                                 "p1": ["head_w/2", "head_d/2"],
                                 "radius": "head_corner"})
add("sketch.finish", {})
add("solid.extrude", {"sketch": "HeadSketch", "distance": "head_h",
                      "operation": "new", "name": "Head", "body_name": "Head"})
add("solid.fillet", {"body": "Head", "edges": [[0, 23.5, 87]],
                     "radius": "head_top_fillet", "name": "HeadTopRound"})
add("solid.fillet", {"body": "Head", "edges": [[0, 23.5, 38]],
                     "radius": "head_bottom_fillet", "name": "HeadBottomRound"})

# ---- band ----
add("sketch.create", {"plane": "XY", "offset": "band_z", "name": "BandSketch"})
add("sketch.rectangle.rounded", {"p0": ["-band_w/2", "-band_d/2"],
                                 "p1": ["band_w/2", "band_d/2"],
                                 "radius": "band_corner"})
add("sketch.finish", {})
add("solid.extrude", {"sketch": "BandSketch", "distance": "band_h",
                      "operation": "new", "name": "Band", "body_name": "Band"})

# ---- torso ----
add("sketch.create", {"plane": "XY", "offset": "torso_z", "name": "TorsoSketch"})
add("sketch.rectangle.rounded", {"p0": ["-torso_w/2", "-torso_d/2"],
                                 "p1": ["torso_w/2", "torso_d/2"],
                                 "radius": "torso_corner"})
add("sketch.finish", {})
add("solid.extrude", {"sketch": "TorsoSketch", "distance": "torso_h",
                      "operation": "new", "name": "Torso", "body_name": "Torso"})
add("solid.fillet", {"body": "Torso", "edges": [[0, 23, 39]],
                     "radius": "1.5 mm", "name": "TorsoTopRound"})
add("solid.fillet", {"body": "Torso", "edges": [[0, 23, 13]],
                     "radius": "8 mm", "name": "TorsoBottomRound"})

# ---- arms ----
for side, base_x, base_y, axis_y in (
        ("L", "-(arm_x + arm_len/2*cos(arm_angle))",
         "arm_y - arm_len/2*sin(arm_angle)", "sin(arm_angle)"),
        ("R", "arm_x - arm_len/2*cos(arm_angle)",
         "arm_y + arm_len/2*sin(arm_angle)", "-sin(arm_angle)")):
    add("solid.cylinder", {"radius": "arm_r", "height": "arm_len",
                           "base": [base_x, base_y, "arm_z"],
                           "axis": ["cos(arm_angle)", axis_y, 0],
                           "operation": "new", "name": "Arm" + side,
                           "body_name": "Arm" + side})

# ---- hands ----
for side, sx in (("L", "-"), ("R", "")):
    add("solid.sphere", {"radius": "hand_r",
                         "center": [f"{sx}hand_x", "hand_y", "arm_z"],
                         "operation": "new", "name": "Hand" + side,
                         "body_name": "Hand" + side})

# ---- legs ----
for side, sx in (("L", "-"), ("R", "")):
    add("solid.cylinder", {"radius": "leg_r", "height": "leg_h",
                           "base": [f"{sx}leg_x", 0, "leg_z"],
                           "axis": "Z", "operation": "new", "name": "Leg" + side,
                           "body_name": "Leg" + side})

# ---- feet ----
_pd = {n: v for n, v, _ in P}
fxc_l = -float(_pd["foot_x"].split()[0])
fyc = float(_pd["foot_y"].split()[0])
fzc = float(_pd["foot_z"].split()[0])
for side, sx, ang, fxc in (("L", "-", "-foot_angle", fxc_l),
                           ("R", "", "foot_angle", -fxc_l)):
    cx = f"{sx}foot_x"
    add("solid.sphere", {"radius": "1 mm",
                         "center": [cx, "foot_y", "foot_z"],
                         "operation": "new", "name": "Foot" + side,
                         "body_name": "Foot" + side})
    add("solid.scale", {"bodies": ["Foot" + side],
                        "factors": ["foot_rx / 1 mm", "foot_ry / 1 mm",
                                    "foot_rz / 1 mm"],
                        "origin": [fxc, fyc, fzc]})
    add("solid.move", {"bodies": ["Foot" + side], "angle": ang,
                       "axis": [0, 0, 1], "origin": [fxc, fyc, fzc]})

add("solid.box", {"length": "200 mm", "width": "200 mm", "height": "40 mm",
                  "center": [0, 0, "-20 mm"], "operation": "cut",
                  "targets": ["FootL", "FootR"], "name": "SoleFlat"})

# ---- one body ----
add("solid.combine", {"target": "Head",
                      "tools": ["Torso", "Band", "ArmL", "ArmR", "HandL", "HandR",
                                "LegL", "LegR", "FootL", "FootR"],
                      "operation": "join", "touching": "one_body",
                      "name": "BuffyBody"})
add("body.rename", {"bodies": ["Head"], "name": "BuffyBody"})

# ---- screen: front cuts (normal +Y, sketch y = -z) ----
win = {"origin": [0, "face_y - 1.5 mm", 0], "x_dir": [1, 0, 0], "y_dir": [0, 0, -1]}
add("sketch.create", {"plane": win, "name": "WindowSketch"})
add("sketch.rectangle.two_point",
    {"p0": ["-window_w/2", "-(glass_zc + window_h/2)"],
     "p1": ["window_w/2", "-(glass_zc - window_h/2)"]})
add("sketch.finish", {})
add("solid.extrude", {"sketch": "WindowSketch", "distance": "3.9 mm",
                      "operation": "cut", "name": "Window"})

glass = {"origin": [0, "face_y + 2.25 mm", 0], "x_dir": [1, 0, 0], "y_dir": [0, 0, -1]}
add("sketch.create", {"plane": glass, "name": "GlassSketch"})
add("sketch.rectangle.two_point",
    {"p0": ["-glass_w/2", "-(glass_zc + glass_h/2)"],
     "p1": ["glass_w/2", "-(glass_zc - glass_h/2)"]})
add("sketch.finish", {})
add("solid.extrude", {"sketch": "GlassSketch", "distance": "2.1 mm",
                      "operation": "cut", "name": "GlassRecess"})

# ---- screen: back cuts (normal -Y, sketch y = +z) ----
back = {"origin": [0, "head_back", 0], "x_dir": [1, 0, 0], "y_dir": [0, 0, 1]}
add("sketch.create", {"plane": back, "name": "PocketSketch"})
add("sketch.rectangle.two_point",
    {"p0": ["-pocket_w/2", "pcb_zc - pocket_h/2"],
     "p1": ["pocket_w/2", "pcb_zc + pocket_h/2"]})
add("sketch.finish", {})
add("solid.extrude", {"sketch": "PocketSketch",
                      "distance": "head_back - (face_y + front_wall)",
                      "operation": "cut", "name": "ScreenPocket"})

add("sketch.create", {"plane": back, "name": "RebateSketch"})
add("sketch.rectangle.two_point",
    {"p0": ["-rebate_w/2", "cover_zc - rebate_h/2"],
     "p1": ["rebate_w/2", "cover_zc + rebate_h/2"]})
add("sketch.finish", {})
add("solid.extrude", {"sketch": "RebateSketch", "distance": "rebate_d",
                      "operation": "cut", "name": "CoverRebate"})

# ---- mouth: the "w" smile, moved to the new face height ----
k_old = 87.0 / 95.0
mouth_pre = [
    (-5.00, 54.70), (-4.50, 54.59), (-4.00, 54.32), (-3.50, 53.98), (-3.00, 53.71),
    (-2.50, 53.60), (-2.00, 53.71), (-1.50, 53.98), (-1.00, 54.32), (-0.50, 54.59),
    (0.00, 54.70), (0.50, 54.59), (1.00, 54.32), (1.50, 53.98), (2.00, 53.71),
    (2.50, 53.60), (3.00, 53.71), (3.50, 53.98), (4.00, 54.32), (4.50, 54.59),
    (5.00, 54.70), (5.30, 54.77), (5.55, 54.96), (5.68, 55.24), (5.68, 55.56),
    (5.55, 55.84), (5.30, 56.03), (5.00, 56.10), (4.50, 55.99), (4.00, 55.72),
    (3.50, 55.38), (3.00, 55.11), (2.50, 55.00), (2.00, 55.11), (1.50, 55.38),
    (1.00, 55.72), (0.50, 55.99), (0.00, 56.10), (-0.50, 55.99), (-1.00, 55.72),
    (-1.50, 55.38), (-2.00, 55.11), (-2.50, 55.00), (-3.00, 55.11), (-3.50, 55.38),
    (-4.00, 55.72), (-4.50, 55.99), (-5.00, 56.10), (-5.30, 56.03), (-5.55, 55.84),
    (-5.68, 55.56), (-5.68, 55.24), (-5.55, 54.96), (-5.30, 54.77),
]
# old mouth centre was z 50.7; the new one is 43.5, and it is 8 % wider
mouth_line = [[round(x * k_old * 1.08, 4),
               f"-(mouth_zc {round((z + 0.7) * k_old - 50.7, 4):+.4f} mm)"]
              for x, z in mouth_pre[:21]]
mouth_plane = {"origin": [0, "face_y + 0.3 mm", 0], "x_dir": [1, 0, 0],
               "y_dir": [0, 0, -1]}
add("sketch.create", {"plane": mouth_plane, "name": "MouthSketch"})
add("sketch.line", {"points": mouth_line})
add("sketch.constraint.fix", {"entities": [f"l{i}" for i in range(1, len(mouth_line))]})
add("sketch.finish", {})
add("solid.pipe", {"path_sketch": "MouthSketch",
                   "path": [f"l{i}" for i in range(1, len(mouth_line))],
                   "diameter": "mouth_dia", "operation": "cut", "name": "Mouth"})
add("sketch.options", {"sketch": "MouthSketch", "show_profile": False})

# ---- barbell grip in each hand ----
for side, sx in (("L", "-"), ("R", "")):
    add("solid.cylinder", {"diameter": "grip_dia", "height": "16 mm",
                           "base": [f"{sx}hand_x - 8 mm", "bar_y", "bar_z"],
                           "axis": "X", "operation": "cut", "name": "Grip" + side})
    add("solid.box", {"length": "13.5 mm", "width": "5 mm", "height": "10 mm",
                      "center": [f"{sx}hand_x", "bar_y", "bar_z + 4.5 mm"],
                      "operation": "cut", "name": "GripSlot" + side})

# ---- back cover ----
add("solid.box", {"length": "cover_w", "width": "cover_t", "height": "cover_h",
                  "center": [0, "head_back - 3.7 mm + cover_t/2", "cover_zc"],
                  "operation": "new", "name": "CoverBody", "body_name": "Cover"})
add("solid.box", {"length": "slot_w", "width": "slot_d", "height": "slot_h",
                  "center": [0, "head_back - 3.7 mm + cover_t/2",
                             "cover_zc - cover_h/2 + slot_h/2"],
                  "operation": "cut", "targets": ["Cover"], "name": "WireSlot"})
add("solid.cylinder", {"diameter": "pull_hole", "height": "8 mm", "axis": "Y",
                       "base": [0, "head_back - 3.7 mm - 2 mm",
                                "cover_zc + cover_h/2 - 2.8 mm"],
                       "operation": "cut", "targets": ["Cover"],
                       "name": "PullHole"})

# ---- dumbbell ----
add("solid.cylinder", {"radius": "bar_r", "height": "bar_len", "axis": "X",
                       "base": ["-bar_len/2", "bar_y", "bar_z"],
                       "operation": "new", "name": "Bar", "body_name": "Dumbbell"})
for nm, r, h, x in (("HubL", "hub_r", "hub_h", "-hub_x - hub_h/2"),
                    ("HubR", "hub_r", "hub_h", "hub_x - hub_h/2"),
                    ("PlateL", "plate_r", "plate_h", "-plate_x - plate_h/2"),
                    ("PlateR", "plate_r", "plate_h", "plate_x - plate_h/2"),
                    ("CapL", "cap_r", "cap_h", "-cap_x - cap_h/2"),
                    ("CapR", "cap_r", "cap_h", "cap_x - cap_h/2")):
    add("solid.cylinder", {"radius": r, "height": h, "axis": "X",
                           "base": [x, "bar_y", "bar_z"],
                           "operation": "join", "targets": ["Dumbbell"],
                           "name": nm})

json.dump({"commands": cmds}, open("/tmp/buffy_v2.json", "w"), indent=1)
print(len(cmds), "steps")
