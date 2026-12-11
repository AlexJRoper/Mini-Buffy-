#!/usr/bin/env python3
"""Engineering drawing of Mini Buffy with the OLED screen and dumbbell.

A3 sheet at 1:1 in millimetres. The numbers mirror the named parameters in
Buffy.json.
"""
import math, os

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
os.chdir(ROOT)

# ---------------------------------------------------------------- model facts
HEAD_W, HEAD_D, HEAD_H, HEAD_Z = 44.0, 34.0, 44.0, 30.0
HEAD_R, HEAD_TOP_R = 9.0, 6.0
BODY_W, BODY_D, BODY_Z, BODY_H, BODY_R = 33.0, 20.0, 8.0, 22.0, 9.0
FOOT_W, FOOT_D, FOOT_H, FOOT_X, FOOT_R = 14.0, 18.0, 8.0, 9.0, 4.0
FOOT_BOT_R = 0.8
BAND_Z, BAND_H, BAND_PROUD = 62.0, 5.5, 0.8
WIN_W, WIN_H, WIN_Z = 24.0, 13.5, 50.1
ARM_D, ARM_X, ARM_Y, ARM_Z = 4.5, 14.5, -4.0, 24.0
HAND_D, HAND_X, HAND_Y, HAND_Z = 10.0, 18.0, -16.0, 24.0
DB_L, DB_W, DB_BAR, DB_Y, DB_Z = 77.0, 16.0, 4.0, -16.4, 24.0
COVER_W, COVER_H, COVER_Z0 = 31.1, 30.6, 34.8
CABLE_Z = 50.1
PANEL_W, PANEL_H, PANEL_D, PANEL_Z = 20.0, 18.0, 0.5, 50.1
CABLE_W, CABLE_H, CABLE_R = 10.0, 5.0, 1.0
MOUTH = [(-7, 37.8), (-3.64, 35.2), (0, 37.2), (3.64, 35.2), (7, 37.8),
         (7, 36.6), (3.64, 34.0), (0, 36.0), (-3.64, 34.0), (-7, 36.6)]
TOTAL_H = 74.0
TOTAL_D = HEAD_D + 2 * BAND_PROUD

INK = "#111111"
GREY = "#8a8a8a"
FILL_TOP = "#e3f0e6"
FILL_SIDE = "#b0d0b6"
out = []


def add(s):
    out.append(s)


def line(x1, y1, x2, y2, w=0.25, color=INK, dash=None, cap="butt"):
    d = f' stroke-dasharray="{dash}"' if dash else ""
    add(f'<line x1="{x1:.3f}" y1="{y1:.3f}" x2="{x2:.3f}" y2="{y2:.3f}" '
        f'stroke="{color}" stroke-width="{w}" stroke-linecap="{cap}"{d}/>')


def rect(x, y, w, h, r=0, fill="none", stroke=INK, sw=0.35, dash=None):
    d = f' stroke-dasharray="{dash}"' if dash else ""
    add(f'<rect x="{x:.3f}" y="{y:.3f}" width="{w:.3f}" height="{h:.3f}" rx="{r:.3f}" '
        f'fill="{fill}" stroke="{stroke}" stroke-width="{sw}"{d}/>')


def circle(cx, cy, r, fill="none", stroke=INK, sw=0.35, dash=None):
    d = f' stroke-dasharray="{dash}"' if dash else ""
    add(f'<circle cx="{cx:.3f}" cy="{cy:.3f}" r="{r:.3f}" fill="{fill}" '
        f'stroke="{stroke}" stroke-width="{sw}"{d}/>')


def poly(points, fill="none", stroke=INK, sw=0.35, closed=True, dash=None):
    d = f' stroke-dasharray="{dash}"' if dash else ""
    p = " ".join(f"{x:.3f},{y:.3f}" for x, y in points)
    tag = "polygon" if closed else "polyline"
    add(f'<{tag} points="{p}" fill="{fill}" stroke="{stroke}" stroke-width="{sw}"{d}/>')


