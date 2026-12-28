#!/usr/bin/env python3
"""Generate original Milestone 1 placeholder runtime textures.

This is a temporary development asset path. Milestone 3 replaces these
embedded blobs with converter output under assets/runtime/.

The script uses only the Python standard library and emits runtime bytes in
the formats from docs/03-asset-format.md.

Usage:
    python3 tools/scripts/gen_m1_placeholder.py [--preview PATH.png]
"""
from __future__ import annotations

import argparse
import struct
import zlib
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]

RGBA = tuple[int, int, int, int]
RGB = tuple[int, int, int]


# ---------------------------------------------------------------------------
# Small drawing helpers
# ---------------------------------------------------------------------------

def rgb(value: str) -> RGB:
    value = value.lstrip("#")
    return (int(value[0:2], 16), int(value[2:4], 16), int(value[4:6], 16))


def blank(w: int, h: int, fill: RGB = (0, 0, 0)) -> list[list[RGB]]:
    return [[fill for _ in range(w)] for _ in range(h)]


def put(img: list[list[RGB]], x: int, y: int, color: RGB) -> None:
    if 0 <= y < len(img) and 0 <= x < len(img[0]):
        img[y][x] = color


class SpriteCanvas:
    """32x32-character canvas with transparent background."""

    def __init__(self, w: int = 32, h: int = 32) -> None:
        self.w = w
        self.h = h
        self.px = [[None for _ in range(w)] for _ in range(h)]

    def put(self, x: int, y: int, color: RGB) -> None:
        if 0 <= x < self.w and 0 <= y < self.h:
            self.px[y][x] = color

    def rect(self, x: int, y: int, w: int, h: int, color: RGB) -> None:
        for yy in range(y, y + h):
            for xx in range(x, x + w):
                self.put(xx, yy, color)

    def line(self, x0: int, y0: int, x1: int, y1: int, color: RGB, thick: int = 1) -> None:
        dx = abs(x1 - x0)
        dy = -abs(y1 - y0)
        sx = 1 if x0 < x1 else -1
        sy = 1 if y0 < y1 else -1
        err = dx + dy
        while True:
            for oy in range(thick):
                for ox in range(thick):
                    self.put(x0 + ox, y0 + oy, color)
            if x0 == x1 and y0 == y1:
                break
            e2 = 2 * err
            if e2 >= dy:
                err += dy
                x0 += sx
            if e2 <= dx:
                err += dx
                y0 += sy

    def ellipse(self, cx: float, cy: float, rx: float, ry: float, color: RGB) -> None:
        for y in range(self.h):
            for x in range(self.w):
                nx = (x - cx) / rx
                ny = (y - cy) / ry
                if nx * nx + ny * ny <= 1.0:
                    self.put(x, y, color)

    def outline(self, color: RGB) -> None:
        """Add a one-pixel exterior outline around the current silhouette."""
        source = [row[:] for row in self.px]
        for y in range(self.h):
            for x in range(self.w):
                if source[y][x] is not None:
                    continue
                for nx, ny in ((x - 1, y), (x + 1, y), (x, y - 1), (x, y + 1)):
                    if 0 <= nx < self.w and 0 <= ny < self.h and source[ny][nx] is not None:
                        self.px[y][x] = color
                        break

    def to_rgba(self) -> list[list[RGBA]]:
        out: list[list[RGBA]] = []
        for row in self.px:
            out.append([(0, 0, 0, 0) if c is None else (c[0], c[1], c[2], 255) for c in row])
        return out


# ---------------------------------------------------------------------------
# Tileset: 8 original 16x16 tiles, T8, 64x32 storage
# ---------------------------------------------------------------------------

GRASS_DARK = rgb("2f5634")
GRASS = rgb("3a6840")
GRASS_LIGHT = rgb("4a7c4a")
GRASS_HI = rgb("629452")
FLOWER_Y = rgb("ecc85a")
FLOWER_W = rgb("f2f0dd")
FLOWER_B = rgb("8ec6e6")

DIRT_DARK = rgb("5e4a38")
DIRT = rgb("7a6248")
DIRT_LIGHT = rgb("987c5a")
DIRT_HI = rgb("b4966e")
DIRT_MOSS = rgb("5a7244")

TREE_OUTLINE = rgb("1c3a28")
TREE_DARK = rgb("204830")
TREE = rgb("2c5e3a")
TREE_LIGHT = rgb("3f7846")
TREE_HI = rgb("5c9454")
TRUNK_DARK = rgb("4c3426")
TRUNK = rgb("6a4a32")
TRUNK_LIGHT = rgb("886242")

ROCK_DARK = rgb("464a52")
ROCK = rgb("62646a")
ROCK_LIGHT = rgb("86847e")
ROCK_HI = rgb("b0aa98")
ROCK_SHADOW = rgb("343840")

WATER_DEEP = rgb("18385e")
WATER_MID = rgb("224e7e")
WATER = rgb("2e6696")
WATER_LIGHT = rgb("4286b0")
WATER_HI = rgb("7ec4ce")
WATER_FOAM = rgb("cee8e0")

WALL_MORTAR = rgb("262634")
WALL_DARK = rgb("4c4a58")
WALL = rgb("626070")
WALL_LIGHT = rgb("807c88")
WALL_HI = rgb("a09a9c")
WALL_MOSS = rgb("4f7246")
WALL_MOSS_HI = rgb("6c9458")


def grass_base(with_flowers: bool = False) -> list[list[RGB]]:
    img = blank(16, 16, GRASS)
    for y in range(16):
        for x in range(16):
            v = (x * 7 + y * 13 + x * y * 3) % 29
            if v in (0, 1, 2, 3):
                put(img, x, y, GRASS_DARK)
            elif v in (5, 6, 7):
                put(img, x, y, GRASS_LIGHT)
            elif v == 9:
                put(img, x, y, GRASS_HI)
    # small tufts
    for tx, ty in ((2, 3), (9, 1), (13, 6), (5, 8), (10, 11), (3, 13), (14, 14)):
        put(img, tx, ty, GRASS_HI)
        put(img, tx - 1, ty + 1, GRASS_DARK)
        put(img, tx + 1, ty + 1, GRASS_DARK)
    if with_flowers:
        for fx, fy, c in ((4, 4, FLOWER_Y), (11, 3, FLOWER_W), (8, 8, FLOWER_Y),
                          (2, 11, FLOWER_W), (13, 12, FLOWER_B), (6, 14, FLOWER_Y)):
            put(img, fx, fy, c)
            put(img, fx, fy + 1, GRASS_DARK)
    return img


def tile_plain() -> list[list[RGB]]:
    return grass_base(False)


def tile_path() -> list[list[RGB]]:
    img = blank(16, 16, DIRT)
    for y in range(16):
        for x in range(16):
            v = (x * 11 + y * 5 + x * y) % 23
            if v in (0, 1, 2, 3):
                put(img, x, y, DIRT_DARK)
            elif v in (5, 6, 7):
                put(img, x, y, DIRT_LIGHT)
            elif v == 9:
                put(img, x, y, DIRT_HI)
    # pebbles
    for px_, py_ in ((2, 3), (9, 2), (12, 7), (5, 9), (8, 13), (13, 12), (1, 13)):
        put(img, px_, py_, DIRT_HI)
        put(img, px_ + 1, py_, DIRT_LIGHT)
        put(img, px_, py_ + 1, DIRT_DARK)
        put(img, px_ + 1, py_ + 1, DIRT_DARK)
    # worn edges of moss
    for px_, py_ in ((0, 1), (1, 0), (15, 5), (14, 6), (0, 15), (7, 0), (15, 14)):
        put(img, px_, py_, DIRT_MOSS)
    return img


