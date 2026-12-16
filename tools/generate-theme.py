#!/usr/bin/env python3
# Atomix -- a little puzzle game about atoms and molecules.
# Copyright (C) 2026 Sabri Ünal
#
# This program is free software; you can redistribute it and/or modify
# it under the terms of the GNU General Public License as published by
# the Free Software Foundation; either version 2 of the License, or
# (at your option) any later version.
#
# Generates the SVG tiles of the default theme, and its dark and high
# contrast variants, which have their own floor and share every other tile.
#
# Every tile is drawn on a 32x32 canvas, the logical tile size of the
# game. The game renders the tiles at a higher resolution, so they stay
# sharp when the board is scaled up.
#
# Usage: tools/generate-theme.py [themes directory]
#        (default: data/themes)

import math
import os
import re
import sys

SIZE = 32
C = SIZE / 2


def svg(body, defs=""):
    return (
        '<?xml version="1.0" encoding="UTF-8"?>\n'
        f'<svg xmlns="http://www.w3.org/2000/svg" width="{SIZE}" height="{SIZE}" '
        f'viewBox="0 0 {SIZE} {SIZE}">\n'
        + (f"<defs>\n{defs}</defs>\n" if defs else "")
        + body
        + "</svg>\n"
    )


def poly(points, fill, extra=""):
    pts = " ".join(f"{x:g},{y:g}" for x, y in points)
    return f'<polygon points="{pts}" fill="{fill}"{extra}/>\n'


def line(x1, y1, x2, y2, stroke, width, extra=""):
    return (f'<line x1="{x1:g}" y1="{y1:g}" x2="{x2:g}" y2="{y2:g}" '
            f'stroke="{stroke}" stroke-width="{width:g}"{extra}/>\n')


def linear(gid, x1, y1, x2, y2, stops):
    s = "".join(f'<stop offset="{o:g}" stop-color="{c}" stop-opacity="{a:g}"/>'
                for o, c, a in stops)
    return (f'<linearGradient id="{gid}" gradientUnits="userSpaceOnUse" '
            f'x1="{x1:g}" y1="{y1:g}" x2="{x2:g}" y2="{y2:g}">{s}</linearGradient>\n')


# ---------------------------------------------------------------- floor

# colours of the floor, and of the pits in it
LIGHT_FLOOR = {"fill": "#eae8e3", "light": "#f4f3f0", "dark": "#a3a19c",
               "hole": "#cfccc5", "hole_shade": "#9d9a93", "hole_light": "#ffffff"}
# the dark floor needs darker shadows to show them as well as the light one
DARK_SHADOW_ALPHA = 180

DARK_FLOOR = {"fill": "#3a3937", "light": "#484745", "dark": "#232221",
              "hole": "#2b2a28", "hole_shade": "#191817", "hole_light": "#5e5c59"}

# for the high contrast style: a plain floor with clear lines between the
# tiles, and strong shadows
HC_LIGHT_FLOOR = {"fill": "#ffffff", "light": "#ffffff", "dark": "#5e5c64",
                  "hole": "#d0cfcc", "hole_shade": "#5e5c64", "hole_light": "#ffffff"}
HC_LIGHT_SHADOW_ALPHA = 140
HC_DARK_FLOOR = {"fill": "#1e1e1e", "light": "#1e1e1e", "dark": "#9a9996",
                 "hole": "#000000", "hole_shade": "#000000", "hole_light": "#9a9996"}
HC_DARK_SHADOW_ALPHA = 230


def floor(colours):
    body = (
        f'<rect width="32" height="32" fill="{colours["fill"]}"/>\n'
        f'<rect x="0" y="0" width="32" height="1" fill="{colours["light"]}"/>\n'
        f'<rect x="0" y="0" width="1" height="32" fill="{colours["light"]}"/>\n'
        f'<rect x="0" y="31" width="32" height="1" fill="{colours["dark"]}"/>\n'
        f'<rect x="31" y="0" width="1" height="32" fill="{colours["dark"]}"/>\n'
    )
    return svg(body)


# ---------------------------------------------------------------- walls

# colours of the faces of a wall, by the direction they slope to
FACE = {"T": "#784b4b", "L": "#6e4242", "R": "#5c3131", "B": "#542c2c"}
RIDGE = "#8a5c5c"
HIP_LIGHT = "#855757"
HIP_DARK = "#4a2626"
EDGE_LIGHT = "#8f6a6a"
EDGE_DARK = "#422222"