def text(x, y, s, size=3.0, anchor="middle", weight="normal", color=INK, rot=None):
    t = f' transform="rotate({rot} {x:.3f} {y:.3f})"' if rot is not None else ""
    add(f'<text x="{x:.3f}" y="{y:.3f}" font-family="Helvetica, Arial, sans-serif" '
        f'font-size="{size}" font-weight="{weight}" fill="{color}" '
        f'text-anchor="{anchor}"{t}>{s}</text>')


def arrow(x, y, ang, size=1.4):
    a1, a2 = ang + math.radians(155), ang - math.radians(155)
    poly([(x, y), (x + size * math.cos(a1), y + size * math.sin(a1)),
          (x + size * math.cos(a2), y + size * math.sin(a2))], fill=INK, stroke=INK, sw=0.1)


def dim_h(x1, x2, y, label, size=2.8, above=True):
    line(x1, y, x2, y, 0.2)
    arrow(x1, y, 0.0)
    arrow(x2, y, math.pi)
    text((x1 + x2) / 2, y - 1.1 if above else y + 3.2, label, size)


def dim_v(y1, y2, x, label, size=2.8, left=True):
    line(x, y1, x, y2, 0.2)
    arrow(x, y1, -math.pi / 2)
    arrow(x, y2, math.pi / 2)
    if left:
        text(x - 1.1, (y1 + y2) / 2 + 0.9, label, size, anchor="end")
    else:
        text(x + 1.1, (y1 + y2) / 2 + 0.9, label, size, anchor="start")


def dim_aligned(p1, p2, off, label, size=2.8):
    dx, dy = p2[0] - p1[0], p2[1] - p1[1]
    L = math.hypot(dx, dy)
    nx, ny = -dy / L, dx / L
    a = (p1[0] + nx * off, p1[1] + ny * off)
    b = (p2[0] + nx * off, p2[1] + ny * off)
    line(a[0], a[1], b[0], b[1], 0.2)
    ang = math.atan2(dy, dx)
    arrow(a[0], a[1], ang)
    arrow(b[0], b[1], ang + math.pi)
    mx, my = (a[0] + b[0]) / 2, (a[1] + b[1]) / 2
    rot = math.degrees(ang)
    if rot > 90 or rot < -90:
        rot += 180
    text(mx + nx * 1.4, my + ny * 1.4 + 0.9, label, size, rot=rot)


def ext(x1, y1, x2, y2):
    line(x1, y1, x2, y2, 0.16, GREY)


def foot_front(x0, w, top_y, bot_y, fill="#ffffff"):
    """Foot outline from the front: flat top, bottom edge with FOOT_BOT_R."""
    r = FOOT_BOT_R
    add(f'<path d="M {x0:.3f} {top_y:.3f} L {x0:.3f} {bot_y - r:.3f} '
        f'Q {x0:.3f} {bot_y:.3f} {x0 + r:.3f} {bot_y:.3f} '
        f'L {x0 + w - r:.3f} {bot_y:.3f} '
        f'Q {x0 + w:.3f} {bot_y:.3f} {x0 + w:.3f} {bot_y - r:.3f} '
        f'L {x0 + w:.3f} {top_y:.3f} Z" fill="{fill}" stroke="{INK}" '
        f'stroke-width="0.35"/>')


def leader(tx, ty, px, py, label, size=2.5, anchor="start"):
    line(tx, ty, px, py, 0.18)
    circle(px, py, 0.4, fill=INK, stroke=INK, sw=0.1)
    dx = 1.4 if anchor == "start" else -1.4
    text(tx + dx, ty + 0.9, label, size, anchor=anchor)


COS30, SIN30 = math.cos(math.radians(30)), math.sin(math.radians(30))


def iso(x, y, z, ox, oy, s=1.0):
    return (ox + (x + y) * COS30 * s, oy + (x - y) * SIN30 * s - z * s)