def tile_forest() -> list[list[RGB]]:
    img = grass_base(False)
    # Tree 1 (large, upper-left)
    for y in range(11, 15):
        put(img, 4, y, TRUNK)
        put(img, 5, y, TRUNK_DARK)
    put(img, 4, 14, TRUNK_DARK)
    put(img, 5, 14, TRUNK_DARK)
    put(img, 3, 11, TRUNK_DARK)
    put(img, 6, 11, TRUNK_DARK)
    for y in range(2, 11):
        for x in range(0, 10):
            nx = (x - 4.5) / 4.6
            ny = (y - 6.0) / 4.3
            if nx * nx + ny * ny <= 1.0:
                put(img, x, y, TREE_DARK)
    for y in range(2, 10):
        for x in range(1, 9):
            nx = (x - 4.0) / 3.4
            ny = (y - 5.5) / 3.2
            if nx * nx + ny * ny <= 1.0:
                put(img, x, y, TREE)
    for y in range(2, 8):
        for x in range(1, 7):
            nx = (x - 3.2) / 2.3
            ny = (y - 4.5) / 2.0
            if nx * nx + ny * ny <= 1.0:
                put(img, x, y, TREE_LIGHT)
    for x, y in ((2, 3), (3, 2), (4, 2), (2, 4), (3, 3)):
        put(img, x, y, TREE_HI)
    for x, y in ((7, 8), (8, 7), (8, 8), (6, 9)):
        put(img, x, y, TREE_DARK)
    # Tree 2 (smaller, lower-right)
    for y in range(12, 15):
        put(img, 11, y, TRUNK)
        put(img, 12, y, TRUNK_DARK)
    put(img, 11, 14, TRUNK_DARK)
    put(img, 10, 12, TRUNK_DARK)
    put(img, 13, 12, TRUNK_DARK)
    for y in range(7, 14):
        for x in range(8, 16):
            nx = (x - 11.5) / 3.6
            ny = (y - 10.0) / 3.2
            if nx * nx + ny * ny <= 1.0:
                put(img, x, y, TREE_DARK)
    for y in range(8, 13):
        for x in range(9, 15):
            nx = (x - 11.2) / 2.6
            ny = (y - 9.8) / 2.3
            if nx * nx + ny * ny <= 1.0:
                put(img, x, y, TREE)
    for y in range(8, 11):
        for x in range(9, 13):
            nx = (x - 10.6) / 1.8
            ny = (y - 9.2) / 1.6
            if nx * nx + ny * ny <= 1.0:
                put(img, x, y, TREE_LIGHT)
    put(img, 10, 8, TREE_HI)
    put(img, 11, 8, TREE_HI)
    return img


def tile_hill() -> list[list[RGB]]:
    img = grass_base(False)
    # Rocky mound with a grassy cap.
    rows = {
        4: (6, 9), 5: (5, 10), 6: (5, 11), 7: (4, 12), 8: (4, 12),
        9: (3, 13), 10: (3, 13), 11: (2, 14), 12: (2, 14), 13: (2, 14),
    }
    for y, (x0, x1) in rows.items():
        for x in range(x0, x1 + 1):
            center = (x0 + x1) / 2.0
            if y <= 5 or (y == 6 and x <= 7):
                color = GRASS_LIGHT if (x + y) % 3 else GRASS_HI
            elif x < center - 1:
                color = ROCK_LIGHT
            elif x <= center:
                color = ROCK
            elif x < x1 - 1:
                color = ROCK
            else:
                color = ROCK_DARK
            put(img, x, y, color)
    # top rim shadow and cracks
    for x, y, c in ((6, 6, ROCK), (7, 6, ROCK_LIGHT), (5, 7, ROCK_LIGHT), (4, 8, ROCK_HI),
                    (5, 8, ROCK_LIGHT), (6, 8, ROCK_DARK), (9, 9, ROCK_DARK),
                    (7, 10, ROCK_LIGHT), (8, 10, ROCK_HI), (8, 11, ROCK_DARK),
                    (5, 11, ROCK_DARK), (11, 10, ROCK_SHADOW), (12, 11, ROCK_SHADOW),
                    (10, 12, ROCK_SHADOW), (3, 12, ROCK), (4, 13, ROCK_SHADOW),
                    (13, 13, ROCK_SHADOW), (9, 13, ROCK_DARK)):
        put(img, x, y, c)
    # grass tufts over lower corners
    for tx, ty in ((1, 10), (15, 9), (1, 14), (14, 15)):
        put(img, tx, ty, GRASS_HI)
        put(img, tx + (1 if tx < 8 else -1), ty + 1, GRASS_DARK)
    return img


def tile_water() -> list[list[RGB]]:
    img = blank(16, 16, WATER_DEEP)
    # Subtle horizontal bands.
    for y in range(16):
        for x in range(16):
            v = (x * 5 + y * 9) % 31
            if y in (1, 2, 5, 6, 9, 10, 13, 14) and v < 10:
                put(img, x, y, WATER_MID)
            elif v == 3:
                put(img, x, y, WATER)
    # Wave crests: (x_start, length, y, color)
    waves = [
        (2, 4, 2, WATER_LIGHT), (3, 2, 2, WATER_HI), (10, 4, 3, WATER_LIGHT), (11, 2, 3, WATER_HI),
        (0, 3, 6, WATER_LIGHT), (6, 5, 6, WATER_LIGHT), (8, 2, 6, WATER_HI), (14, 2, 7, WATER_HI),
        (1, 4, 10, WATER_LIGHT), (2, 2, 10, WATER_HI), (9, 5, 10, WATER_LIGHT), (11, 2, 10, WATER_HI),
        (3, 5, 14, WATER_LIGHT), (5, 2, 14, WATER_HI), (12, 4, 14, WATER_LIGHT),
    ]
    for x0, length, y, color in waves:
        for x in range(x0, x0 + length):
            put(img, x % 16, y, color)
    for x, y in ((4, 3), (12, 7), (10, 11), (13, 15), (0, 11), (7, 7)):
        put(img, x, y, WATER_FOAM)
    return img


def tile_wall() -> list[list[RGB]]:
    img = blank(16, 16, WALL_MORTAR)
    brick_rows = [(0, 3, (7,)), (4, 7, (3, 11)), (8, 11, (7,)), (12, 15, (3, 11))]
    for row_index, (y0, y1, joints) in enumerate(brick_rows):
        for y in range(y0, y1 + 1):
            for x in range(16):
                if y == y1 or any(abs(x - j) <= 0 for j in joints):
                    put(img, x, y, WALL_MORTAR)
                    continue
                if y == y0:
                    color = WALL_HI if (x + row_index) % 5 == 0 else WALL_LIGHT
                elif y == y1 - 1:
                    color = WALL_DARK if (x + row_index) % 4 == 0 else WALL
                else:
                    color = WALL
                v = (x * 3 + y * 7 + row_index * 5) % 17
                if v == 0:
                    color = WALL_LIGHT
                elif v == 1:
                    color = WALL_DARK
                put(img, x, y, color)
    # moss growth on the lower left and upper right
    for x, y in ((0, 11), (1, 11), (0, 12), (1, 12), (2, 12), (1, 13), (2, 13),
                 (14, 0), (15, 0), (14, 1), (15, 1), (13, 1), (15, 2)):
        put(img, x, y, WALL_MOSS)
    for x, y in ((1, 11), (14, 0), (2, 12), (15, 1)):
        put(img, x, y, WALL_MOSS_HI)
    return img