CORNER = {"TL": (0, 0), "TR": (SIZE, 0), "BR": (SIZE, SIZE), "BL": (0, SIZE)}
MIDDLE = {"T": (C, 0), "R": (SIZE, C), "B": (C, SIZE), "L": (0, C)}
# the triangle of each side: its two corners, clockwise
SIDE_CORNERS = {"T": ("TL", "TR"), "R": ("TR", "BR"), "B": ("BR", "BL"), "L": ("BL", "TL")}
# the faces a connected side is split into, in the order of its corners
SPLIT_FACES = {"T": ("L", "R"), "R": ("T", "B"), "B": ("R", "L"), "L": ("B", "T")}


def wall(connected):
    """A wall seen from above, drawn as a roof: a ridge runs to every side
    the wall continues to, and the roof slopes down to every other side."""
    centre = (C, C)
    faces = {}

    for side, (c1, c2) in SIDE_CORNERS.items():
        p1, p2 = CORNER[c1], CORNER[c2]
        if side in connected:
            f1, f2 = SPLIT_FACES[side]
            mid = MIDDLE[side]
            faces.setdefault(FACE[f1], []).append([centre, p1, mid])
            faces.setdefault(FACE[f2], []).append([centre, mid, p2])
        else:
            faces.setdefault(FACE[side], []).append([centre, p1, p2])

    # the faces of one colour are filled as one path, and on a background,
    # so that no seams show between the triangles
    body = f'<rect width="{SIZE}" height="{SIZE}" fill="{FACE["L"]}"/>\n'
    for colour, triangles in faces.items():
        d = " ".join("M" + " L".join(f"{x:g} {y:g}" for x, y in t) + " Z" for t in triangles)
        body += f'<path d="{d}" fill="{colour}"/>\n'

    # hip lines, where two sloped faces meet at a corner
    sides = ["T", "R", "B", "L"]
    for i, side in enumerate(sides):
        nxt = sides[(i + 1) % 4]
        if side in connected or nxt in connected:
            continue
        corner = SIDE_CORNERS[side][1]
        x, y = CORNER[corner]
        colour = HIP_DARK if corner == "BR" else HIP_LIGHT
        body += line(C, C, x, y, colour, 1.2, ' stroke-linecap="round"')

    # ridges
    for side in connected:
        x, y = MIDDLE[side]
        body += line(C, C, x, y, RIDGE, 1.4, ' stroke-linecap="round"')

    # bevelled outline
    body += poly([(0, 0), (32, 0), (31, 1), (1, 1), (1, 31), (0, 32)], EDGE_LIGHT)
    body += poly([(32, 32), (0, 32), (1, 31), (31, 31), (31, 1), (32, 0)], EDGE_DARK)
    return svg(body)


WALLS = {
    "wall-single": "",
    "wall-horizontal": "LR",
    "wall-vertical": "TB",
    "wall-horizontal-left-end": "R",
    "wall-horizontal-right-end": "L",
    "wall-vertical-top-end": "B",
    "wall-vertical-bottom-end": "T",
    "wall-top-left": "RB",
    "wall-top-right": "LB",
    "wall-bottom-left": "TR",
    "wall-bottom-right": "TL",
    "wall-horizontal-topx": "LRT",
    "wall-horizontal-bottomx": "LRB",
    "wall-vertical-leftx": "TBL",
    "wall-vertical-rightx": "TBR",
}


# ---------------------------------------------------------------- atoms

ATOMS = {
    "h": ("#9cc0e6", "#3e6c9c", "#1d3a5c"),
    "o": ("#f08a6c", "#c3361d", "#6b1408"),
    "c": ("#c4c4c4", "#5e5e5e", "#262626"),
    "n": ("#ffe58a", "#d4a514", "#7a5a00"),
    "f": ("#9ce68a", "#3a9a2a", "#16520c"),
}

# letters drawn with strokes, so they need no font
LETTERS = {
    "h": "M12.5 10 V22 M19.5 10 V22 M12.5 16 H19.5",
    "o": "M16 10 C21.4 10 21.4 22 16 22 C10.6 22 10.6 10 16 10 Z",
    "c": "M20.2 12 A5 6 0 1 0 20.2 20",
    "n": "M12.5 22 V10 L19.5 22 V10",
    "f": "M19.5 10 H13 V22 M13 16 H18.5",
}