def rounded_outline(w, d, r, n=8):
    hw, hd = w / 2, d / 2
    pts = []
    for cx, cy, a0 in [(hw - r, hd - r, 0), (-hw + r, hd - r, 90),
                       (-hw + r, -hd + r, 180), (hw - r, -hd + r, 270)]:
        for i in range(n + 1):
            a = math.radians(a0 + 90 * i / n)
            pts.append((cx + r * math.cos(a), cy + r * math.sin(a)))
    return pts


def hull(points):
    pts = sorted(set(points))
    if len(pts) < 3:
        return pts

    def cross(o, a, b):
        return (a[0] - o[0]) * (b[1] - o[1]) - (a[1] - o[1]) * (b[0] - o[0])

    lower = []
    for p in pts:
        while len(lower) >= 2 and cross(lower[-2], lower[-1], p) <= 0:
            lower.pop()
        lower.append(p)
    upper = []
    for p in reversed(pts):
        while len(upper) >= 2 and cross(upper[-2], upper[-1], p) <= 0:
            upper.pop()
        upper.append(p)
    return lower[:-1] + upper[:-1]


def iso_block(w, d, z0, z1, r, ox, oy, s=1.0, top=True):
    outline = rounded_outline(w, d, r)
    bot = [iso(x, y, z0, ox, oy, s) for x, y in outline]
    top_pts = [iso(x, y, z1, ox, oy, s) for x, y in outline]
    poly(hull(top_pts + bot), fill=FILL_SIDE, stroke=INK, sw=0.35)
    if top:
        poly(top_pts, fill=FILL_TOP, stroke=INK, sw=0.35)


# --------------------------------------------------------------------- sheet
W, H = 420, 297
add(f'<svg xmlns="http://www.w3.org/2000/svg" width="{W}mm" height="{H}mm" '
    f'viewBox="0 0 {W} {H}">')
add(f'<rect x="0" y="0" width="{W}" height="{H}" fill="#ffffff"/>')
rect(10, 10, W - 20, H - 20, 0, "none", INK, 0.5)
rect(12, 12, W - 24, H - 24, 0, "none", INK, 0.2)

# ------------------------------------------------------------------ front view
FX, FZ = 70.0, 235.0


def fx(x):
    return FX + x


def fz(z):
    return FZ - z


for sx in (-1, 1):
    foot_front(fx(sx * FOOT_X - FOOT_W / 2), FOOT_W, fz(FOOT_H), fz(0))
rect(fx(-BODY_W / 2), fz(BODY_Z + BODY_H), BODY_W, BODY_H, BODY_R, "#ffffff")
rect(fx(-HEAD_W / 2), fz(HEAD_Z + HEAD_H), HEAD_W, HEAD_H, HEAD_R, "#ffffff")
rect(fx(-HEAD_W / 2 - BAND_PROUD), fz(BAND_Z + BAND_H),
     HEAD_W + 2 * BAND_PROUD, BAND_H, HEAD_R + BAND_PROUD, "#ffffff")
rect(fx(-WIN_W / 2), fz(WIN_Z + WIN_H / 2), WIN_W, WIN_H, 0.5, "#ffffff")
rect(fx(-21.7 / 2), fz(WIN_Z + 10.9 / 2), 21.7, 10.9, 0.4, "#e8e8e8")
poly([(fx(x), fz(z)) for x, z in MOUTH], "none", INK, 0.45, closed=False)

for sx in (-1, 1):
    line(fx(sx * ARM_X), fz(ARM_Z), fx(sx * HAND_X), fz(HAND_Z), ARM_D, FILL_SIDE, cap="round")
line(fx(-38.5), fz(DB_Z), fx(38.5), fz(DB_Z), DB_BAR, "#9aa7ad")
for sx in (-1, 1):
    rect(fx(sx * 27.5) - (4.5 if sx < 0 else 0), fz(DB_Z + 4.5), 4.5, 9, 0.4, "#9aa7ad")
    rect(fx(sx * 31) - (5 if sx < 0 else 0), fz(DB_Z + DB_W / 2), 5, DB_W, 1.2, "#9aa7ad")
    rect(fx(sx * 36) - (2.5 if sx < 0 else 0), fz(DB_Z + 5), 2.5, 10, 0.8, "#9aa7ad")