def tile_flowers() -> list[list[RGB]]:
    return grass_base(True)


def tile_rough() -> list[list[RGB]]:
    img = grass_base(False)
    # A small weathered stone in an unused spare tile.
    for x, y, c in ((5, 9, ROCK), (6, 9, ROCK_LIGHT), (7, 9, ROCK_LIGHT), (8, 9, ROCK),
                    (4, 10, ROCK_DARK), (5, 10, ROCK), (6, 10, ROCK_HI), (7, 10, ROCK),
                    (8, 10, ROCK), (9, 10, ROCK_DARK),
                    (5, 11, ROCK_DARK), (6, 11, ROCK), (7, 11, ROCK_DARK),
                    (8, 11, ROCK_DARK)):
        put(img, x, y, c)
    return img


def build_tileset() -> tuple[list[list[RGBA]], list[RGBA], bytes, bytes]:
    tiles = [
        tile_plain(), tile_forest(), tile_hill(), tile_water(),
        tile_wall(), tile_path(), tile_flowers(), tile_rough(),
    ]
    width, height = 64, 32
    sheet: list[list[RGB]] = blank(width, height)
    for index, tile in enumerate(tiles):
        ox = (index % 4) * 16
        oy = (index // 4) * 16
        for y in range(16):
            for x in range(16):
                sheet[oy + y][ox + x] = tile[y][x]

    palette: list[tuple[int, int, int, int]] = [(0, 0, 0, 0)]
    index_by_color: dict[RGB, int] = {}
    texels = bytearray(width * height)
    rgba: list[list[RGBA]] = []
    for y in range(height):
        row_rgba: list[RGBA] = []
        for x in range(width):
            color = sheet[y][x]
            if color not in index_by_color:
                index_by_color[color] = len(palette)
                palette.append((color[0], color[1], color[2], 255))
            idx = index_by_color[color]
            texels[y * width + x] = idx
            row_rgba.append((color[0], color[1], color[2], 255))
        rgba.append(row_rgba)
    assert len(palette) <= 256, "tileset palette overflow"
    while len(palette) < 256:
        palette.append((0, 0, 0, 0))
    pal_bytes = bytes(channel for entry in palette for channel in entry)
    assert len(texels) == 64 * 32
    assert len(pal_bytes) == 256 * 4
    return rgba, palette, bytes(texels), pal_bytes


# ---------------------------------------------------------------------------
# Font: original 5x7 glyphs in 8x8 cells, 16 columns, T4, 128x64 storage
# ---------------------------------------------------------------------------

FONT_GLYPHS: dict[str, list[str]] = {
    " ": [".....", ".....", ".....", ".....", ".....", ".....", "....."],
    "!": ["..#..", "..#..", "..#..", "..#..", "..#..", ".....", "..#.."],
    '"': [".#.#.", ".#.#.", ".#.#.", ".....", ".....", ".....", "....."],
    "#": [".#.#.", ".#.#.", "#####", ".#.#.", "#####", ".#.#.", ".#.#."],
    "$": ["..#..", ".####", "#.#..", ".###.", "..#.#", "####.", "..#.."],
    "%": ["##..#", "##..#", "...#.", "..#..", ".#...", "#..##", "#..##"],
    "&": [".##..", "#..#.", "#.#..", ".#...", "#.#.#", "#..#.", ".##.#"],
    "'": ["..#..", "..#..", ".#...", ".....", ".....", ".....", "....."],
    "(": ["...#.", "..#..", ".#...", ".#...", ".#...", "..#..", "...#."],
    ")": [".#...", "..#..", "...#.", "...#.", "...#.", "..#..", ".#..."],
    "*": [".....", "..#..", "#.#.#", ".###.", "#.#.#", "..#..", "....."],
    "+": [".....", "..#..", "..#..", "#####", "..#..", "..#..", "....."],
    ",": [".....", ".....", ".....", ".....", ".##..", "..#..", ".#..."],
    "-": [".....", ".....", ".....", "#####", ".....", ".....", "....."],
    ".": [".....", ".....", ".....", ".....", ".....", ".##..", ".##.."],
    "/": ["....#", "...#.", "...#.", "..#..", ".#...", ".#...", "#...."],
    "0": [".###.", "#...#", "#..##", "#.#.#", "##..#", "#...#", ".###."],
    "1": ["..#..", ".##..", "..#..", "..#..", "..#..", "..#..", ".###."],
    "2": [".###.", "#...#", "....#", "...#.", "..#..", ".#...", "#####"],
    "3": ["####.", "....#", "....#", ".###.", "....#", "....#", "####."],
    "4": ["...#.", "..##.", ".#.#.", "#..#.", "#####", "...#.", "...#."],
    "5": ["#####", "#....", "####.", "....#", "....#", "#...#", ".###."],
    "6": ["..##.", ".#...", "#....", "####.", "#...#", "#...#", ".###."],
    "7": ["#####", "....#", "...#.", "..#..", ".#...", ".#...", ".#..."],
    "8": [".###.", "#...#", "#...#", ".###.", "#...#", "#...#", ".###."],
    "9": [".###.", "#...#", "#...#", ".####", "....#", "...#.", ".##.."],
    ":": [".....", ".##..", ".##..", ".....", ".##..", ".##..", "....."],
    ";": [".....", ".##..", ".##..", ".....", ".##..", "..#..", ".#..."],
    "<": ["...#.", "..#..", ".#...", "#....", ".#...", "..#..", "...#."],
    "=": [".....", ".....", "#####", ".....", "#####", ".....", "....."],
    ">": [".#...", "..#..", "...#.", "....#", "...#.", "..#..", ".#..."],
    "?": [".###.", "#...#", "....#", "...#.", "..#..", ".....", "..#.."],
    "@": [".###.", "#...#", "....#", ".##.#", "#.#.#", "#.#.#", ".####"],
    "A": ["..#..", ".#.#.", "#...#", "#...#", "#####", "#...#", "#...#"],
    "B": ["####.", "#...#", "#...#", "####.", "#...#", "#...#", "####."],
    "C": [".###.", "#...#", "#....", "#....", "#....", "#...#", ".###."],
    "D": ["###..", "#..#.", "#...#", "#...#", "#...#", "#..#.", "###.."],
    "E": ["#####", "#....", "#....", "####.", "#....", "#....", "#####"],
    "F": ["#####", "#....", "#....", "####.", "#....", "#....", "#...."],
    "G": [".###.", "#...#", "#....", "#.###", "#...#", "#...#", ".###."],
    "H": ["#...#", "#...#", "#...#", "#####", "#...#", "#...#", "#...#"],
    "I": [".###.", "..#..", "..#..", "..#..", "..#..", "..#..", ".###."],
    "J": ["..###", "...#.", "...#.", "...#.", "...#.", "#..#.", ".##.."],
    "K": ["#...#", "#..#.", "#.#..", "##...", "#.#..", "#..#.", "#...#"],
    "L": ["#....", "#....", "#....", "#....", "#....", "#....", "#####"],
    "M": ["#...#", "##.##", "#.#.#", "#.#.#", "#...#", "#...#", "#...#"],
    "N": ["#...#", "##..#", "#.#.#", "#..##", "#...#", "#...#", "#...#"],
    "O": [".###.", "#...#", "#...#", "#...#", "#...#", "#...#", ".###."],
    "P": ["####.", "#...#", "#...#", "####.", "#....", "#....", "#...."],
    "Q": [".###.", "#...#", "#...#", "#...#", "#.#.#", "#..#.", ".##.#"],
    "R": ["####.", "#...#", "#...#", "####.", "#.#..", "#..#.", "#...#"],
    "S": [".###.", "#...#", "#....", ".###.", "....#", "#...#", ".###."],
    "T": ["#####", "..#..", "..#..", "..#..", "..#..", "..#..", "..#.."],
    "U": ["#...#", "#...#", "#...#", "#...#", "#...#", "#...#", ".###."],
    "V": ["#...#", "#...#", "#...#", "#...#", "#...#", ".#.#.", "..#.."],
    "W": ["#...#", "#...#", "#...#", "#.#.#", "#.#.#", "##.##", "#...#"],
    "X": ["#...#", "#...#", ".#.#.", "..#..", ".#.#.", "#...#", "#...#"],
    "Y": ["#...#", "#...#", ".#.#.", "..#..", "..#..", "..#..", "..#.."],
    "Z": ["#####", "....#", "...#.", "..#..", ".#...", "#....", "#####"],
    "[": [".###.", ".#...", ".#...", ".#...", ".#...", ".#...", ".###."],
    "\\": ["#....", ".#...", ".#...", "..#..", "...#.", "...#.", "....#"],
    "]": [".###.", "...#.", "...#.", "...#.", "...#.", "...#.", ".###."],
    "^": ["..#..", ".#.#.", "#...#", ".....", ".....", ".....", "....."],
    "_": [".....", ".....", ".....", ".....", ".....", ".....", "#####"],
    "`": [".#...", "..#..", "...#.", ".....", ".....", ".....", "....."],
    "a": [".....", ".....", ".###.", "....#", ".####", "#...#", ".####"],
    "b": ["#....", "#....", "####.", "#...#", "#...#", "#...#", "####."],
    "c": [".....", ".....", ".###.", "#....", "#....", "#...#", ".###."],
    "d": ["....#", "....#", ".####", "#...#", "#...#", "#...#", ".####"],
    "e": [".....", ".....", ".###.", "#...#", "#####", "#....", ".###."],
    "f": ["..##.", ".#...", ".#...", "####.", ".#...", ".#...", ".#..."],
    "g": [".....", ".####", "#...#", "#...#", ".####", "....#", ".###."],
    "h": ["#....", "#....", "####.", "#...#", "#...#", "#...#", "#...#"],
    "i": ["..#..", ".....", ".##..", "..#..", "..#..", "..#..", ".###."],
    "j": ["...#.", ".....", "..##.", "...#.", "...#.", "#..#.", ".##.."],
    "k": ["#....", "#....", "#..#.", "#.#..", "##...", "#.#..", "#..#."],
    "l": [".##..", "..#..", "..#..", "..#..", "..#..", "..#..", ".###."],
    "m": [".....", ".....", "##.#.", "#.#.#", "#.#.#", "#.#.#", "#.#.#"],
    "n": [".....", ".....", "####.", "#...#", "#...#", "#...#", "#...#"],
    "o": [".....", ".....", ".###.", "#...#", "#...#", "#...#", ".###."],
    "p": [".....", ".....", "####.", "#...#", "#...#", "####.", "#...."],
    "q": [".....", ".....", ".####", "#...#", "#...#", ".####", "....#"],
    "r": [".....", ".....", "#.##.", "##..#", "#....", "#....", "#...."],
    "s": [".....", ".....", ".###.", "#....", ".###.", "....#", "####."],
    "t": [".#...", ".#...", "####.", ".#...", ".#...", ".#..#", "..##."],
    "u": [".....", ".....", "#...#", "#...#", "#...#", "#..##", ".##.#"],
    "v": [".....", ".....", "#...#", "#...#", "#...#", ".#.#.", "..#.."],
    "w": [".....", ".....", "#...#", "#.#.#", "#.#.#", "#.#.#", ".#.#."],
    "x": [".....", ".....", "#...#", ".#.#.", "..#..", ".#.#.", "#...#"],
    "y": [".....", ".....", "#...#", "#...#", ".####", "....#", ".###."],
    "z": [".....", ".....", "#####", "...#.", "..#..", ".#...", "#####"],
    "{": ["...##", "..#..", "..#..", ".#...", "..#..", "..#..", "...##"],
    "|": ["..#..", "..#..", "..#..", "..#..", "..#..", "..#..", "..#.."],
    "}": ["##...", "..#..", "..#..", "...#.", "..#..", "..#..", "##..."],
    "~": [".....", ".....", ".#...", "#.#.#", "...#.", ".....", "....."],
}


def build_font() -> tuple[list[list[RGBA]], bytes, bytes]:
    assert len(FONT_GLYPHS) == 95, len(FONT_GLYPHS)
    for codepoint in range(32, 127):
        glyph = FONT_GLYPHS[chr(codepoint)]
        assert len(glyph) == 7, (chr(codepoint), len(glyph))
        assert all(len(row) == 5 for row in glyph), (chr(codepoint), glyph)

    storage_w, storage_h = 128, 64
    indices = [[0 for _ in range(storage_w)] for _ in range(storage_h)]
    columns = 16
    cell_w, cell_h = 8, 8
    for index in range(95):
        glyph = FONT_GLYPHS[chr(32 + index)]
        ox = (index % columns) * cell_w
        oy = (index // columns) * cell_h
        for y, row in enumerate(glyph):
            for x, ch in enumerate(row):
                if ch == "#":
                    # Shift right by one pixel inside the 8 px cell.
                    indices[oy + y][ox + x + 1] = 1

    texels = bytearray(storage_w * storage_h // 2)
    row_bytes = storage_w // 2
    for y in range(storage_h):
        for x in range(storage_w):
            value = indices[y][x] & 0x0F
            byte_index = y * row_bytes + x // 2
            if x % 2 == 0:
                texels[byte_index] |= value
            else:
                texels[byte_index] |= value << 4

    palette_entries = [(0, 0, 0, 0), (255, 255, 255, 255)] + [(0, 0, 0, 0)] * 14
    pal_bytes = bytes(channel for entry in palette_entries for channel in entry)
    rgba: list[list[RGBA]] = []
    for y in range(48):
        row_rgba: list[RGBA] = []
        for x in range(128):
            if indices[y][x]:
                row_rgba.append((255, 255, 255, 255))
            else:
                row_rgba.append((0, 0, 0, 0))
        rgba.append(row_rgba)
    assert len(texels) == 4096
    assert len(pal_bytes) == 64
    return rgba, bytes(texels), pal_bytes


# ---------------------------------------------------------------------------
# Cursor: two 16x16 frames, T4, 32x16 storage
# ---------------------------------------------------------------------------

CUR_TRANSPARENT = 0
CUR_DARK = 1
CUR_GOLD = 2
CUR_LIGHT = 3
CUR_TEAL = 4


def cursor_color(index: int) -> tuple[int, int, int, int]:
    return {
        CUR_TRANSPARENT: (0, 0, 0, 0),
        CUR_DARK: (22, 26, 40, 255),
        CUR_GOLD: (255, 200, 78, 255),
        CUR_LIGHT: (255, 244, 196, 255),
        CUR_TEAL: (112, 224, 198, 255),
    }[index]


def draw_cursor_frame(frame: int) -> list[list[int]]:
    img = [[CUR_TRANSPARENT for _ in range(16)] for _ in range(16)]
    inset = 1 if frame == 0 else 2
    arm = 7 - inset
    bright = CUR_GOLD if frame == 0 else CUR_LIGHT

    def put_ix(x: int, y: int, value: int) -> None:
        if 0 <= x < 16 and 0 <= y < 16:
            img[y][x] = value

    def mirror_put(x: int, y: int, value: int) -> None:
        for mx, my in ((x, y), (15 - x, y), (x, 15 - y), (15 - x, 15 - y)):
            put_ix(mx, my, value)

    # Outer dark keyline, shifted one pixel up/left from the bright arm.
    for i in range(arm + 2):
        mirror_put(inset - 1, inset - 1 + i, CUR_DARK)
        mirror_put(inset - 1 + i, inset - 1, CUR_DARK)
    # Bright 2 px brackets.
    for thickness in range(2):
        for i in range(arm):
            mirror_put(inset + thickness, inset + i, bright)
            mirror_put(inset + i, inset + thickness, bright)
    # Inner dark keyline on the open side of each bracket.
    for i in range(arm):
        mirror_put(inset + 2, inset + i, CUR_DARK)
        mirror_put(inset + i, inset + 2, CUR_DARK)
    # Center marker alternates between two frames.
    if frame == 0:
        for x, y in ((7, 7), (8, 7), (7, 8), (8, 8)):
            put_ix(x, y, CUR_GOLD)
        put_ix(7, 7, CUR_LIGHT)
    else:
        for x, y in ((7, 7), (8, 7), (7, 8), (8, 8)):
            put_ix(x, y, CUR_TEAL)
        put_ix(7, 7, CUR_LIGHT)
        put_ix(8, 8, CUR_DARK)
    return img


def build_cursor() -> tuple[list[list[RGBA]], bytes, bytes]:
    storage_w, storage_h = 32, 16
    indices = [[CUR_TRANSPARENT for _ in range(storage_w)] for _ in range(storage_h)]
    for frame in range(2):
        frame_img = draw_cursor_frame(frame)
        for y in range(16):
            for x in range(16):
                indices[y][frame * 16 + x] = frame_img[y][x]

    row_bytes = storage_w // 2
    texels = bytearray(storage_w * storage_h // 2)
    for y in range(storage_h):
        for x in range(storage_w):
            value = indices[y][x] & 0x0F
            byte_index = y * row_bytes + x // 2
            if x % 2 == 0:
                texels[byte_index] |= value
            else:
                texels[byte_index] |= value << 4

    palette_entries = [cursor_color(i) if i <= CUR_TEAL else (0, 0, 0, 0) for i in range(16)]
    pal_bytes = bytes(channel for entry in palette_entries for channel in entry)
    rgba: list[list[RGBA]] = []
    for y in range(16):
        row_rgba = [cursor_color(indices[y][x]) for x in range(32)]
        rgba.append(row_rgba)
    assert len(texels) == 256
    assert len(pal_bytes) == 64
    return rgba, bytes(texels), pal_bytes


# ---------------------------------------------------------------------------
# Unit sprite sheets: 32x32 x 2 frames, RGBA5551, 64x32 storage
# ---------------------------------------------------------------------------

SHADOW = rgb("141a22")


def draw_rin(frame: int) -> list[list[RGBA]]:
    bob = 1 if frame == 1 else 0
    c = SpriteCanvas()
    outline = rgb("17202c")
    hood_dark = rgb("1a4e58")
    hood = rgb("23727a")
    hood_light = rgb("3a9a94")
    cape_dark = rgb("163f4a")
    tunic = rgb("d9d0b4")
    tunic_shadow = rgb("b0a684")
    vest = rgb("2a6670")
    gold = rgb("e6c25a")
    gold_light = rgb("fff0a8")
    pants = rgb("2c3a58")
    pants_light = rgb("3f5278")
    boots = rgb("5a3c2a")
    boots_light = rgb("805a3c")
    skin = rgb("f0c49a")
    skin_shadow = rgb("c8946e")
    hair = rgb("5a3a2a")
    eye = rgb("1a2230")
    blade = rgb("c6d4e0")
    blade_light = rgb("ffffff")
    blade_dark = rgb("8298ae")

    # ground shadow
    c.ellipse(16, 29.5, 6.5, 1.3, SHADOW)
    # flowing cape behind the body
    c.ellipse(8.5, 17 - bob, 4.0, 7.5, cape_dark)
    c.ellipse(8.5, 15 - bob, 3.0, 6.0, hood_dark)
    c.ellipse(8.0, 13 - bob, 1.8, 3.5, hood)
    if frame == 0:
        c.put(6, 23, hood)
        c.put(5, 22, cape_dark)
    else:
        c.put(5, 22, hood_light)
        c.put(4, 21, hood_dark)
        c.put(6, 23, cape_dark)

    # legs and boots
    c.rect(13, 20, 3, 7, pants)
    c.rect(17, 20, 3, 7, pants)
    c.rect(13, 20, 3, 2, pants_light)
    c.rect(17, 20, 3, 2, pants_light)
    c.rect(12, 26, 5, 4, boots)
    c.rect(12, 26, 5, 1, boots_light)
    c.rect(17, 26, 5, 4, boots)
    c.rect(17, 26, 5, 1, boots_light)

    # torso: tunic with teal vest
    c.rect(12, 13 - bob, 8, 7, tunic)
    c.rect(12, 18 - bob, 8, 2, tunic_shadow)
    c.rect(13, 13 - bob, 6, 6, vest)
    c.rect(14, 14 - bob, 2, 4, hood)
    c.rect(18, 14 - bob, 1, 5, hood_dark)
    c.rect(12, 19 - bob, 8, 2, gold)
    c.rect(16, 19 - bob, 2, 2, gold_light)

    # left arm on hip
    c.rect(10, 15 - bob, 2, 4, tunic)
    c.put(10, 19 - bob, skin)
    c.put(11, 19 - bob, skin_shadow)

    # right arm holding the sabre
    c.rect(19, 14 - bob, 3, 2, tunic)
    c.put(22, 15 - bob, skin)
    c.put(23, 14 - bob, skin)
    # sabre
    c.line(24, 13 - bob, 25, 5 - bob, blade)
    c.line(25, 13 - bob, 26, 6 - bob, blade_light)
    c.put(25, 4 - bob, blade_light)
    c.rect(22, 14 - bob, 4, 2, gold)
    c.put(22, 14 - bob, gold_light)
    if frame == 1:
        c.put(26, 7 - bob, blade_light)
    c.put(24, 12 - bob, blade_dark)

    # head: hood, face, hair fringe
    c.rect(14, 12 - bob, 4, 2, skin_shadow)
    c.ellipse(16, 8.5 - bob, 4.4, 4.4, hood_dark)
    c.ellipse(15.6, 8.0 - bob, 3.8, 3.8, hood)
    c.ellipse(15.8, 7.0 - bob, 2.4, 1.6, hood_light)
    c.ellipse(17.2, 9.8 - bob, 2.4, 2.3, skin)
    c.rect(15, 8 - bob, 2, 2, hair)
    c.put(17, 9 - bob, eye)
    c.put(19, 9 - bob, eye)
    c.put(18, 11 - bob, skin_shadow)
    c.put(19, 10 - bob, skin_shadow)
    # scarf around the neck and trailing left
    c.rect(13, 12 - bob, 6, 2, gold)
    c.put(12, 13 - bob, gold_light)
    c.put(11, 14 - bob, gold)
    c.put(10, 15 - bob, gold)

    c.outline(outline)
    return c.to_rgba()


def draw_toma(frame: int) -> list[list[RGBA]]:
    bob = 1 if frame == 1 else 0
    c = SpriteCanvas()
    outline = rgb("1c1820")
    copper_dark = rgb("6b3a26")
    copper = rgb("b55d32")
    copper_light = rgb("e58a4a")
    steel_dark = rgb("5a6672")
    steel = rgb("8e9aa4")
    steel_light = rgb("d2dce2")
    skin = rgb("e8b88c")
    skin_shadow = rgb("b98662")
    beard = rgb("4a2e22")
    belt = rgb("3a2e2c")
    gold = rgb("f0c75e")
    eye = rgb("1c1820")

    c.ellipse(16, 29.5, 9.0, 1.5, SHADOW)

    # legs and armoured boots
    c.rect(11, 21, 4, 6, steel_dark)
    c.rect(17, 21, 4, 6, steel_dark)
    c.rect(11, 21, 4, 3, steel)
    c.rect(17, 21, 4, 3, steel)
    c.rect(10, 26, 6, 4, steel_dark)
    c.rect(10, 26, 6, 1, steel_light)
    c.rect(17, 26, 6, 4, steel_dark)
    c.rect(17, 26, 6, 1, steel_light)

    # torso: copper plate over steel breastplate
    c.rect(11, 13 - bob, 10, 8, copper_dark)
    c.rect(12, 13 - bob, 8, 7, copper)
    c.rect(13, 14 - bob, 6, 5, steel)
    c.rect(14, 14 - bob, 2, 4, steel_light)
    c.rect(18, 14 - bob, 1, 4, steel_dark)
    c.rect(11, 20 - bob, 10, 2, belt)
    c.put(16, 20 - bob, gold)
    c.put(15, 20 - bob, gold)

    # big pauldrons
    c.ellipse(10, 14 - bob, 3.2, 3.0, copper_dark)
    c.ellipse(10, 13 - bob, 2.3, 2.1, copper_light)
    c.ellipse(22, 14 - bob, 3.2, 3.0, copper_dark)
    c.ellipse(22, 13 - bob, 2.3, 2.1, copper)

    # head: steel helm, nose guard, beard
    c.rect(14, 11 - bob, 4, 2, skin_shadow)
    c.ellipse(16, 8.2 - bob, 4.3, 4.3, steel_dark)
    c.ellipse(16, 7.4 - bob, 3.6, 3.3, steel)
    c.ellipse(15.5, 6.3 - bob, 2.2, 1.5, steel_light)
    c.rect(13, 9 - bob, 7, 3, skin)
    c.rect(13, 11 - bob, 7, 3, skin)
    c.rect(14, 12 - bob, 6, 3, beard)
    c.put(15, 12 - bob, beard)
    c.put(19, 12 - bob, beard)
    c.rect(15, 8 - bob, 2, 5, steel_dark)
    c.put(14, 10 - bob, eye)
    c.put(18, 10 - bob, eye)
    c.put(18, 11 - bob, skin_shadow)
    # copper crest
    c.ellipse(16, 4 - bob, 3.2, 2.2, copper)
    c.put(14, 3 - bob, copper_light)
    c.put(15, 2 - bob, copper_light)
    c.put(13, 4 - bob, copper_dark)
    c.put(18, 3 - bob, copper_light)

    # left gauntlet
    c.rect(8, 16 - bob, 3, 4, copper_dark)
    c.put(8, 17 - bob, copper_light)
    c.put(8, 20 - bob, skin_shadow)

    # large round shield (weapon side, viewer right)
    shield_x = 24
    shield_y = 19
    c.ellipse(shield_x, shield_y, 4.3, 7.2, copper_dark)
    c.ellipse(shield_x, shield_y, 3.4, 6.2, steel)
    c.ellipse(shield_x - 1, shield_y - 2, 1.8, 3.4, steel_light)
    c.rect(shield_x - 1, shield_y - 2, 2, 5, copper)
    c.put(shield_x, shield_y, gold)
    c.put(shield_x, shield_y - 3, steel_dark)
    c.put(shield_x, shield_y + 2, steel_dark)
    if frame == 1:
        c.put(22, 15, steel_light)
        c.put(23, 14, steel_light)

    c.outline(outline)
    return c.to_rgba()


def draw_raider(frame: int) -> list[list[RGBA]]:
    bob = 1 if frame == 1 else 0
    c = SpriteCanvas()
    outline = rgb("140f18")
    cloak_dark = rgb("261a34")
    cloak = rgb("3a2850")
    cloak_light = rgb("563a72")
    leather = rgb("3a2c34")
    leather_light = rgb("584450")
    iron_dark = rgb("343744")
    iron = rgb("5a5f6e")
    iron_light = rgb("9098a8")
    boots = rgb("211c28")
    crimson = rgb("b23a48")
    crimson_light = rgb("de5a62")
    void_face = rgb("100c16")
    eye = rgb("ff7a5c")
    wood = rgb("6a4a30")
    wood_light = rgb("9a6e44")
    skin = rgb("b9aab8")

    c.ellipse(16, 29.5, 8.0, 1.4, SHADOW)

    # legs
    c.rect(12, 21, 4, 6, cloak_dark)
    c.rect(18, 21, 4, 6, cloak_dark)
    c.rect(12, 21, 4, 3, iron_dark)
    c.rect(18, 21, 4, 3, iron_dark)
    c.rect(11, 26, 5, 4, boots)
    c.rect(11, 26, 5, 1, iron)
    c.rect(18, 26, 5, 4, boots)
    c.rect(18, 26, 5, 1, iron)

    # tattered cloak trailing behind (right side)
    c.ellipse(22, 17 - bob, 3.8, 7.6, cloak_dark)
    c.ellipse(22, 15.5 - bob, 2.8, 6.0, cloak)
    c.ellipse(22.4, 13 - bob, 1.5, 3.0, cloak_light)
    tail = [(21, 23), (23, 24), (24, 22), (25, 23), (22, 25), (20, 25)]
    for index, (x, y) in enumerate(tail):
        c.put(x + (1 if frame == 1 and index in (1, 3) else 0), y - bob, cloak_dark if index % 2 else cloak)

    # torso and ragged cloak edges
    c.rect(12, 13 - bob, 9, 8, leather)
    c.rect(13, 14 - bob, 7, 5, iron_dark)
    c.rect(14, 14 - bob, 3, 2, iron)
    c.rect(18, 15 - bob, 2, 4, iron_dark)
    c.rect(12, 20 - bob, 9, 2, boots)
    c.put(16, 20 - bob, crimson)
    c.put(21, 13 - bob, cloak)
    c.put(22, 14 - bob, cloak_dark)
    c.put(10, 16 - bob, cloak_dark)
    c.put(11, 14 - bob, iron_light)

    # hood with a dark void and two glowing eyes
    c.ellipse(16, 8 - bob, 5.0, 5.0, cloak)
    c.ellipse(15.8, 8.3 - bob, 3.8, 3.8, cloak_dark)
    c.ellipse(14.8, 9.0 - bob, 2.6, 2.8, void_face)
    c.rect(12, 3 - bob, 2, 3, cloak_light)
    c.put(17, 4 - bob, cloak_dark)
    c.put(18, 3 - bob, cloak)
    c.put(13, 9 - bob, eye)
    c.put(15, 9 - bob, eye)
    c.put(12, 10 - bob, crimson)
    c.put(13, 11 - bob, crimson_light)

    # shoulder spikes
    c.put(10, 12 - bob, iron)
    c.put(9, 11 - bob, iron_light)
    c.rect(20, 12 - bob, 3, 2, iron_dark)
    c.put(23, 11 - bob, iron_light)

    # arm raised, holding a notched maul
    c.line(9, 15 - bob, 7, 6 - bob, wood, thick=2)
    c.line(10, 15 - bob, 8, 6 - bob, wood_light)
    c.rect(9, 14 - bob, 2, 2, iron_light)
    c.rect(3, 4 - bob, 7, 4, iron_dark)
    c.rect(4, 5 - bob, 5, 2, iron)
    c.rect(4, 5 - bob, 2, 1, iron_light)
    c.put(2, 6 - bob, iron_light)
    c.put(10, 6 - bob, iron)
    c.put(5, 8 - bob, iron_light)
    if frame == 1:
        c.put(5, 5 - bob, iron_light)
        c.put(6, 5 - bob, iron_light)
        c.put(17, 12 - bob, crimson_light)

    c.outline(outline)
    return c.to_rgba()


def draw_archer(frame: int) -> list[list[RGBA]]:
    bob = 1 if frame == 1 else 0
    c = SpriteCanvas()
    outline = rgb("101a18")
    cloak_dark = rgb("1d3a34")
    cloak = rgb("2c5a4c")
    cloak_light = rgb("4e8a74")
    cloak_hi = rgb("78b096")
    leather = rgb("5e4230")
    leather_light = rgb("8a6440")
    boots = rgb("282a26")
    skin = rgb("d8c2a8")
    skin_shadow = rgb("aa8e74")
    hair = rgb("3a2a22")
    eye = rgb("141c20")
    feather = rgb("c94f5a")
    feather_light = rgb("f07a7a")
    wood = rgb("8a643c")
    wood_light = rgb("c89a58")
    string = rgb("e8e2d0")
    arrow = rgb("cfd8dc")
    gold = rgb("e8c05a")

    c.ellipse(16, 29.5, 7.0, 1.3, SHADOW)

    # legs and boots
    c.rect(13, 21, 3, 6, leather)
    c.rect(17, 21, 3, 6, leather)
    c.rect(13, 21, 3, 2, leather_light)
    c.rect(17, 21, 3, 2, leather_light)
    c.rect(12, 26, 5, 4, boots)
    c.rect(12, 26, 5, 1, leather)
    c.rect(17, 26, 5, 4, boots)
    c.rect(17, 26, 5, 1, leather)

    # cloak trailing to the right
    c.ellipse(21, 17 - bob, 3.4, 7.5, cloak_dark)
    c.ellipse(21, 16 - bob, 2.5, 5.8, cloak)
    c.ellipse(21.4, 13.5 - bob, 1.2, 2.8, cloak_light)
    tail = [(20, 24), (22, 25), (23, 23), (24, 22)]
    for index, (x, y) in enumerate(tail):
        c.put(x + (1 if frame == 1 and index in (1, 3) else 0), y - bob, cloak if index % 2 else cloak_dark)

    # body
    c.rect(12, 13 - bob, 8, 8, cloak)
    c.rect(14, 14 - bob, 4, 6, leather)
    c.rect(15, 15 - bob, 1, 4, leather_light)
    c.rect(12, 20 - bob, 9, 2, leather)
    c.put(16, 20 - bob, gold)
    c.put(21, 16 - bob, cloak_dark)
    c.put(22, 18 - bob, cloak_dark)

    # hood, face, hair
    c.ellipse(16, 8 - bob, 4.6, 4.6, cloak_dark)
    c.ellipse(15.6, 7.6 - bob, 4.0, 4.0, cloak)
    c.ellipse(15.0, 9.0 - bob, 2.8, 2.9, cloak_dark)
    c.ellipse(14.4, 9.4 - bob, 2.1, 2.3, skin)
    c.rect(12, 7 - bob, 2, 3, hair)
    c.put(13, 8 - bob, hair)
    c.put(13, 9 - bob, eye)
    c.put(15, 9 - bob, eye)
    c.put(14, 11 - bob, skin_shadow)
    c.ellipse(15.4, 5.8 - bob, 1.6, 1.0, cloak_light)
    c.put(15, 4 - bob, cloak_hi)

    # feather in the hood
    c.line(18, 6 - bob, 22, 2 - bob, feather)
    c.line(19, 6 - bob, 23, 3 - bob, feather_light)
    c.put(21, 2 - bob, feather)
    c.put(22, 1 - bob, feather_light)

    # tall recurve bow in front (left side)
    bow_points = [(10, 6), (8, 8), (7, 11), (6, 14), (6, 17), (7, 20), (8, 22), (10, 24)]
    for i in range(len(bow_points) - 1):
        x0, y0 = bow_points[i]
        x1, y1 = bow_points[i + 1]
        c.line(x0, y0 - bob, x1, y1 - bob, wood, thick=2)
    c.line(9, 7 - bob, 7, 12 - bob, wood_light)
    c.line(7, 12 - bob, 7, 19 - bob, wood_light, thick=2)
    c.line(9, 23 - bob, 7, 19 - bob, wood)
    # bow string
    c.line(11, 6 - bob, 11, 24 - bob, string)
    # nocked arrow
    c.line(11, 15 - bob, 20, 15 - bob, wood_light)
    c.put(10, 15 - bob, arrow)
    c.put(9, 15 - bob, arrow)
    c.put(20, 14 - bob, feather)
    c.put(20, 16 - bob, feather)
    c.put(21, 15 - bob, feather_light)
    # hands
    c.rect(11, 14 - bob, 2, 2, skin)
    c.put(12, 16 - bob, skin_shadow)
    c.put(19, 14 - bob, skin_shadow)
    if frame == 1:
        c.put(10, 14 - bob, arrow)
        c.put(8, 10 - bob, wood_light)
        c.put(22, 16 - bob, cloak_light)

    c.outline(outline)
    return c.to_rgba()


def assemble_sheet(frames: list[list[list[RGBA]]]) -> list[list[RGBA]]:
    sheet_w, sheet_h = 64, 32
    sheet = [[(0, 0, 0, 0) for _ in range(sheet_w)] for _ in range(sheet_h)]
    for frame_index, frame in enumerate(frames):
        for y in range(32):
            for x in range(32):
                sheet[y][frame_index * 32 + x] = frame[y][x]
    return sheet


def encode_rgba5551(image: list[list[RGBA]]) -> bytes:
    height = len(image)
    width = len(image[0])
    out = bytearray(width * height * 2)
    offset = 0
    for y in range(height):
        for x in range(width):
            r, g, b, a = image[y][x]
            r5 = (r * 31 + 127) // 255
            g5 = (g * 31 + 127) // 255
            b5 = (b * 31 + 127) // 255
            alpha_bit = 1 if a >= 128 else 0
            value = (alpha_bit << 15) | (b5 << 10) | (g5 << 5) | r5
            out[offset] = value & 0xFF
            out[offset + 1] = (value >> 8) & 0xFF
            offset += 2
    return bytes(out)


def build_units() -> dict[str, tuple[list[list[RGBA]], bytes]]:
    builders = {
        "rin": (lambda f: draw_rin(f)),
        "toma": (lambda f: draw_toma(f)),
        "raider": (lambda f: draw_raider(f)),
        "archer": (lambda f: draw_archer(f)),
    }
    result: dict[str, tuple[list[list[RGBA]], bytes]] = {}
    for name, builder in builders.items():
        frames = [builder(0), builder(1)]
        sheet = assemble_sheet(frames)
        data = encode_rgba5551(sheet)
        assert len(data) == 64 * 32 * 2, (name, len(data))
        result[name] = (sheet, data)
    return result


# ---------------------------------------------------------------------------
# Preview PNG (stdlib only)
# ---------------------------------------------------------------------------

def write_png(path: Path, width: int, height: int, pixels: list[list[RGB]]) -> None:
    raw = bytearray()
    for row in pixels:
        raw.append(0)
        for r, g, b in row:
            raw.extend((r, g, b))

    def chunk(kind: bytes, payload: bytes) -> bytes:
        return (struct.pack(">I", len(payload)) + kind + payload +
                struct.pack(">I", zlib.crc32(kind + payload) & 0xFFFFFFFF))

    png = b"\x89PNG\r\n\x1a\n"
    png += chunk(b"IHDR", struct.pack(">IIBBBBB", width, height, 8, 2, 0, 0, 0))
    png += chunk(b"IDAT", zlib.compress(bytes(raw), 9))
    png += chunk(b"IEND", b"")
    path.parent.mkdir(parents=True, exist_ok=True)
    path.write_bytes(png)


def blit_rgba(canvas: list[list[RGB]], rgba: list[list[RGBA]], x0: int, y0: int,
              scale: int) -> None:
    height = len(rgba)
    width = len(rgba[0])
    for y in range(height):
        for x in range(width):
            r, g, b, a = rgba[y][x]
            if a == 0:
                continue
            for sy in range(scale):
                for sx in range(scale):
                    px = x0 + x * scale + sx
                    py = y0 + y * scale + sy
                    if 0 <= py < len(canvas) and 0 <= px < len(canvas[0]):
                        if a < 255:
                            br, bg, bb = canvas[py][px]
                            r = (r * a + br * (255 - a)) // 255
                            g = (g * a + bg * (255 - a)) // 255
                            b = (b * a + bb * (255 - a)) // 255
                        canvas[py][px] = (r, g, b)


def make_preview(tiles_rgba, font_rgba, cursor_rgba, units_rgba, path: Path) -> None:
    width, height = 1000, 420
    bg = rgb("141822")
    canvas = blank(width, height, bg)
    # section backgrounds
    for y in range(8, 110):
        for x in range(8, 1000):
            canvas[y][x] = rgb("263448")
    for y in range(120, 405):
        for x in range(8, 1000):
            canvas[y][x] = rgb("1c2432")
    x = 16
    for name in ("rin", "toma", "raider", "archer"):
        blit_rgba(canvas, units_rgba[name], x, 12, 3)
        x += 64 * 3 + 16
    blit_rgba(canvas, tiles_rgba, 16, 130, 5)
    blit_rgba(canvas, font_rgba, 370, 130, 3)
    blit_rgba(canvas, cursor_rgba, 790, 130, 6)
    # Cursor on a tile background for contrast.
    for y in range(250, 370):
        for x in range(790, 930):
            canvas[y][x] = GRASS
    blit_rgba(canvas, cursor_rgba, 798, 266, 6)
    write_png(path, width, height, canvas)


# ---------------------------------------------------------------------------
# C output
# ---------------------------------------------------------------------------

def c_array(name: str, data: bytes) -> str:
    lines = [f"static const uint8_t {name}[{len(data)}] = {{"]
    for i in range(0, len(data), 12):
        chunk = ", ".join(f"0x{b:02x}" for b in data[i:i + 12])
        lines.append(f"    {chunk},")
    lines.append("};")
    return "\n".join(lines)


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--preview", type=Path, default=None,
                        help="optional PNG contact sheet path")
    args = parser.parse_args()

    tiles_rgba, _, tiles_tex, tiles_pal = build_tileset()
    font_rgba, font_tex, font_pal = build_font()
    cursor_rgba, cursor_tex, cursor_pal = build_cursor()
    units = build_units()

    if args.preview is not None:
        make_preview(tiles_rgba, font_rgba, cursor_rgba,
                     {name: value[0] for name, value in units.items()}, args.preview)

    header = """/* Generated by tools/scripts/gen_m1_placeholder.py. Do not edit by hand. */
#ifndef DEMO_ASSETS_H
#define DEMO_ASSETS_H

#include <stdint.h>

typedef struct {
    const uint8_t *texels;
    uint32_t texel_bytes;
    const uint8_t *palette;
    uint32_t palette_bytes;
} demo_blob;

extern const demo_blob demo_blob_tileset;
extern const demo_blob demo_blob_font;
extern const demo_blob demo_blob_cursor;
extern const demo_blob demo_blob_unit_rin;
extern const demo_blob demo_blob_unit_toma;
extern const demo_blob demo_blob_unit_raider;
extern const demo_blob demo_blob_unit_archer;

#endif
"""
    parts = [
        "/* Generated by tools/scripts/gen_m1_placeholder.py. Do not edit by hand. */",
        '#include "demo_assets.h"',
        "",
        "#include <stddef.h>",
        "",
        c_array("tiles_texels", tiles_tex),
        c_array("tiles_palette", tiles_pal),
        c_array("font_texels", font_tex),
        c_array("font_palette", font_pal),
        c_array("cursor_texels", cursor_tex),
        c_array("cursor_palette", cursor_pal),
    ]
    for name in ("rin", "toma", "raider", "archer"):
        parts.append(c_array(f"unit_{name}_texels", units[name][1]))
    parts += [
        "",
        "const demo_blob demo_blob_tileset = { tiles_texels, sizeof(tiles_texels), tiles_palette, sizeof(tiles_palette) };",
        "const demo_blob demo_blob_font = { font_texels, sizeof(font_texels), font_palette, sizeof(font_palette) };",
        "const demo_blob demo_blob_cursor = { cursor_texels, sizeof(cursor_texels), cursor_palette, sizeof(cursor_palette) };",
    ]
    for name in ("rin", "toma", "raider", "archer"):
        parts.append(f"const demo_blob demo_blob_unit_{name} = {{ unit_{name}_texels, sizeof(unit_{name}_texels), NULL, 0u }};")
    parts.append("")

    source_path = ROOT / "game" / "src" / "demo_assets.c"
    header_path = ROOT / "game" / "include" / "demo_assets.h"
    source_path.parent.mkdir(parents=True, exist_ok=True)
    source_path.write_text("\n".join(parts), encoding="utf-8")
    header_path.parent.mkdir(parents=True, exist_ok=True)
    header_path.write_text(header, encoding="utf-8")
    print(f"wrote {source_path.relative_to(ROOT)}")
    print(f"wrote {header_path.relative_to(ROOT)}")
    print(f"tiles t8 {len(tiles_tex)}B + palette {len(tiles_pal)}B")
    print(f"font t4 {len(font_tex)}B + palette {len(font_pal)}B")
    print(f"cursor t4 {len(cursor_tex)}B + palette {len(cursor_pal)}B")
    for name, (_, data) in units.items():
        print(f"unit {name} rgba5551 {len(data)}B")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