def atom(name):
    light, base, dark = ATOMS[name]
    defs = (
        f'<radialGradient id="ball" cx="12" cy="11" r="17" fx="11" fy="9" '
        f'gradientUnits="userSpaceOnUse">'
        f'<stop offset="0" stop-color="{light}"/>'
        f'<stop offset="0.55" stop-color="{base}"/>'
        f'<stop offset="1" stop-color="{dark}"/></radialGradient>\n'
        '<radialGradient id="shadow" gradientUnits="userSpaceOnUse" cx="17.5" cy="17.5" r="15">'
        '<stop offset="0.75" stop-color="#000" stop-opacity="0.35"/>'
        '<stop offset="1" stop-color="#000" stop-opacity="0"/></radialGradient>\n'
        + linear("gloss", 0, 3, 0, 15, [(0, "#fff", 0.55), (1, "#fff", 0)])
    )
    letter = LETTERS[name]
    body = (
        '<circle cx="17.5" cy="17.5" r="15" fill="url(#shadow)"/>\n'
        f'<circle cx="16" cy="16" r="13.6" fill="url(#ball)" stroke="{dark}" stroke-width="0.8"/>\n'
        '<ellipse cx="16" cy="9" rx="8" ry="5.2" fill="url(#gloss)"/>\n'
        f'<path d="{letter}" fill="none" stroke="#000" stroke-opacity="0.45" '
        'stroke-width="3.4" stroke-linecap="square" stroke-linejoin="miter" stroke-miterlimit="2" '
        'transform="translate(0.6 0.8)"/>\n'
        f'<path d="{letter}" fill="none" stroke="#fff" '
        'stroke-width="3" stroke-linecap="square" stroke-linejoin="miter" stroke-miterlimit="2"/>\n'
    )
    return svg(body, defs)


# ---------------------------------------------------------------- links

# links lie under the atom; they reach from the edge of the tile to
# beneath the atom
LINK_LENGTH = 8
LINK_WIDTH = 3.6
LINK_GAP = 3.2


def link_bar(cx, cy, angle):
    """A metallic bar starting at (cx, cy), pointing to the centre."""
    w = LINK_WIDTH
    return (
        f'<g transform="translate({cx:g} {cy:g}) rotate({angle:g})">'
        f'<rect x="0" y="{-w / 2 + 0.6:g}" width="{LINK_LENGTH + 4:g}" height="{w:g}" '
        'fill="#000" fill-opacity="0.3"/>'
        f'<rect x="-2" y="{-w / 2:g}" width="{LINK_LENGTH + 4:g}" height="{w:g}" '
        'fill="url(#metal)" stroke="#6a6a6a" stroke-width="0.4"/></g>\n'
    )


def link(direction, double=False):
    w = LINK_WIDTH
    defs = linear("metal", 0, -w / 2, 0, w / 2,
                  [(0, "#8e8e8e", 1), (0.35, "#ffffff", 1), (0.7, "#c6c6c6", 1), (1, "#7a7a7a", 1)])
    angles = {"left": 0, "top": 90, "right": 180, "bottom": 270,
              "top-left": 45, "top-right": 135, "bottom-right": 225, "bottom-left": 315}
    starts = {"left": (0, C), "top": (C, 0), "right": (SIZE, C), "bottom": (C, SIZE),
              "top-left": (0, 0), "top-right": (SIZE, 0),
              "bottom-right": (SIZE, SIZE), "bottom-left": (0, SIZE)}
    angle = angles[direction]
    x, y = starts[direction]
    if not double:
        return svg(link_bar(x, y, angle), defs)
    # two bars, side by side
    nx = -math.sin(math.radians(angle)) * LINK_GAP
    ny = math.cos(math.radians(angle)) * LINK_GAP
    body = link_bar(x + nx, y + ny, angle) + link_bar(x - nx, y - ny, angle)
    return svg(body, defs)


LINKS = ["top", "right", "bottom", "left", "top-left", "top-right", "bottom-right", "bottom-left"]
DOUBLE_LINKS = ["top", "right", "bottom", "left"]


# ---------------------------------------------------------------- shadows

# shadows are black, fading out over half a tile; the theme lowers their
# opacity
def fade(gid, x1, y1, x2, y2):
    return linear(gid, x1, y1, x2, y2, [(0, "#000", 1), (1, "#000", 0)])


def shadow(name):
    h = C
    down = fade("down", 0, 0, 0, h)
    right = fade("right", 0, 0, h, 0)
    defs = down + right
    top_band = [(0, 0), (SIZE, 0), (SIZE, h), (h, h)]
    left_band = [(0, 0), (h, h), (h, SIZE), (0, SIZE)]
    shapes = {
        "shadow-top": poly([(0, 0), (SIZE, 0), (SIZE, h), (0, h)], "url(#down)"),
        "shadow-left": poly([(0, 0), (h, 0), (h, SIZE), (0, SIZE)], "url(#right)"),
        "shadow-top-left": poly(top_band, "url(#down)"),
        "shadow-left-top": poly(left_band, "url(#right)"),
        "shadow-top-left-both": poly(top_band, "url(#down)") + poly(left_band, "url(#right)"),
        "shadow-bottom-right": poly([(0, 0), (h, 0), (h, h)], "url(#down)")
                               + poly([(0, 0), (h, h), (0, h)], "url(#right)"),
    }
    return svg(shapes[name], defs)