for sx in (-1, 1):
    circle(fx(sx * HAND_X), fz(HAND_Z), HAND_D / 2, "#ffffff")

line(fx(0), fz(TOTAL_H) - 5, fx(0), fz(0) + 5, 0.16, GREY, "5 1.2 1 1.2")

ext(fx(-HEAD_W / 2), fz(TOTAL_H), fx(-HEAD_W / 2) - 18, fz(TOTAL_H))
ext(fx(-HEAD_W / 2), fz(0), fx(-HEAD_W / 2) - 18, fz(0))
dim_v(fz(TOTAL_H), fz(0), fx(-HEAD_W / 2) - 16, f"{TOTAL_H:g}")

ext(fx(-BODY_W / 2), fz(BODY_Z), fx(-BODY_W / 2), fz(0) + 9)
ext(fx(BODY_W / 2), fz(BODY_Z), fx(BODY_W / 2), fz(0) + 9)
dim_h(fx(-BODY_W / 2), fx(BODY_W / 2), fz(0) + 7, f"{BODY_W:g}", above=False)

ext(fx(HEAD_W / 2), fz(BAND_Z), fx(HEAD_W / 2) + 10, fz(BAND_Z))
ext(fx(HEAD_W / 2), fz(BAND_Z + BAND_H), fx(HEAD_W / 2) + 10, fz(BAND_Z + BAND_H))
dim_v(fz(BAND_Z + BAND_H), fz(BAND_Z), fx(HEAD_W / 2) + 8, f"{BAND_H:g}", left=False)

ext(fx(FOOT_X + FOOT_W / 2), fz(FOOT_H), fx(FOOT_X + FOOT_W / 2) + 12, fz(FOOT_H))
ext(fx(FOOT_X + FOOT_W / 2), fz(0), fx(FOOT_X + FOOT_W / 2) + 12, fz(0))
dim_v(fz(FOOT_H), fz(0), fx(FOOT_X + FOOT_W / 2) + 10, f"{FOOT_H:g}", left=False)

ext(fx(-WIN_W / 2), fz(WIN_Z + WIN_H / 2), fx(-WIN_W / 2) - 7, fz(WIN_Z + WIN_H / 2))
ext(fx(-WIN_W / 2), fz(WIN_Z - WIN_H / 2), fx(-WIN_W / 2) - 7, fz(WIN_Z - WIN_H / 2))
dim_v(fz(WIN_Z + WIN_H / 2), fz(WIN_Z - WIN_H / 2), fx(-WIN_W / 2) - 5, f"{WIN_H:g}")

ext(fx(-WIN_W / 2), fz(WIN_Z + WIN_H / 2), fx(-WIN_W / 2), fz(WIN_Z + WIN_H / 2) + 7)
ext(fx(WIN_W / 2), fz(WIN_Z + WIN_H / 2), fx(WIN_W / 2), fz(WIN_Z + WIN_H / 2) + 7)
dim_h(fx(-WIN_W / 2), fx(WIN_W / 2), fz(WIN_Z + WIN_H / 2) + 5, f"{WIN_W:g}")

leader(fx(HEAD_W / 2) + 5, fz(WIN_Z + 5), fx(WIN_W / 2) - 2, fz(WIN_Z + 3),
       "SCREEN 27.5 x 28, FLAT")
leader(fx(38.5), fz(DB_Z + 5), fx(34), fz(DB_Z + 4), f"&#216;{DB_W:g} WEIGHT")

text(fx(-HEAD_W / 2), fz(0) + 14, "FRONT VIEW", 3.4, anchor="start", weight="bold")

# ------------------------------------------------------------------- left view
LX, LZ = 185.0, 235.0


def lx(y):
    return LX + y


def lz(z):
    return LZ - z


