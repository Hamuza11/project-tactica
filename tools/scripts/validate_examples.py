#!/usr/bin/env python3
"""Validate the Project Tactica JSON specification examples.

This checks structure, references, map geometry and format rules described in
docs/03-asset-format.md and docs/05-content-format.md. It does not check that
generated texture.bin / palette.bin files exist, because the examples contain
metadata only. The converter and runtime loader check the binary files.

Usage:
  python3 tools/scripts/validate_examples.py [PROJECT_ROOT]
"""
from __future__ import annotations

import argparse
import json
import re
import sys
from pathlib import Path, PurePosixPath

ID_RE = re.compile(r"^[a-z][a-z0-9_]{0,31}$")
STAT_KEYS = ("hp", "strength", "magic", "skill", "speed", "luck",
             "defense", "resistance", "movement")
GROWTH_KEYS = STAT_KEYS[:-1]
MOVEMENT_TYPES = ("foot", "heavy", "cavalry", "flyer")
TEAMS = ("player", "enemy")
DAMAGE_TYPES = ("physical", "magic")
CONTENT_KINDS = ("unit", "class", "weapon", "item", "terrain", "map",
                 "dialogue", "animation")
ASSET_TYPES = ("spritesheet", "tileset", "image", "font")
TEXTURE_FORMATS = ("RGBA8888", "RGBA5551", "RGBA4444", "T8", "T4")


def is_int(value: object) -> bool:
    return isinstance(value, int) and not isinstance(value, bool)


def is_printable_ascii(value: object, min_len: int = 1, max_len: int = 1000) -> bool:
    return (
        isinstance(value, str)
        and min_len <= len(value) <= max_len
        and all(0x20 <= ord(ch) <= 0x7E for ch in value)
    )


def _no_duplicate_keys(pairs):
    result = {}
    for key, value in pairs:
        if key in result:
            raise ValueError(f"duplicate JSON key '{key}'")
        result[key] = value
    return result