SHADOWS = ["shadow-top", "shadow-left", "shadow-top-left", "shadow-left-top",
           "shadow-top-left-both", "shadow-bottom-right"]


# ---------------------------------------------------------------- cursor

def cursor():
    w = 2.2
    hues = ["#ff2020", "#f0e020", "#20e020", "#20e0f0", "#2040ff", "#f020f0", "#ff2020"]

    def stops(cols):
        n = len(cols) - 1
        return [(i / n, c, 1) for i, c in enumerate(cols)]

    defs = (
        linear("top", 0, 0, SIZE, 0, stops(hues[0:3]))
        + linear("right", 0, 0, 0, SIZE, stops(hues[2:4]))
        + linear("bottom", SIZE, 0, 0, 0, stops(hues[3:6]))
        + linear("left", 0, SIZE, 0, 0, stops(hues[5:7]))
    )
    s, i = SIZE, SIZE - w
    body = (
        poly([(0, 0), (s, 0), (i, w), (w, w)], "url(#top)")
        + poly([(s, 0), (s, s), (i, i), (i, w)], "url(#right)")
        + poly([(s, s), (0, s), (w, i), (i, i)], "url(#bottom)")
        + poly([(0, s), (0, 0), (w, w), (w, i)], "url(#left)")
    )
    return svg(body, defs)


# ---------------------------------------------------------------- arrows

ARROW = "M16 3.5 L28 15.5 H21.5 V28 H10.5 V15.5 H4 Z"


def arrow(direction):
    angle = {"top": 0, "right": 90, "bottom": 180, "left": 270}[direction]
    defs = linear("yellow", 0, 4, 0, 28, [(0, "#fbf68a", 1), (1, "#e2d82c", 1)])
    body = (
        f'<g transform="rotate({angle} 16 16)">'
        f'<path d="{ARROW}" fill="#000" fill-opacity="0.25" transform="translate(1.2 1.2)"/>'
        f'<path d="{ARROW}" fill="url(#yellow)" stroke="#1a1a1a" stroke-width="1.5" '
        'stroke-linejoin="round"/></g>\n'
    )
    return svg(body, defs)


# ---------------------------------------------------------------- decorations

def decor_fence():
    # a railing on top of a horizontal wall
    body = (
        '<rect x="4" y="18" width="25" height="1.6" fill="#000" fill-opacity="0.3"/>\n'
        '<rect x="3.5" y="16.2" width="25" height="1.6" rx="0.4" fill="#d9d9d9" '
        'stroke="#8a8a8a" stroke-width="0.3"/>\n'
    )
    for x in (3.6, 10.6, 17.6, 24.6, 28):
        body += f'<rect x="{x - 0.5:g}" y="14.2" width="1" height="2.6" fill="#f2f2f2"/>\n'
    return svg(body)


def decor_holes(colours):
    # small pits in the floor
    def hole(x, y, w, h):
        return (
            f'<rect x="{x:g}" y="{y:g}" width="{w:g}" height="{h:g}" fill="{colours["hole"]}"/>\n'
            f'<path d="M{x:g} {y + h:g} V{y:g} H{x + w:g}" fill="none" '
            f'stroke="{colours["hole_shade"]}" stroke-width="0.8"/>\n'
            f'<path d="M{x:g} {y + h:g} H{x + w:g} V{y:g}" fill="none" '
            f'stroke="{colours["hole_light"]}" stroke-width="0.8"/>\n'
        )
    return svg(hole(6.5, 11, 2.5, 2.5) + hole(11, 6, 2.5, 2.5) + hole(17.5, 19, 7, 6.5))