foot_front(lx(-FOOT_D / 2), FOOT_D, lz(FOOT_H), lz(0))
rect(lx(-BODY_D / 2), lz(BODY_Z + BODY_H), BODY_D, BODY_H, BODY_R, "#ffffff")
rect(lx(-HEAD_D / 2), lz(HEAD_Z + HEAD_H), HEAD_D, HEAD_H, HEAD_R, "#ffffff")
rect(lx(-HEAD_D / 2 - BAND_PROUD), lz(BAND_Z + BAND_H),
     HEAD_D + 2 * BAND_PROUD, BAND_H, HEAD_R + BAND_PROUD, "#ffffff")
rect(lx(15), lz(COVER_Z0 + COVER_H), 2, COVER_H, 1, "#ffffff")
line(lx(ARM_Y), lz(ARM_Z), lx(HAND_Y), lz(HAND_Z), ARM_D, FILL_SIDE, cap="round")
circle(lx(DB_Y), lz(DB_Z), DB_W / 2, "#9aa7ad")
circle(lx(HAND_Y), lz(HAND_Z), HAND_D / 2, "#ffffff")

line(lx(0), lz(TOTAL_H) - 5, lx(0), lz(0) + 5, 0.16, GREY, "5 1.2 1 1.2")

ext(lx(-HEAD_D / 2), lz(TOTAL_H), lx(-HEAD_D / 2), lz(TOTAL_H) - 8)
ext(lx(HEAD_D / 2), lz(TOTAL_H), lx(HEAD_D / 2), lz(TOTAL_H) - 8)
dim_h(lx(-HEAD_D / 2), lx(HEAD_D / 2), lz(TOTAL_H) - 6, f"{HEAD_D:g}")

ext(lx(-HEAD_D / 2 - BAND_PROUD), lz(BAND_Z), lx(-HEAD_D / 2 - BAND_PROUD), lz(0) + 9)
ext(lx(HEAD_D / 2 + BAND_PROUD), lz(BAND_Z), lx(HEAD_D / 2 + BAND_PROUD), lz(0) + 9)
dim_h(lx(-HEAD_D / 2 - BAND_PROUD), lx(HEAD_D / 2 + BAND_PROUD), lz(0) + 7,
      f"{TOTAL_D:g}", above=False)

ext(lx(-BODY_D / 2), lz(BODY_Z), lx(-BODY_D / 2) - 7, lz(BODY_Z))
ext(lx(-BODY_D / 2), lz(0), lx(-BODY_D / 2) - 7, lz(0))
dim_v(lz(BODY_Z), lz(0), lx(-BODY_D / 2) - 5, f"{BODY_Z:g}")

ext(lx(HEAD_D / 2), lz(BAND_Z), lx(HEAD_D / 2) + 12, lz(BAND_Z))
ext(lx(HEAD_D / 2), lz(0), lx(HEAD_D / 2) + 12, lz(0))
dim_v(lz(BAND_Z), lz(0), lx(HEAD_D / 2) + 10, f"{BAND_Z:g}", left=False)

text(lx(-HEAD_D / 2), lz(0) + 14, "LEFT VIEW", 3.4, anchor="start", weight="bold")

# -------------------------------------------------------------------- top view
TX, TY = 70.0, 95.0


def tx(x):
    return TX + x


def ty(y):
    return TY - y


rect(tx(-HEAD_W / 2), ty(HEAD_D / 2), HEAD_W, HEAD_D, HEAD_R, "#ffffff")
rect(tx(-HEAD_W / 2 - BAND_PROUD), ty(HEAD_D / 2 + BAND_PROUD),
     HEAD_W + 2 * BAND_PROUD, HEAD_D + 2 * BAND_PROUD, HEAD_R + BAND_PROUD,
     "none", INK, 0.3, "2 1.2")
rect(tx(-BODY_W / 2), ty(BODY_D / 2), BODY_W, BODY_D, BODY_R, "none", INK, 0.3, "2 1.2")
for sx in (-1, 1):
    rect(tx(sx * FOOT_X - FOOT_W / 2), ty(FOOT_D / 2), FOOT_W, FOOT_D, FOOT_R,
         "none", INK, 0.3, "2 1.2")
for sx in (-1, 1):
    line(tx(sx * ARM_X), ty(ARM_Y), tx(sx * HAND_X), ty(HAND_Y), ARM_D, FILL_SIDE, cap="round")