class Validator:
    def __init__(self, root: Path) -> None:
        self.root = root
        self.errors: list[str] = []
        self.assets: dict[str, dict] = {}
        self.asset_info: dict[str, dict] = {}
        self.by_kind: dict[str, dict[str, dict]] = {kind: {} for kind in CONTENT_KINDS}
        self.all_defs: dict[str, dict] = {}
        self.counts = {"assets": 0, "definitions": 0, "animations": 0}

    # ------------------------------------------------------------------ utils
    def err(self, where: str, message: str) -> None:
        self.errors.append(f"{where}: {message}")

    def rel(self, path: Path) -> str:
        try:
            return str(path.relative_to(self.root))
        except ValueError:
            return str(path)

    def load_json(self, path: Path):
        label = self.rel(path)
        try:
            text = path.read_text(encoding="utf-8")
        except FileNotFoundError:
            self.err(label, "file not found")
            return None
        except OSError as exc:
            self.err(label, f"cannot read file: {exc}")
            return None
        except UnicodeDecodeError as exc:
            self.err(label, f"not valid UTF-8: {exc}")
            return None
        try:
            return json.loads(text, object_pairs_hook=_no_duplicate_keys)
        except json.JSONDecodeError as exc:
            self.err(f"{label}:{exc.lineno}:{exc.colno}", f"invalid JSON: {exc.msg}")
        except ValueError as exc:
            self.err(label, f"invalid JSON: {exc}")
        return None

    def check_keys(self, obj: object, required, optional, where: str) -> bool:
        if not isinstance(obj, dict):
            self.err(where, "must be a JSON object")
            return False
        ok = True
        for key in required:
            if key not in obj:
                self.err(where, f"missing required field '{key}'")
                ok = False
        allowed = set(required) | set(optional)
        for key in obj:
            if key not in allowed:
                self.err(where, f"unknown field '{key}'")
                ok = False
        return ok

    def check_int(self, value: object, where: str, lo=None, hi=None) -> bool:
        if not is_int(value):
            self.err(where, f"must be an integer, got {value!r}")
            return False
        if lo is not None and value < lo:
            self.err(where, f"must be >= {lo}, got {value}")
            return False
        if hi is not None and value > hi:
            self.err(where, f"must be <= {hi}, got {value}")
            return False
        return True

    def check_id(self, value: object, where: str) -> bool:
        if not isinstance(value, str) or not ID_RE.fullmatch(value):
            self.err(where, f"must match {ID_RE.pattern}, got {value!r}")
            return False
        return True

    def check_text(self, value: object, where: str, lo: int, hi: int) -> bool:
        if not is_printable_ascii(value, lo, hi):
            self.err(where, f"must be printable ASCII text of {lo}..{hi} characters")
            return False
        return True

    def check_rel_path(self, value: object, where: str) -> bool:
        if not isinstance(value, str) or not value:
            self.err(where, "must be a non-empty relative path")
            return False
        if "\\" in value:
            self.err(where, "use '/' in paths")
            return False
        p = PurePosixPath(value)
        if p.is_absolute() or any(part in ("", ".", "..") for part in value.split("/")):
            self.err(where, f"must be a clean relative path without '.' or '..': {value!r}")
            return False
        return True

    def ref_asset(self, asset_id: object, where: str, expected_types=None):
        if not isinstance(asset_id, str) or asset_id not in self.assets:
            self.err(where, f"unknown asset {asset_id!r}")
            return None
        info = self.asset_info.get(asset_id)
        if expected_types is not None and info is not None:
            if info.get("type") not in expected_types:
                self.err(where, f"asset '{asset_id}' has type '{info.get('type')}', "
                                f"expected {' or '.join(expected_types)}")
        return self.assets.get(asset_id)

    def ref_def(self, def_id: object, kind: str, where: str):
        if not isinstance(def_id, str) or def_id not in self.by_kind[kind]:
            self.err(where, f"unknown {kind} {def_id!r}")
            return None
        return self.by_kind[kind][def_id]

    # ----------------------------------------------------------------- assets
    def validate_texture(self, tex: object, where: str):
        req = ("format", "width", "height", "storage_width", "storage_height",
               "row_bytes", "data_file", "data_bytes", "swizzled")
        if not self.check_keys(tex, req, ("palette",), where):
            return None
        fmt = tex["format"]
        if fmt not in TEXTURE_FORMATS:
            self.err(f"{where}.format", f"must be one of {', '.join(TEXTURE_FORMATS)}")
            return None
        ok = True
        for key in ("width", "height"):
            ok &= self.check_int(tex[key], f"{where}.{key}", 1, 512)
        for key in ("storage_width", "storage_height"):
            ok &= self.check_int(tex[key], f"{where}.{key}", 16, 512)
            if is_int(tex[key]) and (tex[key] & (tex[key] - 1)) != 0:
                self.err(f"{where}.{key}", "must be a power of two")
                ok = False
        if fmt == "T4" and is_int(tex["storage_width"]) and tex["storage_width"] < 32:
            self.err(f"{where}.storage_width", "T4 needs storage_width >= 32 (16-byte rows)")
            ok = False
        if not ok:
            return None
        width, height = tex["width"], tex["height"]
        sw, sh = tex["storage_width"], tex["storage_height"]
        if width > sw or height > sh:
            self.err(where, "content width/height must fit inside storage_width/storage_height")
            ok = False
        if fmt == "T4":
            expected_row = sw // 2
            indexed, entries = True, 16
        elif fmt == "T8":
            expected_row = sw
            indexed, entries = True, 256
        elif fmt == "RGBA8888":
            expected_row = sw * 4
            indexed, entries = False, 0
        else:
            expected_row = sw * 2
            indexed, entries = False, 0
        if tex["row_bytes"] != expected_row:
            self.err(f"{where}.row_bytes", f"must be {expected_row} for {fmt} at storage width {sw}")
            ok = False
        if expected_row % 16 != 0:
            self.err(f"{where}.row_bytes", "row stride must be a multiple of 16 bytes")
            ok = False
        if tex["data_file"] != "texture.bin":
            self.err(f"{where}.data_file", "v1 requires 'texture.bin'")
            ok = False
        if tex["data_bytes"] != expected_row * sh:
            self.err(f"{where}.data_bytes",
                     f"must be {expected_row * sh} (row_bytes * storage_height)")
            ok = False
        if tex["swizzled"] is not False:
            self.err(f"{where}.swizzled", "v1 supports only false (linear texture data)")

        palette = tex.get("palette")
        if indexed:
            if palette is None:
                self.err(where, f"{fmt} requires a 'palette' object")
                ok = False
            else:
                pwhere = f"{where}.palette"
                if self.check_keys(palette, ("format", "entries", "data_file", "data_bytes"), (), pwhere):
                    if palette["format"] != "RGBA8888":
                        self.err(f"{pwhere}.format", "v1 requires 'RGBA8888'")
                        ok = False
                    if palette["entries"] != entries:
                        self.err(f"{pwhere}.entries", f"must be {entries} for {fmt}")
                        ok = False
                    if palette["data_file"] != "palette.bin":
                        self.err(f"{pwhere}.data_file", "v1 requires 'palette.bin'")
                        ok = False
                    if palette["data_bytes"] != entries * 4:
                        self.err(f"{pwhere}.data_bytes", f"must be {entries * 4}")
                        ok = False
        elif palette is not None:
            self.err(where, "palette is allowed only for T4 and T8 textures")
            ok = False
        return {"format": fmt, "width": width, "height": height, "indexed": indexed,
                "entries": entries, "ok": ok}

    def validate_transparency(self, trans: object, fmt: str, entries: int, where: str):
        if not isinstance(trans, dict) or "mode" not in trans:
            self.err(where, "must be an object with a 'mode'")
            return
        mode = trans["mode"]
        if fmt in ("RGBA8888", "RGBA4444"):
            self.check_keys(trans, ("mode",), (), where)
            if mode != "alpha":
                self.err(f"{where}.mode", "must be 'alpha' for RGBA8888/RGBA4444")
        elif fmt == "RGBA5551":
            self.check_keys(trans, ("mode",), (), where)
            if mode != "binary_alpha":
                self.err(f"{where}.mode", "must be 'binary_alpha' for RGBA5551")
        else:  # T4/T8
            if mode == "palette_index":
                if self.check_keys(trans, ("mode", "index"), (), where):
                    self.check_int(trans["index"], f"{where}.index", 0, entries - 1)
            elif mode == "none":
                self.check_keys(trans, ("mode",), (), where)
            else:
                self.err(f"{where}.mode", "must be 'palette_index' or 'none' for indexed textures")

    def validate_frames(self, frames: object, info: dict, asset_type: str, where: str):
        if not isinstance(frames, list):
            self.err(where, "must be an array")
            return
        if not frames:
            self.err(where, "must contain at least one frame")
            return
        width, height = info["width"], info["height"]
        first_size = None
        for index, frame in enumerate(frames):
            fwhere = f"{where}[{index}]"
            if not self.check_keys(frame, ("x", "y", "w", "h"), ("offset",), fwhere):
                continue
            coords_ok = True
            for key in ("x", "y", "w", "h"):
                coords_ok &= self.check_int(frame[key], f"{fwhere}.{key}", 0, 512)
            if not coords_ok:
                continue
            if frame["w"] == 0 or frame["h"] == 0:
                self.err(fwhere, "frame width and height must be positive")
                continue
            if frame["x"] + frame["w"] > width or frame["y"] + frame["h"] > height:
                self.err(fwhere, "frame rectangle leaves the content area")
            if "offset" in frame:
                off = frame["offset"]
                if self.check_keys(off, ("x", "y"), (), f"{fwhere}.offset"):
                    self.check_int(off["x"], f"{fwhere}.offset.x", -512, 512)
                    self.check_int(off["y"], f"{fwhere}.offset.y", -512, 512)
            if asset_type == "tileset":
                size = (frame["w"], frame["h"])
                if first_size is None:
                    first_size = size
                elif size != first_size:
                    self.err(fwhere, "all tileset frames must have the same width and height")
        if asset_type == "image" and len(frames) != 1:
            self.err(where, "an image asset must have exactly one frame")
        if asset_type == "image" and len(frames) == 1 and isinstance(frames[0], dict):
            f = frames[0]
            if (f.get("x"), f.get("y"), f.get("w"), f.get("h")) != (0, 0, width, height):
                self.err(where, "the image frame must cover the full content area")

    def validate_font(self, font: object, info: dict, where: str):
        keys = ("first_codepoint", "glyph_count", "columns", "cell_width",
                "cell_height", "advance", "line_height")
        if not self.check_keys(font, keys, (), where):
            return
        if font["first_codepoint"] != 32:
            self.err(f"{where}.first_codepoint", "v1 fonts cover ASCII 32..126 and start at 32")
        if font["glyph_count"] != 95:
            self.err(f"{where}.glyph_count", "v1 fonts must have 95 glyphs (ASCII 32..126)")
        self.check_int(font["columns"], f"{where}.columns", 1, 32)
        self.check_int(font["cell_width"], f"{where}.cell_width", 4, 32)
        self.check_int(font["cell_height"], f"{where}.cell_height", 4, 32)
        self.check_int(font["advance"], f"{where}.advance", 4, 32)
        self.check_int(font["line_height"], f"{where}.line_height", 6, 40)
        if all(is_int(font[k]) for k in ("columns", "glyph_count", "cell_width", "cell_height")):
            rows = (font["glyph_count"] + font["columns"] - 1) // font["columns"]
            if font["columns"] * font["cell_width"] > info["width"]:
                self.err(where, "glyph columns do not fit inside texture.width")
            if rows * font["cell_height"] > info["height"]:
                self.err(where, "glyph rows do not fit inside texture.height")

    def validate_asset(self, meta: object, expected_id: str, where: str):
        if not isinstance(meta, dict):
            self.err(where, "asset metadata must be a JSON object")
            return
        asset_type = meta.get("type")
        origin_allowed = asset_type in ("spritesheet", "image")
        required = ["format_version", "id", "type", "texture", "transparency", "animations"]
        optional: list[str] = []
        if asset_type == "font":
            required.append("font")
        else:
            required.append("frames")
            if origin_allowed:
                optional.append("origin")
        self.check_keys(meta, required, optional, where)
        if meta.get("format_version") != 1:
            self.err(f"{where}.format_version", "must be 1")
        if meta.get("id") != expected_id:
            self.err(f"{where}.id", f"must match manifest id '{expected_id}'")
        if asset_type not in ASSET_TYPES:
            self.err(f"{where}.type", f"must be one of {', '.join(ASSET_TYPES)}")
            return

        info = self.validate_texture(meta.get("texture"), f"{where}.texture")
        if info is not None:
            entries = info["entries"] if info["indexed"] else 0
            if "transparency" in meta:
                self.validate_transparency(meta["transparency"], info["format"], entries,
                                           f"{where}.transparency")

        if "origin" in meta and origin_allowed:
            origin = meta["origin"]
            if self.check_keys(origin, ("x", "y"), (), f"{where}.origin"):
                self.check_int(origin["x"], f"{where}.origin.x", -512, 512)
                self.check_int(origin["y"], f"{where}.origin.y", -512, 512)

        if asset_type != "font" and "frames" in meta and info is not None:
            self.validate_frames(meta["frames"], info, asset_type, f"{where}.frames")
        if asset_type == "font" and "font" in meta and info is not None:
            self.validate_font(meta["font"], info, f"{where}.font")

        clips: set[str] = set()
        animations = meta.get("animations")
        if not isinstance(animations, list):
            self.err(f"{where}.animations", "must be an array")
        else:
            frame_count = len(meta["frames"]) if isinstance(meta.get("frames"), list) else 0
            for index, clip in enumerate(animations):
                cwhere = f"{where}.animations[{index}]"
                if not self.check_keys(clip, ("name", "frames", "fps", "loop"), (), cwhere):
                    continue
                name = clip["name"]
                if not isinstance(name, str) or not ID_RE.fullmatch(name):
                    self.err(f"{cwhere}.name", f"must match {ID_RE.pattern}")
                elif name in clips:
                    self.err(f"{cwhere}.name", f"duplicate animation name '{name}'")
                else:
                    clips.add(name)
                self.check_int(clip["fps"], f"{cwhere}.fps", 1, 30)
                if not isinstance(clip["loop"], bool):
                    self.err(f"{cwhere}.loop", "must be true or false")
                if not isinstance(clip["frames"], list) or not clip["frames"]:
                    self.err(f"{cwhere}.frames", "must be a non-empty array of frame indices")
                else:
                    for j, frame_index in enumerate(clip["frames"]):
                        if not is_int(frame_index) or not (0 <= frame_index < frame_count):
                            self.err(f"{cwhere}.frames[{j}]",
                                     f"must be a frame index in 0..{frame_count - 1}")
            if asset_type == "spritesheet" and len(animations) == 0:
                self.err(f"{where}.animations", "a spritesheet needs at least one animation clip")
            if asset_type != "spritesheet" and len(animations) > 0:
                self.err(f"{where}.animations", f"{asset_type} assets must have no animations")

        if info is not None:
            info["type"] = asset_type
            info["clips"] = clips
            info["frame_count"] = len(meta["frames"]) if isinstance(meta.get("frames"), list) else 0
            self.asset_info[expected_id] = info

    def load_assets(self, project: dict):
        root = self.root
        asset_root_rel = project.get("asset_root")
        manifest_rel = project.get("asset_manifest")
        if not self.check_rel_path(asset_root_rel, "project.asset_root"):
            return
        if not self.check_rel_path(manifest_rel, "project.asset_manifest"):
            return
        asset_root = root / asset_root_rel
        manifest = self.load_json(asset_root / manifest_rel)
        if manifest is None:
            return
        mwhere = f"{asset_root_rel}/{manifest_rel}"
        if not self.check_keys(manifest, ("format_version", "assets"), (), mwhere):
            return
        if manifest["format_version"] != 1:
            self.err(f"{mwhere}.format_version", "must be 1")
        if not isinstance(manifest["assets"], list):
            self.err(f"{mwhere}.assets", "must be an array")
            return
        for index, entry in enumerate(manifest["assets"]):
            ewhere = f"{mwhere}.assets[{index}]"
            if not self.check_keys(entry, ("id", "metadata"), (), ewhere):
                continue
            asset_id = entry["id"]
            if not self.check_id(asset_id, f"{ewhere}.id"):
                continue
            if asset_id in self.assets:
                self.err(f"{ewhere}.id", f"duplicate asset id '{asset_id}'")
                continue
            if not self.check_rel_path(entry["metadata"], f"{ewhere}.metadata"):
                continue
            meta_path = asset_root / entry["metadata"]
            meta = self.load_json(meta_path)
            self.assets[asset_id] = meta if isinstance(meta, dict) else {}
            self.counts["assets"] += 1
            if meta is not None:
                self.validate_asset(meta, asset_id, self.rel(meta_path))

    # --------------------------------------------------------------- content
    def load_definitions(self, project: dict):
        defs = project.get("definitions")
        if not isinstance(defs, list) or not defs:
            self.err("project.definitions", "must be a non-empty array of definition paths")
            return
        seen: set[str] = set()
        for index, rel in enumerate(defs):
            where = f"project.definitions[{index}]"
            if not self.check_rel_path(rel, where):
                continue
            if rel in seen:
                self.err(where, f"duplicate definition path '{rel}'")
                continue
            seen.add(rel)
            obj = self.load_json(self.root / rel)
            if obj is None:
                continue
            if not isinstance(obj, dict):
                self.err(rel, "definition must be a JSON object")
                continue
            kind = obj.get("kind")
            def_id = obj.get("id")
            if kind not in CONTENT_KINDS:
                self.err(f"{rel}.kind", f"must be one of {', '.join(CONTENT_KINDS)}")
                continue
            if not self.check_id(def_id, f"{rel}.id"):
                continue
            if def_id in self.all_defs:
                self.err(f"{rel}.id", f"duplicate content id '{def_id}'")
                continue
            self.all_defs[def_id] = obj
            self.by_kind[kind][def_id] = obj
            self.counts["definitions"] += 1

    def validate_all_definitions(self):
        validators = {
            "animation": self.validate_animation,
            "class": self.validate_class,
            "weapon": self.validate_weapon,
            "item": self.validate_item,
            "terrain": self.validate_terrain,
            "unit": self.validate_unit,
            "dialogue": self.validate_dialogue,
            "map": self.validate_map,
        }
        for kind, defs in self.by_kind.items():
            for def_id, obj in defs.items():
                validators[kind](obj, def_id)

    def validate_animation(self, obj: dict, def_id: str):
        w = f"animation '{def_id}'"
        self.check_keys(obj, ("kind", "id", "asset", "clip"), ("fps", "loop"), w)
        if "fps" in obj:
            self.check_int(obj["fps"], f"{w}.fps", 1, 30)
        if "loop" in obj and not isinstance(obj["loop"], bool):
            self.err(f"{w}.loop", "must be true or false")
        asset = self.ref_asset(obj.get("asset"), f"{w}.asset", ("spritesheet",))
        if asset is not None and isinstance(asset.get("animations"), list):
            names = {c.get("name") for c in asset["animations"]
                     if isinstance(c, dict) and isinstance(c.get("name"), str)}
            if not isinstance(obj.get("clip"), str) or obj.get("clip") not in names:
                self.err(f"{w}.clip", f"asset '{obj.get('asset')}' has no clip {obj.get('clip')!r}")
            else:
                self.counts["animations"] += 1

    def validate_class(self, obj: dict, def_id: str):
        w = f"class '{def_id}'"
        req = ("kind", "id", "name", "movement_type", "base_stats", "growths",
               "weapon_types", "sprite_asset")
        self.check_keys(obj, req, ("animations",), w)
        self.check_text(obj.get("name"), f"{w}.name", 1, 32)
        if obj.get("movement_type") not in MOVEMENT_TYPES:
            self.err(f"{w}.movement_type", f"must be one of {', '.join(MOVEMENT_TYPES)}")
        stats = obj.get("base_stats")
        if self.check_keys(stats, STAT_KEYS, (), f"{w}.base_stats"):
            for key in STAT_KEYS:
                minimum = 1 if key in ("hp", "movement") else 0
                self.check_int(stats[key], f"{w}.base_stats.{key}", minimum, 999)
        growths = obj.get("growths")
        if self.check_keys(growths, GROWTH_KEYS, (), f"{w}.growths"):
            for key in GROWTH_KEYS:
                self.check_int(growths[key], f"{w}.growths.{key}", 0, 100)
        wtypes = obj.get("weapon_types")
        if not isinstance(wtypes, list) or not wtypes:
            self.err(f"{w}.weapon_types", "must be a non-empty array of weapon type ids")
        else:
            for i, wt in enumerate(wtypes):
                if not isinstance(wt, str) or not ID_RE.fullmatch(wt):
                    self.err(f"{w}.weapon_types[{i}]", "must be a lowercase id")
            str_types = [wt for wt in wtypes if isinstance(wt, str)]
            if len(str_types) == len(wtypes) and len(set(str_types)) != len(str_types):
                self.err(f"{w}.weapon_types", "must not contain duplicates")
        self.ref_asset(obj.get("sprite_asset"), f"{w}.sprite_asset", ("spritesheet",))
        if "animations" in obj:
            anims = obj["animations"]
            if self.check_keys(anims, (), ("idle", "move", "attack"), f"{w}.animations"):
                for role, anim_id in anims.items():
                    anim = self.ref_def(anim_id, "animation", f"{w}.animations.{role}")
                    if anim is not None and anim.get("asset") != obj.get("sprite_asset"):
                        self.err(f"{w}.animations.{role}",
                                 "animation definition must use the class sprite_asset")

    def validate_weapon(self, obj: dict, def_id: str):
        w = f"weapon '{def_id}'"
        req = ("kind", "id", "name", "weapon_type", "damage_type", "might", "hit",
               "critical", "min_range", "max_range", "uses")
        self.check_keys(obj, req, (), w)
        self.check_text(obj.get("name"), f"{w}.name", 1, 32)
        wt = obj.get("weapon_type")
        if not isinstance(wt, str) or not ID_RE.fullmatch(wt):
            self.err(f"{w}.weapon_type", "must be a lowercase id")
        if obj.get("damage_type") not in DAMAGE_TYPES:
            self.err(f"{w}.damage_type", f"must be one of {', '.join(DAMAGE_TYPES)}")
        self.check_int(obj.get("might"), f"{w}.might", 0, 30)
        self.check_int(obj.get("hit"), f"{w}.hit", 0, 200)
        self.check_int(obj.get("critical"), f"{w}.critical", 0, 100)
        self.check_int(obj.get("uses"), f"{w}.uses", 1, 99)
        if self.check_int(obj.get("min_range"), f"{w}.min_range", 1, 3) and \
           self.check_int(obj.get("max_range"), f"{w}.max_range", 1, 3):
            if obj["min_range"] > obj["max_range"]:
                self.err(w, "min_range must be <= max_range")

    def validate_item(self, obj: dict, def_id: str):
        w = f"item '{def_id}'"
        self.check_keys(obj, ("kind", "id", "name", "effect", "uses"), (), w)
        self.check_text(obj.get("name"), f"{w}.name", 1, 32)
        self.check_int(obj.get("uses"), f"{w}.uses", 1, 99)
        effect = obj.get("effect")
        if self.check_keys(effect, ("type", "amount"), (), f"{w}.effect"):
            if effect["type"] != "heal_hp":
                self.err(f"{w}.effect.type", "v1 supports only 'heal_hp'")
            self.check_int(effect["amount"], f"{w}.effect.amount", 1, 99)

    def validate_terrain(self, obj: dict, def_id: str):
        w = f"terrain '{def_id}'"
        self.check_keys(obj, ("kind", "id", "name", "move_costs", "defense_bonus",
                              "resistance_bonus"), (), w)
        self.check_text(obj.get("name"), f"{w}.name", 1, 32)
        costs = obj.get("move_costs")
        if self.check_keys(costs, MOVEMENT_TYPES, (), f"{w}.move_costs"):
            for key in MOVEMENT_TYPES:
                value = costs[key]
                if value is not None:
                    self.check_int(value, f"{w}.move_costs.{key}", 1, 9)
        self.check_int(obj.get("defense_bonus"), f"{w}.defense_bonus", 0, 10)
        self.check_int(obj.get("resistance_bonus"), f"{w}.resistance_bonus", 0, 10)

    def validate_unit(self, obj: dict, def_id: str):
        w = f"unit '{def_id}'"
        req = ("kind", "id", "name", "class", "team", "level", "experience",
               "inventory", "equipment")
        self.check_keys(obj, req, ("stat_modifiers", "sprite_asset", "xp_reward"), w)
        self.check_text(obj.get("name"), f"{w}.name", 1, 32)
        cls = self.ref_def(obj.get("class"), "class", f"{w}.class")
        if obj.get("team") not in TEAMS:
            self.err(f"{w}.team", f"must be one of {', '.join(TEAMS)}")
        self.check_int(obj.get("level"), f"{w}.level", 1, 20)
        self.check_int(obj.get("experience"), f"{w}.experience", 0, 99)
        if "xp_reward" in obj:
            self.check_int(obj["xp_reward"], f"{w}.xp_reward", 1, 255)
        if "sprite_asset" in obj:
            self.ref_asset(obj["sprite_asset"], f"{w}.sprite_asset", ("spritesheet",))

        inventory = obj.get("inventory")
        inv_ids: list[str] = []
        if not isinstance(inventory, list) or not (1 <= len(inventory) <= 8):
            self.err(f"{w}.inventory", "must be an array of 1..8 weapon or item ids")
        else:
            for i, item_id in enumerate(inventory):
                iwhere = f"{w}.inventory[{i}]"
                if not isinstance(item_id, str) or item_id not in (
                        self.by_kind["weapon"] | self.by_kind["item"]):
                    self.err(iwhere, f"unknown weapon or item {item_id!r}")
                else:
                    inv_ids.append(item_id)

        equipment = obj.get("equipment")
        if equipment is not None:
            iwhere = f"{w}.equipment"
            weapon = self.ref_def(equipment, "weapon", iwhere)
            if inventory is not None and isinstance(inventory, list):
                count = inventory.count(equipment)
                if count != 1:
                    self.err(iwhere, "equipment must occur exactly once in inventory")
            if weapon is not None and cls is not None:
                wtypes = cls.get("weapon_types")
                if isinstance(wtypes, list) and weapon.get("weapon_type") not in wtypes:
                    self.err(iwhere, f"class '{cls.get('id')}' cannot use weapon type "
                                     f"'{weapon.get('weapon_type')}'")

        mods = obj.get("stat_modifiers", {})
        if self.check_keys(mods, (), STAT_KEYS, f"{w}.stat_modifiers"):
            for key, value in mods.items():
                self.check_int(value, f"{w}.stat_modifiers.{key}", -50, 50)
        if cls is not None and isinstance(cls.get("base_stats"), dict):
            base = cls["base_stats"]
            resolved = {}
            for key in STAT_KEYS:
                if is_int(base.get(key)):
                    mod = mods.get(key, 0) if isinstance(mods, dict) and is_int(mods.get(key, 0)) else 0
                    resolved[key] = base[key] + mod
            if resolved:
                if resolved.get("hp", 1) < 1:
                    self.err(w, "resolved hp must be at least 1")
                if resolved.get("movement", 1) < 1:
                    self.err(w, "resolved movement must be at least 1")
                for key in GROWTH_KEYS:
                    if resolved.get(key, 0) < 0:
                        self.err(w, f"resolved {key} must not be negative")

    def validate_dialogue(self, obj: dict, def_id: str):
        w = f"dialogue '{def_id}'"
        self.check_keys(obj, ("kind", "id", "lines"), (), w)
        lines = obj.get("lines")
        if not isinstance(lines, list) or not (1 <= len(lines) <= 32):
            self.err(f"{w}.lines", "must be an array of 1..32 lines")
            return
        for i, line in enumerate(lines):
            lw = f"{w}.lines[{i}]"
            if not self.check_keys(line, ("speaker", "text"), ("portrait", "side"), lw):
                continue
            self.check_text(line["speaker"], f"{lw}.speaker", 1, 24)
            self.check_text(line["text"], f"{lw}.text", 1, 180)
            has_portrait = "portrait" in line
            if has_portrait:
                self.ref_asset(line["portrait"], f"{lw}.portrait", ("image",))
            if "side" in line:
                if line["side"] not in ("left", "right", "none"):
                    self.err(f"{lw}.side", "must be 'left', 'right' or 'none'")
                elif has_portrait and line["side"] == "none":
                    self.err(f"{lw}.side", "a line with a portrait needs side 'left' or 'right'")
                elif not has_portrait and line["side"] != "none":
                    self.err(f"{lw}.side", "a line without a portrait needs side 'none' or no side")

    def validate_map(self, obj: dict, def_id: str):
        w = f"map '{def_id}'"
        req = ("kind", "id", "name", "tileset", "tile_size", "width", "height",
               "legend", "rows", "deployments", "objectives")
        self.check_keys(obj, req, ("dialogue",), w)
        self.check_text(obj.get("name"), f"{w}.name", 1, 40)
        tileset_id = obj.get("tileset")
        tileset = self.ref_asset(tileset_id, f"{w}.tileset", ("tileset",))
        ts_frames = None
        if tileset is not None and isinstance(tileset.get("frames"), list):
            ts_frames = tileset["frames"]
        tile_size = obj.get("tile_size")
        width, height = obj.get("width"), obj.get("height")
        size_ok = self.check_int(tile_size, f"{w}.tile_size", 8, 64)
        w_ok = self.check_int(width, f"{w}.width", 8, 64)
        h_ok = self.check_int(height, f"{w}.height", 8, 64)

        legend = obj.get("legend")
        legend_map: dict[str, dict] = {}
        if not isinstance(legend, dict) or not legend:
            self.err(f"{w}.legend", "must be a non-empty object mapping characters to tiles")
        else:
            for char, entry in legend.items():
                lw = f"{w}.legend[{char!r}]"
                if len(char) != 1 or not (0x21 <= ord(char) <= 0x7E):
                    self.err(lw, "legend keys must be single printable non-space ASCII characters")
                    continue
                if not self.check_keys(entry, ("terrain", "tile"), (), lw):
                    continue
                self.ref_def(entry["terrain"], "terrain", f"{lw}.terrain")
                tile = entry["tile"]
                if not self.check_int(tile, f"{lw}.tile", 0, 4095):
                    continue
                if ts_frames is not None:
                    if tile >= len(ts_frames):
                        self.err(f"{lw}.tile", f"tileset '{tileset_id}' has only {len(ts_frames)} frames")
                    elif size_ok and isinstance(ts_frames[tile], dict):
                        frame = ts_frames[tile]
                        if (frame.get("w"), frame.get("h")) != (tile_size, tile_size):
                            self.err(lw, f"tileset frame {tile} is {frame.get('w')}x{frame.get('h')}, "
                                         f"expected {tile_size}x{tile_size}")
                legend_map[char] = entry

        rows = obj.get("rows")
        if not isinstance(rows, list) or not rows:
            self.err(f"{w}.rows", "must be a non-empty array of strings")
        else:
            if h_ok and len(rows) != height:
                self.err(f"{w}.rows", f"must have height ({height}) rows, found {len(rows)}")
            for y, row in enumerate(rows):
                if not isinstance(row, str):
                    self.err(f"{w}.rows[{y}]", "must be a string")
                    continue
                if w_ok and len(row) != width:
                    self.err(f"{w}.rows[{y}]", f"must have width ({width}) characters, found {len(row)}")
                if isinstance(legend, dict):
                    for x, char in enumerate(row):
                        if char not in legend:
                            self.err(f"{w}.rows[{y}][{x}]", f"character {char!r} is not in legend")
                            break

        def terrain_at(x: int, y: int):
            if not isinstance(rows, list) or not isinstance(legend_map, dict):
                return None, None
            if not (0 <= y < len(rows)) or not isinstance(rows[y], str):
                return None, None
            if not (0 <= x < len(rows[y])):
                return None, None
            entry = legend_map.get(rows[y][x])
            if entry is None:
                return None, None
            return entry.get("terrain"), entry.get("tile")

        deployments = obj.get("deployments")
        occupied: set[tuple[int, int]] = set()
        has_player = has_enemy = has_player_cmd = has_enemy_cmd = False
        if not isinstance(deployments, list) or not deployments:
            self.err(f"{w}.deployments", "must be a non-empty array")
        else:
            for i, dep in enumerate(deployments):
                dw = f"{w}.deployments[{i}]"
                if not self.check_keys(dep, ("unit", "x", "y"), ("commander",), dw):
                    continue
                unit = self.ref_def(dep["unit"], "unit", f"{dw}.unit")
                x_ok = self.check_int(dep["x"], f"{dw}.x", 0, 63)
                y_ok = self.check_int(dep["y"], f"{dw}.y", 0, 63)
                if w_ok and x_ok and dep["x"] >= width:
                    self.err(f"{dw}.x", f"outside map width {width}")
                    x_ok = False
                if h_ok and y_ok and dep["y"] >= height:
                    self.err(f"{dw}.y", f"outside map height {height}")
                    y_ok = False
                if "commander" in dep and not isinstance(dep["commander"], bool):
                    self.err(f"{dw}.commander", "must be true or false")
                commander = dep.get("commander") is True
                if unit is not None:
                    team = unit.get("team")
                    if team == "player":
                        has_player = True
                        has_player_cmd = has_player_cmd or commander
                    elif team == "enemy":
                        has_enemy = True
                        has_enemy_cmd = has_enemy_cmd or commander
                    cls = self.by_kind["class"].get(unit.get("class"))
                    if x_ok and y_ok and cls is not None:
                        terrain_id, _ = terrain_at(dep["x"], dep["y"])
                        terrain = self.by_kind["terrain"].get(terrain_id) if terrain_id else None
                        if terrain is not None:
                            mtype = cls.get("movement_type")
                            costs = terrain.get("move_costs")
                            if isinstance(costs, dict) and costs.get(mtype) is None:
                                self.err(dw, f"unit '{dep['unit']}' cannot stand on impassable terrain "
                                             f"'{terrain_id}' (movement type '{mtype}')")
                if x_ok and y_ok:
                    pos = (dep["x"], dep["y"])
                    if pos in occupied:
                        self.err(dw, f"another unit is already at ({pos[0]}, {pos[1]})")
                    occupied.add(pos)
        if isinstance(deployments, list) and deployments:
            if not has_player:
                self.err(f"{w}.deployments", "needs at least one player unit")
            if not has_enemy:
                self.err(f"{w}.deployments", "needs at least one enemy unit")

        objectives = obj.get("objectives")
        if self.check_keys(objectives, ("victory", "defeat"), (), f"{w}.objectives"):
            victory = objectives["victory"]
            if self.check_keys(victory, ("type",), (), f"{w}.objectives.victory"):
                vtype = victory["type"]
                if vtype not in ("defeat_all_enemies", "defeat_enemy_commander"):
                    self.err(f"{w}.objectives.victory.type",
                             "must be 'defeat_all_enemies' or 'defeat_enemy_commander'")
                elif vtype == "defeat_enemy_commander" and not has_enemy_cmd:
                    self.err(f"{w}.objectives.victory", "needs an enemy deployment with commander=true")
            defeat = objectives["defeat"]
            if self.check_keys(defeat, ("type",), (), f"{w}.objectives.defeat"):
                dtype = defeat["type"]
                if dtype not in ("all_players_defeated", "player_commander_defeated"):
                    self.err(f"{w}.objectives.defeat.type",
                             "must be 'all_players_defeated' or 'player_commander_defeated'")
                elif dtype == "player_commander_defeated" and not has_player_cmd:
                    self.err(f"{w}.objectives.defeat", "needs a player deployment with commander=true")

        if "dialogue" in obj:
            dlg = obj["dialogue"]
            if self.check_keys(dlg, (), ("intro", "victory", "defeat"), f"{w}.dialogue"):
                for key, value in dlg.items():
                    self.ref_def(value, "dialogue", f"{w}.dialogue.{key}")

    # ------------------------------------------------------------------ entry
    def run(self) -> int:
        project_path = self.root / "content" / "project.json"
        project = self.load_json(project_path)
        if project is not None:
            req = ("format_version", "id", "title", "title_background_asset",
                   "font_asset", "asset_root", "asset_manifest", "start_map", "definitions")
            self.check_keys(project, req, (), "project")
            if project.get("format_version") != 1:
                self.err("project.format_version", "must be 1")
            self.check_id(project.get("id"), "project.id")
            self.check_text(project.get("title"), "project.title", 1, 60)
            self.load_assets(project)
            self.load_definitions(project)
            self.validate_all_definitions()
            self.ref_asset(project.get("title_background_asset"),
                           "project.title_background_asset", ("image",))
            self.ref_asset(project.get("font_asset"), "project.font_asset", ("font",))
            self.ref_def(project.get("start_map"), "map", "project.start_map")

        print(f"Validating example project: {self.root}")
        if self.errors:
            for error in self.errors:
                print(f"ERROR {error}")
            print(f"Result: FAILED with {len(self.errors)} error(s).")
            return 1
        print(f"Result: OK ({self.counts['assets']} assets, {self.counts['definitions']} definitions, "
              f"{self.counts['animations']} animation bindings checked).")
        return 0


def main(argv: list[str] | None = None) -> int:
    parser = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    parser.add_argument("root", nargs="?", default="docs/examples",
                        help="example project root (default: docs/examples)")
    args = parser.parse_args(argv)
    root = Path(args.root)
    if not root.is_dir():
        print(f"ERROR: project root not found: {root}", file=sys.stderr)
        return 1
    return Validator(root).run()


if __name__ == "__main__":
    sys.exit(main())
