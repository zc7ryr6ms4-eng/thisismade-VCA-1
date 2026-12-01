#!/usr/bin/env python3
"""Zeichnet eine Vorschau der Oberfläche als SVG (gleiche Maße und Farben wie Source/PluginEditor.cpp).
Aufruf: python3 tools/preview.py > data/preview.svg && rsvg-convert -z 2 data/preview.svg -o data/thisismade-VCA-1.png"""
import math

PANEL, EDGE, DOT, LINE, INK, LABEL = "#f3f3f1", "#d9d9d7", "#d2d2d0", "#c9c9c7", "#1c1c1e", "#7c7c7a"
BUTTON, BORDER, ORANGE, LEDOFF, TICKOFF = "#fbfbf9", "#d3d3d1", "#fd6900", "#dacabd", "#bdbdbb"
DISPLAY, RED, REDDIM = "#100c0b", "#ff2014", "#8e1713"
SANS, MONO = "Inter, sans-serif", "DejaVu Sans Mono, monospace"
LEFT, METER, SIDE, BAR = (14, 70, 320, 572), (348, 70, 338, 182), (348, 264, 338, 378), (14, 654, 672, 30)
o = []

def cell(p, cols, rows, c, r):
    w, h = p[2] // cols, p[3] // rows
    return (p[0] + c * w, p[1] + r * h, w, h)

def polar(cx, cy, rad, deg):
    a = math.radians(deg)
    return cx + rad * math.sin(a), cy - rad * math.cos(a)

def text(x, y, s, size, fill, font=SANS, anchor="start", weight="400"):
    o.append(f'<text x="{x:.1f}" y="{y:.1f}" font-family="{font}" font-size="{size}" font-weight="{weight}" fill="{fill}" text-anchor="{anchor}">{s}</text>')

def label(c, s):
    text(c[0] + 10, c[1] + 19, s, 10.5, LABEL)

def knob(c, name, ticks, prop, sweep=135.0):
    """ticks: Liste (Position 0..1, Beschriftung); prop: Zeigerstellung 0..1"""
    label(c, name)
    cx, cy = c[0] + c[2] / 2, c[1] + 78
    for p, t in ticks:
        deg = -sweep + p * 2 * sweep
        x1, y1 = polar(cx, cy, 33, deg); x2, y2 = polar(cx, cy, 41, deg)
        o.append(f'<line x1="{x1:.1f}" y1="{y1:.1f}" x2="{x2:.1f}" y2="{y2:.1f}" stroke="{ORANGE if p <= prop + 1e-4 else TICKOFF}" stroke-width="1.5"/>')
        if t:
            x, y = polar(cx, cy, 51, deg)
            text(x, y + 3.5, t, 10.5, INK, MONO, "middle")
    o.append(f'<circle cx="{cx}" cy="{cy + 2}" r="29" fill="#000" opacity="0.08"/>')
    o.append(f'<circle cx="{cx}" cy="{cy}" r="29" fill="{BUTTON}" stroke="{BORDER}"/>')
    o.append(f'<circle cx="{cx}" cy="{cy}" r="23" fill="none" stroke="{EDGE}" opacity="0.6"/>')
    deg = -sweep + prop * 2 * sweep
    x1, y1 = polar(cx, cy, 12, deg); x2, y2 = polar(cx, cy, 26, deg)
    o.append(f'<line x1="{x1:.1f}" y1="{y1:.1f}" x2="{x2:.1f}" y2="{y2:.1f}" stroke="{ORANGE}" stroke-width="3"/>')

def even(texts):
    n = len(texts)
    return [(i / (n - 1), t) for i, t in enumerate(texts)]

def key(x, y, w, h, s, on=False, led=None, pill=False, size=11):
    r = h / 2 if pill else 10
    o.append(f'<rect x="{x}" y="{y}" width="{w}" height="{h}" rx="{r}" fill="{ORANGE if on else BUTTON}" stroke="{ORANGE if on else BORDER}"/>')
    text(x + w / 2, y + h / 2 + size * 0.35, s, size, PANEL if on else INK, MONO, "middle")
    if led is not None:
        o.append(f'<rect x="{x + w - 16}" y="{y + 9}" width="7" height="7" fill="{ORANGE if led else LEDOFF}"/>')

o.append('<svg xmlns="http://www.w3.org/2000/svg" width="700" height="700" viewBox="0 0 700 700">')
o.append('<rect width="700" height="700" fill="#000"/>')
o.append(f'<rect x="1" y="1" width="698" height="698" rx="14" fill="{PANEL}" stroke="{EDGE}" stroke-width="1.2"/>')
for y in range(13, 692, 16):
    for x in range(13, 692, 16):
        o.append(f'<circle cx="{x}" cy="{y}" r="1.1" fill="{DOT}"/>')