line(tx(-38.5), ty(DB_Y), tx(38.5), ty(DB_Y), DB_BAR, "#9aa7ad")
for sx in (-1, 1):
    rect(tx(sx * 31) - (5 if sx < 0 else 0), ty(DB_Y + DB_W / 2), 5, DB_W, 1.2, "#9aa7ad")
    rect(tx(sx * 36) - (2.5 if sx < 0 else 0), ty(DB_Y + 5), 2.5, 10, 0.8, "#9aa7ad")
for sx in (-1, 1):
    circle(tx(sx * HAND_X), ty(HAND_Y), HAND_D / 2, "#ffffff")

line(tx(0), ty(HEAD_D / 2) - 7, tx(0), ty(-HEAD_D / 2) + 7, 0.16, GREY, "5 1.2 1 1.2")
line(tx(-30) - 5, ty(0), tx(30) + 5, ty(0), 0.16, GREY, "5 1.2 1 1.2")

ext(tx(-HEAD_W / 2), ty(HEAD_D / 2), tx(-HEAD_W / 2), ty(HEAD_D / 2) - 10)
ext(tx(HEAD_W / 2), ty(HEAD_D / 2), tx(HEAD_W / 2), ty(HEAD_D / 2) - 10)
dim_h(tx(-HEAD_W / 2), tx(HEAD_W / 2), ty(HEAD_D / 2) - 8, f"{HEAD_W:g}")

ext(tx(-HEAD_W / 2), ty(HEAD_D / 2), tx(-HEAD_W / 2) - 10, ty(HEAD_D / 2))
ext(tx(-HEAD_W / 2), ty(-HEAD_D / 2), tx(-HEAD_W / 2) - 10, ty(-HEAD_D / 2))
dim_v(ty(HEAD_D / 2), ty(-HEAD_D / 2), tx(-HEAD_W / 2) - 8, f"{HEAD_D:g}")

ext(tx(-38.5), ty(DB_Y - DB_W / 2), tx(-38.5), ty(DB_Y - DB_W / 2) + 8)
ext(tx(38.5), ty(DB_Y - DB_W / 2), tx(38.5), ty(DB_Y - DB_W / 2) + 8)
dim_h(tx(-38.5), tx(38.5), ty(DB_Y - DB_W / 2) + 6, f"{DB_L:g}", above=False)

leader(tx(HEAD_W / 2) + 8, ty(HEAD_D / 2) + 10, tx(BODY_W / 2) - 3, ty(BODY_D / 2) + 3,
       f"BODY {BODY_W:g}x{BODY_D:g}")
leader(tx(HEAD_W / 2) + 8, ty(HEAD_D / 2) - 2, tx(FOOT_X), ty(FOOT_D / 2),
       f"2x FOOT {FOOT_W:g}x{FOOT_D:g}")

text(tx(-HEAD_W / 2), ty(HEAD_D / 2) - 16, "TOP VIEW", 3.4, anchor="start", weight="bold")

# ------------------------------------------------------------------- back view
BX, BZ = 185.0, 135.0


def bx(x):
    return BX - x


def bz(z):
    return BZ - z


rect(bx(HEAD_W / 2), bz(HEAD_Z + HEAD_H), HEAD_W, HEAD_H, HEAD_R, "#ffffff")
rect(bx(HEAD_W / 2 + BAND_PROUD), bz(BAND_Z + BAND_H),
     HEAD_W + 2 * BAND_PROUD, BAND_H, HEAD_R + BAND_PROUD, "#ffffff")
rect(bx(BODY_W / 2), bz(BODY_Z + BODY_H), BODY_W, BODY_H, BODY_R, "#ffffff")
for sx in (-1, 1):
    foot_front(bx(sx * FOOT_X + FOOT_W / 2), FOOT_W, bz(FOOT_H), bz(0))
rect(bx(COVER_W / 2), bz(COVER_Z0 + COVER_H), COVER_W, COVER_H, 3.8, "#ffffff")