def decor_liquid():
    # a puddle of something blue
    defs = (
        '<radialGradient id="liquid" gradientUnits="userSpaceOnUse" cx="17" cy="14" r="12">'
        '<stop offset="0" stop-color="#a9c6e6"/><stop offset="0.6" stop-color="#5a82ae"/>'
        '<stop offset="1" stop-color="#2f527a"/></radialGradient>\n'
    )
    body = (
        '<path d="M14.5 6.5 C17.5 5 18.5 9 17 12 C16.5 13.2 19 13.5 22 13.8 '
        'C27 14.4 28.5 18.5 26 21.5 C23.5 24.2 16.5 24.8 13.5 23 '
        'C11 21.4 13 18 13.8 15.5 C14.3 13.8 11.8 9.2 14.5 6.5 Z" '
        'fill="url(#liquid)" stroke="#2a4a6e" stroke-width="0.6"/>\n'
        '<path d="M15.2 8.2 C16.4 7.8 16.6 10 15.9 11.6" fill="none" stroke="#ffffff" '
        'stroke-opacity="0.7" stroke-width="0.9" stroke-linecap="round"/>\n'
        '<path d="M17 16.2 C20 15.8 23 16 25 17.4" fill="none" stroke="#ffffff" '
        'stroke-opacity="0.55" stroke-width="0.9" stroke-linecap="round"/>\n'
        '<ellipse cx="9" cy="26.5" rx="2.6" ry="1.8" fill="url(#liquid)" '
        'stroke="#2a4a6e" stroke-width="0.5"/>\n'
    )
    return svg(body, defs)


# ---------------------------------------------------------------- main

def write_tiles(out, tiles):
    os.makedirs(out, exist_ok=True)
    for name, content in sorted(tiles.items()):
        with open(os.path.join(out, name + ".svg"), "w") as f:
            f.write(content)
    print(f"{len(tiles)} tiles written to {os.path.normpath(out)}")


def write_variant(themes, name, tiles, shadow_alpha=None):
    """A variant of the default theme, like the dark one, has its own
    floor; its theme file refers to the default theme for every other
    image."""
    with open(os.path.join(themes, "default", "theme")) as f:
        description = f.read()

    def source(match):
        name = match.group(1)
        if name[:-len(".svg")] in tiles:
            return f'src="{name}"'
        return f'src="../default/{name}"'

    description = description.replace('<theme name="default">', f'<theme name="{name}">')
    description = re.sub(r'src="([^"]+)"', source, description)
    if shadow_alpha is not None:
        description = re.sub(r'(src="[^"]*shadow-[^"]*"\s+alpha=")\d+"',
                             rf'\g<1>{shadow_alpha}"', description)

    out = os.path.join(themes, name)
    write_tiles(out, tiles)
    with open(os.path.join(out, "theme"), "w") as f:
        f.write(description)


def write_resources(themes):
    """Lists the files of every theme in themes.gresource.xml, which builds
    them into the application."""
    lines = ['<?xml version="1.0" encoding="UTF-8"?>',
             '<!-- generated by tools/generate-theme.py -->',
             '<gresources>',
             '  <gresource prefix="/io/github/sabriunal/claude-atomix/themes">']
    for name in sorted(os.listdir(themes)):
        directory = os.path.join(themes, name)
        if not os.path.isdir(directory):
            continue
        for file in sorted(os.listdir(directory)):
            preprocess = ' preprocess="xml-stripblanks"' if file == "theme" else ""
            lines.append(f'    <file{preprocess}>{name}/{file}</file>')
    lines += ['  </gresource>', '</gresources>', '']
    with open(os.path.join(themes, "themes.gresource.xml"), "w") as f:
        f.write("\n".join(lines))


def main():
    themes = sys.argv[1] if len(sys.argv) > 1 else os.path.join(
        os.path.dirname(os.path.abspath(__file__)), "..", "data", "themes")

    tiles = {"floor": floor(LIGHT_FLOOR), "cursor": cursor(),
             "decor-fence": decor_fence(), "decor-holes": decor_holes(LIGHT_FLOOR),
             "decor-liquid": decor_liquid()}
    for name, connected in WALLS.items():
        tiles[name] = wall(connected)
    for name in ATOMS:
        tiles[f"atom-{name}"] = atom(name)
    for d in LINKS:
        tiles[f"link-{d}"] = link(d)
    for d in DOUBLE_LINKS:
        tiles[f"link-{d}-double"] = link(d, double=True)
    for name in SHADOWS:
        tiles[name] = shadow(name)
    for d in ("top", "right", "bottom", "left"):
        tiles[f"arrow-{d}"] = arrow(d)

    write_tiles(os.path.join(themes, "default"), tiles)
    for name, colours, shadow_alpha in (("default-dark", DARK_FLOOR, DARK_SHADOW_ALPHA),
                                        ("default-hc", HC_LIGHT_FLOOR, HC_LIGHT_SHADOW_ALPHA),
                                        ("default-hc-dark", HC_DARK_FLOOR, HC_DARK_SHADOW_ALPHA)):
        write_variant(themes, name, {"floor": floor(colours), "decor-holes": decor_holes(colours)},
                      shadow_alpha)

    write_resources(themes)


if __name__ == "__main__":
    main()