text(26, 40, "thisismade", 30, INK)
text(27, 57, "VCA-1 / STEREO BUS COMPRESSOR", 10.5, LABEL)
o.append(f'<rect x="620" y="22" width="58" height="18" rx="9" fill="none" stroke="{ORANGE}" stroke-width="1.2"/>')
text(649, 35, "VCA", 10.5, ORANGE, SANS, "middle")
for p in (LEFT, SIDE):
    o.append(f'<rect x="{p[0]}" y="{p[1]}" width="{p[2]}" height="{p[3]}" rx="10" fill="{PANEL}" stroke="{LINE}"/>')

blank = lambda a, b: [a] + [""] * 9 + [b]
knob(cell(LEFT, 2, 4, 0, 0), "01  THRESHOLD", even(["-20", "", "", "", "", "0", "", "", "", "", "+20"]), 0.5)
knob(cell(LEFT, 2, 4, 1, 0), "02  MAKEUP", even(["0", "", "", "", "", "10", "", "", "", "", "+20"]), 0.1)
knob(cell(LEFT, 2, 4, 0, 1), "03  ATTACK ms", even([".1", ".3", "1", "3", "10", "20", "30"]), 1.0)
knob(cell(LEFT, 2, 4, 1, 1), "04  RELEASE s", even([".1", ".3", ".4", ".6", ".8", "1.2", "auto"]), 1.0)
knob(cell(LEFT, 2, 4, 0, 2), "05  RATIO", even(["1.5", "2", "3", "4", "10", "20", "x"]), 1 / 6)
c = cell(LEFT, 2, 4, 1, 2); label(c, "06  COMPRESSOR")
key(c[0] + c[2] / 2 - 38, c[1] + 78 - 38, 76, 76, "in", on=True, size=15)
knob(cell(LEFT, 2, 4, 0, 3), "07  S/C HPF Hz", even(blank("off", "185")), 0.0)
knob(cell(LEFT, 2, 4, 1, 3), "08  MIX", even(blank("dry", "wet")), 1.0)
knob(cell(SIDE, 2, 2, 0, 0), "09  OVERSAMPLING", even(["off", "2x", "4x"]), 0.0, 50.0)
c = cell(SIDE, 2, 2, 1, 0); label(c, "10  SIDECHAIN"); key(c[0] + 12, c[1] + 52, c[2] - 24, 52, "external s/c", led=False)
skew = lambda v: ((v - 1) / 59) ** 0.5
knob(cell(SIDE, 2, 2, 0, 1), "11  FADE RATE s", [(skew(v), str(v)) for v in (1, 3, 5, 10, 20, 40, 60)], skew(10))
c = cell(SIDE, 2, 2, 1, 1); label(c, "12  AUTO FADE"); key(c[0] + 12, c[1] + 52, c[2] - 24, 52, "fade out", led=False)

# VU-Meter
mx, my, mw, mh = METER
o.append(f'<rect x="{mx}" y="{my}" width="{mw}" height="{mh}" rx="8" fill="{DISPLAY}" stroke="#8c8c8f"/>')
px, py, R = mx + mw / 2, my + mh - 12, mh * 0.65
degf = lambda db: -48 + db / 20 * 96
a, b = polar(px, py, R, -48), polar(px, py, R, 48)
o.append(f'<path d="M{a[0]:.1f} {a[1]:.1f} A{R:.1f} {R:.1f} 0 0 1 {b[0]:.1f} {b[1]:.1f}" fill="none" stroke="{RED}" stroke-width="1.5"/>')
for db in range(21):
    x1, y1 = polar(px, py, R, degf(db)); x2, y2 = polar(px, py, R + (11 if db % 4 == 0 else 5), degf(db))
    o.append(f'<line x1="{x1:.1f}" y1="{y1:.1f}" x2="{x2:.1f}" y2="{y2:.1f}" stroke="{RED}" stroke-width="1.5"/>')
    if db % 4 == 0:
        x, y = polar(px, py, R + 25, degf(db)); text(x, y + 4.5, str(db), 13, RED, MONO, "middle")
text(px, py - R + 55, "dB COMPRESSION", 10, REDDIM, SANS, "middle")
text(mx + mw - 12, my + mh - 11, "GR 4.2 dB", 11, RED, MONO, "end")
x2, y2 = polar(px, py, R + 6, degf(4.2))
o.append(f'<line x1="{px}" y1="{py}" x2="{x2:.1f}" y2="{y2:.1f}" stroke="#ff5a4a" stroke-width="2"/>')
o.append(f'<circle cx="{px}" cy="{py}" r="8" fill="{REDDIM}"/>')

# Untere Leiste
x, y = BAR[0] + 2, BAR[1] + 3
for s, w, on, gap in (("undo", 54, False, 6), ("redo", 54, False, 6), ("a", 36, True, 6), ("b", 36, False, 14), ("&lt;", 36, False, 6)):
    key(x, y, w, 24, s, on=on, pill=True); x += w + gap
right = BAR[0] + BAR[2] - 2
key(right - 36, y, 36, 24, "&gt;", pill=True)
key(x, y, right - 42 - x, 24, "mix bus glue", pill=True)
o.append("</svg>")
print("\n".join(o))