rect(bx(14), bz(PANEL_Z + 13.8), 28, 27.6, 3.4, "#ffffff")
rect(bx(10), bz(PANEL_Z + 9), PANEL_W, PANEL_H, 3, "#ffffff")
rect(bx(CABLE_W / 2), bz(CABLE_Z + CABLE_H / 2), CABLE_W, CABLE_H, CABLE_R, "#ffffff")

line(bx(0), bz(TOTAL_H) - 5, bx(0), bz(0) + 5, 0.16, GREY, "5 1.2 1 1.2")

ext(bx(COVER_W / 2), bz(COVER_Z0 + COVER_H), bx(COVER_W / 2) - 8, bz(COVER_Z0 + COVER_H))
ext(bx(-COVER_W / 2), bz(COVER_Z0 + COVER_H), bx(-COVER_W / 2) + 8, bz(COVER_Z0 + COVER_H))
dim_h(bx(COVER_W / 2), bx(-COVER_W / 2), bz(COVER_Z0 + COVER_H) - 5, f"{COVER_W:g}")

ext(bx(-COVER_W / 2), bz(COVER_Z0 + COVER_H), bx(-COVER_W / 2) + 10, bz(COVER_Z0 + COVER_H))
ext(bx(-COVER_W / 2), bz(COVER_Z0), bx(-COVER_W / 2) + 10, bz(COVER_Z0))
dim_v(bz(COVER_Z0 + COVER_H), bz(COVER_Z0), bx(-COVER_W / 2) + 8, f"{COVER_H:g}", left=False)

leader(212, bz(PANEL_Z - 9) + 3, bx(PANEL_W / 2) + 2, bz(PANEL_Z - 9) + 3,
       f"PANEL {PANEL_W:g}x{PANEL_H:g}, {PANEL_D:g} DEEP", size=2.3)
leader(212, bz(CABLE_Z) + 9, bx(0) + CABLE_W / 2 + 1, bz(CABLE_Z) + 1,
       f"CABLE {CABLE_W:g}x{CABLE_H:g}", size=2.3)

text(bx(HEAD_W / 2), bz(TOTAL_H) - 4, "BACK VIEW", 3.4, anchor="start", weight="bold")

# ------------------------------------------------------------------ iso view
IX, IY, IS = 330.0, 175.0, 1.0

for sx in (-1, 1):
    iso_block(FOOT_W, FOOT_D, 0, FOOT_H, FOOT_R,
              IX + sx * FOOT_X * COS30 * IS, IY + sx * FOOT_X * SIN30 * IS, IS)
iso_block(BODY_W, BODY_D, BODY_Z, BODY_Z + BODY_H, BODY_R, IX, IY, IS)
iso_block(HEAD_W, HEAD_D, HEAD_Z, HEAD_Z + HEAD_H, HEAD_R, IX, IY, IS)
iso_block(HEAD_W + 2 * BAND_PROUD, HEAD_D + 2 * BAND_PROUD, BAND_Z, BAND_Z + BAND_H,
          HEAD_R + BAND_PROUD, IX, IY, IS, top=False)

p1 = iso(-WIN_W / 2, -HEAD_D / 2, WIN_Z + WIN_H / 2, IX, IY, IS)
p2 = iso(WIN_W / 2, -HEAD_D / 2, WIN_Z + WIN_H / 2, IX, IY, IS)
p3 = iso(WIN_W / 2, -HEAD_D / 2, WIN_Z - WIN_H / 2, IX, IY, IS)
p4 = iso(-WIN_W / 2, -HEAD_D / 2, WIN_Z - WIN_H / 2, IX, IY, IS)
poly([p1, p2, p3, p4], fill="#2b3a55", stroke=INK, sw=0.35)

for sx in (-1, 1):
    a = iso(sx * ARM_X, ARM_Y, ARM_Z, IX, IY, IS)
    b = iso(sx * HAND_X, HAND_Y, HAND_Z, IX, IY, IS)
    line(a[0], a[1], b[0], b[1], ARM_D * IS, FILL_SIDE, cap="round")
d1 = iso(-38.5, DB_Y, DB_Z, IX, IY, IS)
d2 = iso(38.5, DB_Y, DB_Z, IX, IY, IS)
line(d1[0], d1[1], d2[0], d2[1], DB_BAR * IS, "#9aa7ad")
for sx in (-1, 1):
    c = iso(sx * 33.5, DB_Y, DB_Z, IX, IY, IS)
    circle(c[0], c[1], DB_W / 2 * IS, "#9aa7ad")
for sx in (-1, 1):
    c = iso(sx * HAND_X, HAND_Y, HAND_Z, IX, IY, IS)
    circle(c[0], c[1], HAND_D / 2 * IS, FILL_TOP)

p_top = iso(0, 0, TOTAL_H, IX, IY, IS)
p_bot = iso(0, 0, 0, IX, IY, IS)
line(p_top[0] - 52, p_top[1], p_bot[0] - 52, p_bot[1], 0.2)
arrow(p_top[0] - 52, p_top[1], -math.pi / 2)
arrow(p_bot[0] - 52, p_bot[1], math.pi / 2)
text(p_top[0] - 54, (p_top[1] + p_bot[1]) / 2 + 1, f"{TOTAL_H:g}", 3.0, anchor="end", rot=-90)

p_l = iso(-38.5, DB_Y, DB_Z, IX, IY, IS)
p_r = iso(38.5, DB_Y, DB_Z, IX, IY, IS)
dim_aligned(p_l, p_r, 26, f"{DB_L:g}")

text(270, 43, "ISOMETRIC VIEW", 3.4, anchor="start", weight="bold")

# ---------------------------------------------------------------- title block
TBX, TBY, TBW, TBH = 258, 240, 152, 45
rect(TBX, TBY, TBW, TBH, 0, "none", INK, 0.5)
line(TBX, TBY + 12, TBX + TBW, TBY + 12, 0.35)
line(TBX, TBY + 24, TBX + TBW, TBY + 24, 0.35)
line(TBX + 96, TBY + 24, TBX + 96, TBY + TBH, 0.35)
line(TBX + 96, TBY + 34, TBX + TBW, TBY + 34, 0.35)
text(TBX + 3, TBY + 8, "MINI BUFFY &#8212; FREEBUFF MASCOT", 4.2, anchor="start", weight="bold")
text(TBX + 3, TBY + 20, "OLED SCREEN, DUMBBELL, BACK COVER", 2.8, anchor="start")
text(TBX + 3, TBY + 30, "DRAWING  MB-003", 3.0, anchor="start")
text(TBX + 3, TBY + 40, "SCALE 1:1     UNITS mm", 3.0, anchor="start")
text(TBX + 99, TBY + 30, "DATE  2026-12-11", 3.0, anchor="start")
text(TBX + 99, TBY + 40, "DRAWN  BUFFY", 3.0, anchor="start")
text(TBX + TBW - 3, TBY + 8, "A3", 4.0, anchor="end", weight="bold")

# --------------------------------------------------------------------- notes
NX, NY = 18, 263
text(NX, NY, "NOTES", 3.0, anchor="start", weight="bold")
notes = [
    "1. ALL DIMENSIONS IN MILLIMETRES. THIRD-ANGLE PROJECTION.",
    "2. BUFFY 50.7 cm&#179;, COVER 3.2 cm&#179;. BOTH MESHES WATERTIGHT.",
    "3. PRINT UPRIGHT ON THE FEET, NO SUPPORTS, 0.4 mm NOZZLE.",
    "4. SCREEN FLAT IN ITS POCKET, CAVITY OPEN FROM THE BACK.",
    "5. CABLE LEAVES THROUGH THE 10x5 SLOT IN THE COVER.",
    "6. PRESS THE BAR INTO THE OPEN SLOTS IN THE HANDS.",
]
for i, n in enumerate(notes):
    text(NX, NY + 4 + i * 3.2, n, 2.5, anchor="start")

add("</svg>")
open("drawings/Buffy_drawing.svg", "w").write("\n".join(out))
print("wrote drawings/Buffy_drawing.svg")
