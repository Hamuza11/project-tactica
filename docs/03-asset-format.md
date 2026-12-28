# Asset Format Specification

Runtime asset format version: **1**. Raw texture data is PSP GU texture data.
A file name such as `texture.bin` alone does not make an image valid; the
format, dimensions and palette come from the JSON metadata that the converter
writes next to it.

## 1. Directories and source separation

```text
assets/source/                  Original artwork (PNG, JPEG, BMP, TGA, ...)
  characters/rin.png
  tilesets/ruins.png
assets/specs/                   Converter job definitions, one JSON per asset
  demo_hero.json
assets/runtime/                 Generated runtime output (never edited by hand)
  manifest.json
  demo_hero/
    demo_hero.json              Asset metadata
    texture.bin                 Raw PSP texture data
    palette.bin                 Raw CLUT (T4 and T8 only)
```

Rules:

- `assets/source/` is input only. The converter reads it and never writes,
  moves or overwrites source artwork.
- `assets/specs/` stores the settings needed to reproduce each runtime asset.
  Batch mode reads these specs and regenerates `assets/runtime/`.
- `assets/runtime/` is generated. It can be deleted and regenerated without
  losing work. The demo keeps generated files in git so a build can run
  without the converter, but they are always outputs.
- Asset IDs match `^[a-z][a-z0-9_]{0,31}$`. An asset's directory and metadata
  file use its ID. Asset IDs are separate from content definition IDs.
- Paths inside manifests and metadata are relative, use `/`, and contain no
  `.` or `..` segments.

## 2. Runtime texture formats

PSP GU texture formats used by the engine:

| Metadata name | GU format | Bits per texel | Bytes per texel | Palette | `row_bytes` | Transparency |
| --- | --- | ---: | ---: | --- | --- | --- |
| `RGBA8888` | `GU_PSM_8888` | 32 | 4 | none | `storage_width * 4` | 8-bit alpha |
| `RGBA5551` | `GU_PSM_5551` | 16 | 2 | none | `storage_width * 2` | 1-bit alpha |
| `RGBA4444` | `GU_PSM_4444` | 16 | 2 | none | `storage_width * 2` | 4-bit alpha |
| `T4` | `GU_PSM_T4` | 4 | 0.5 | 16 RGBA8888 entries | `storage_width / 2` | index 0 or opaque |
| `T8` | `GU_PSM_T8` | 8 | 1 | 256 RGBA8888 entries | `storage_width` | index 0 or opaque |

Choice guidance:

- `T4` and `T8` give the best VRAM use and full 8-bit color through the
  palette. Use them for pixel art with a small color count, tilesets, fonts
  and backgrounds. Indexed formats have binary transparency: each palette
  index is either fully transparent (only the reserved transparent index) or
  opaque.
- `RGBA5551` is good for sprites with hard edges: 5 bits per color channel
  and one transparent/opaque bit. It is 4x smaller than RGBA8888.
- `RGBA4444` gives 4 bits per channel including 4-bit alpha. Use it for
  sprites with soft edges or fades, at the cost of color precision.
- `RGBA8888` is lossless with 8-bit alpha. Use it for detailed portraits,
  title art and effects where quality matters and size is small.

### 2.1 Storage size and row stride

- `width`, `height`: content size in texels, 1..512.
- `storage_width`, `storage_height`: power of two, 16..512, and at least the
  content size. For `T4`, `storage_width` is at least 32 so that one row is at
  least one 16-byte block.
- `row_bytes` is the byte stride of a storage row, using the formula in the
  table above. It must be a multiple of 16 bytes. GU samples rows by the
  texture buffer width; a row stride that is not 16-byte aligned shears the
  image.
- Storage padding texels outside the content area must be zero.
- `data_bytes = row_bytes * storage_height`, and `texture.bin` must be exactly
  this size.
- Version 1 textures are linear, not swizzled. `swizzled` must be `false`.

### 2.2 Byte and bit layout

All values are stored row-major: rows top to bottom, texels left to right
inside a row. Multi-byte values are little-endian.

| Format | Bit layout of one texel (most significant bit first) |
| --- | --- |
| `RGBA8888` | `AAAAAAAA BBBBBBBB GGGGGGGG RRRRRRRR`. In file bytes: `R, G, B, A`. |
| `RGBA4444` | `AAAA BBBB GGGG RRRR`. In file bytes: byte 0 = `GGGGRRRR`, byte 1 = `AAAABBBB`. |
| `RGBA5551` | `A BBBBB GGGGG RRRRR`. Bit 15 is alpha; bits 14..10 blue; bits 9..5 green; bits 4..0 red. |
| `T8` | One byte per texel: palette index 0..255. |
| `T4` | Two texels per byte. Even x (left texel) is the low nibble; odd x is the high nibble. |

Some tools call `RGBA5551` "ABGR1555". The metadata name `RGBA5551` always
means `GU_PSM_5551` with the bit layout above.

Palettes (`palette.bin`) contain 32-bit entries in `RGBA8888` layout:
byte 0 red, byte 1 green, byte 2 blue, byte 3 alpha.

- `T4`: 16 entries, `entries = 16`, 64 bytes.
- `T8`: 256 entries, `entries = 256`, 1,024 bytes.

The engine loads a palette with `sceGuClutMode(GU_PSM_8888, 0, mask, 0)` and
`sceGuClutLoad(entries / 8, palette_vram_ptr)`: 16 entries are 2 blocks of
32 bytes, 256 entries are 32 blocks of 1,024 bytes total.

## 3. Runtime directory and manifest

Every runtime asset lives in `assets/runtime/<asset_id>/`. The manifest lists
all assets so the engine never scans directories or guesses file names.

`assets/runtime/manifest.json`:

```json
{
  "format_version": 1,
  "assets": [
    { "id": "demo_hero", "metadata": "demo_hero/demo_hero.json" },
    { "id": "title_bg", "metadata": "title_bg/title_bg.json" }
  ]
}
```

- `metadata` is relative to the asset root (`assets/runtime/`).
- The converter writes entries sorted by `id`.
- Duplicate IDs are an error. Missing entries are errors when content refers
  to an asset ID that is not in the manifest.

## 4. Asset metadata JSON

Each asset metadata file is one JSON object. Unknown fields are errors. This
makes typos and version mismatches visible instead of silently ignored.

### 4.1 Common fields

| Field | Type | Required | Rule |
| --- | --- | --- | --- |
| `format_version` | integer | yes | Must be `1`. |
| `id` | string | yes | Must equal the manifest ID and match the ID pattern. |
| `type` | string | yes | `spritesheet`, `tileset`, `image` or `font`. |
| `texture` | object | yes | Texture description, section 4.2. |
| `transparency` | object | yes | Transparency description, section 4.3. |
| `frames` | array | yes except `font` | Frame rectangles, section 4.4. |
| `origin` | object | optional for `spritesheet` and `image` only | Sprite anchor inside a frame, section 4.5. |
| `animations` | array | yes | Animation clips, section 4.6. Required non-empty for `spritesheet`; must be `[]` for all other types. |
| `font` | object | required for `font`, forbidden otherwise | Glyph layout, section 4.8. |

### 4.2 `texture` object

| Field | Type | Rule |
| --- | --- | --- |
| `format` | string | One of `RGBA8888`, `RGBA5551`, `RGBA4444`, `T4`, `T8`. |
| `width`, `height` | integer | Content size, 1..512. |
| `storage_width`, `storage_height` | integer | Power of two, 16..512; at least content size; `T4` width at least 32. |
| `row_bytes` | integer | Byte stride, multiple of 16, computed as in section 2. |
| `data_file` | string | Must be `"texture.bin"`. |
| `data_bytes` | integer | Must equal `row_bytes * storage_height`. |
| `swizzled` | boolean | Must be `false` in version 1. |
| `palette` | object | Required for `T4`/`T8`, forbidden for all other formats. |

`palette` object:

| Field | Type | Rule |
| --- | --- | --- |
| `format` | string | Must be `"RGBA8888"`. |
| `entries` | integer | `16` for `T4`, `256` for `T8`. |
| `data_file` | string | Must be `"palette.bin"`. |
| `data_bytes` | integer | Must equal `entries * 4` (64 or 1,024). |

### 4.3 `transparency` object

| Texture format | Allowed `mode` | Extra field | Meaning |
| --- | --- | --- | --- |
| `RGBA8888`, `RGBA4444` | `alpha` | none | Alpha channel from each texel. |
| `RGBA5551` | `binary_alpha` | none | Alpha bit 1 = opaque, 0 = transparent. |
| `T4`, `T8` | `palette_index` | `index`: integer within palette entries | Palette entry at `index` is fully transparent; normally 0. |
| `T4`, `T8` | `none` | none | All texels opaque; no reserved index. |

The alpha threshold used during conversion is stored in the converter job
spec, not in runtime metadata. The runtime only sees the converted texels.

### 4.4 `frames`

`frames` is an array of 1 or more frame objects. Each object has `x`, `y`,
`w`, `h` (integers, top-left origin, `w` and `h` positive) and an optional
`offset` object with integer `x`, `y` (default `0, 0`).

- Every frame rectangle must fit inside the content rectangle
  (`x + w <= width`, `y + h <= height`).
- `image`: exactly one frame covering `(0, 0, width, height)`.
- `tileset`: frames are uniform tiles (same `w` and `h`). The map's
  `tile_size` must equal that tile size.
- `spritesheet`: frame sizes may differ; uniform grids are recommended.
  Animations index into this array.

### 4.5 `origin`

`origin` is an optional object `{ "x": integer, "y": integer }` (allowed for
`spritesheet` and `image`). It is a point inside a frame measured from the
frame's top-left corner. When the engine places a unit sprite, it puts the
origin on the tile's bottom-center anchor. A frame `offset` shifts the sprite
further by `(offset.x, offset.y)` pixels for that frame. For a 32x32 unit
frame with feet at the bottom edge, a typical origin is `{ "x": 16, "y": 30 }`.

The default when omitted is `{ "x": 0, "y": 0 }` (top-left).

### 4.6 `animations`

`animations` is an array of clip objects:

| Field | Type | Rule |
| --- | --- | --- |
| `name` | string | Lowercase ID `^[a-z][a-z0-9_]{0,31}$`; unique within the asset. |
| `frames` | array | Non-empty list of frame indices into `frames`, each in `0..frame_count-1`. Order is playback order; frames may repeat. |
| `fps` | integer | 1..30 frames per second. |
| `loop` | boolean | `true` repeats forever; `false` stops on the last frame. |

A `spritesheet` needs at least one animation. The engine uses role names
`idle`, `move` and `attack` when a class/unit does not name an animation
definition. Other clip names are allowed and can be referenced by content
animation definitions.

### 4.7 Font assets

A `font` asset has no `frames` and no `origin`. Its glyphs are a regular grid
starting at the content top-left:

| Field in `font` | Type | Rule |
| --- | --- | --- |
| `first_codepoint` | integer | Must be `32` (space). |
| `glyph_count` | integer | Must be `95` (printable ASCII 32..126). |
| `columns` | integer | 1..32 glyph columns in the sheet. |
| `cell_width`, `cell_height` | integer | 4..32 pixels per glyph cell. |
| `advance` | integer | 4..32 pixels between glyph origins. |
| `line_height` | integer | 6..40 pixels between text baselines. |

Glyph `i` is at `x = (i % columns) * cell_width`,
`y = (i / columns) * cell_height`. Columns times cell width and rows times
cell height must fit inside `texture.width`/`texture.height`.

### 4.8 Asset type summary

| Type | `frames` | `animations` | `origin` | `font` | Used for |
| --- | --- | --- | --- | --- | --- |
| `spritesheet` | 1 or more | 1 or more | optional | forbidden | Units, effects, UI sprites, cursor |
| `tileset` | 1 or more, uniform size | `[]` | forbidden | forbidden | Map ground tiles |
| `image` | exactly 1, full content rect | `[]` | optional | forbidden | Title art, portraits, panels |
| `font` | forbidden | `[]` | forbidden | required | Bitmap font |

## 5. Example metadata

From [docs/examples/assets/runtime/demo_hero/demo_hero.json](examples/assets/runtime/demo_hero/demo_hero.json):

```json
{
  "format_version": 1,
  "id": "demo_hero",
  "type": "spritesheet",
  "texture": {
    "format": "RGBA5551",
    "width": 96,
    "height": 64,
    "storage_width": 128,
    "storage_height": 64,
    "row_bytes": 256,
    "data_file": "texture.bin",
    "data_bytes": 16384,
    "swizzled": false
  },
  "transparency": { "mode": "binary_alpha" },
  "origin": { "x": 16, "y": 30 },
  "frames": [
    { "x": 0, "y": 0, "w": 32, "h": 32 },
    { "x": 32, "y": 0, "w": 32, "h": 32 },
    { "x": 64, "y": 0, "w": 32, "h": 32 },
    { "x": 0, "y": 32, "w": 32, "h": 32 },
    { "x": 32, "y": 32, "w": 32, "h": 32 },
    { "x": 64, "y": 32, "w": 32, "h": 32 }
  ],
  "animations": [
    { "name": "idle", "frames": [0, 1], "fps": 4, "loop": true },
    { "name": "move", "frames": [2, 3], "fps": 8, "loop": true },
    { "name": "attack", "frames": [4, 5], "fps": 10, "loop": false }
  ]
}
```

This asset is 96x64 content pixels in a 128x64 RGBA5551 storage texture
(16,384 bytes). The 32 pixels of storage padding on the right are unused and
zero. Six 32x32 frames sit in a 3x2 grid. The unit anchor is 16 pixels from
the left and 30 pixels from the top of each frame.

A complete set of six example assets (spritesheet, tileset, image, font,
portrait, indexed background) is in `docs/examples/assets/runtime/`.

## 6. Conversion rules

The converter applies these steps. They are part of the format because tests
and the GUI preview must agree exactly with the exported result.

1. **Load:** decode the source file to 8-bit RGBA. PNG transparency is kept.
   JPEG and BMP have no alpha and become opaque. TGA alpha is kept when
   present. Source metadata (EXIF, ICC) is dropped.
2. **Crop (optional):** cut rectangle `(x, y, w, h)` from the source.
3. **Resize (optional):** nearest-neighbor scaling to the target size.
   Scaling happens after crop and before slicing. No smoothing is used.
4. **Slice:** split into frame images (grid or automatic detection; see the
   converter document). Frames become the output frame list.
5. **Assemble and pad:** build the content sheet, then pad right and bottom to
   the storage size. Padding texels are zero.
6. **Convert colors** to the target format:
   - `RGBA8888`: exact copy.
   - `RGBA4444`: each channel `c` becomes `(c * 15 + 127) / 255` (rounded).
   - `RGBA5551`: each channel `c` becomes `(c * 31 + 127) / 255` (rounded).
     Alpha bit is 1 when source alpha is at least the job's alpha threshold
     (default 128), else 0.
   - `T4` / `T8`: see below.
7. **Pack:** write texels in the byte/bit layout of section 2.2, plus
   `palette.bin` for indexed formats.
8. **Write:** stage all output files, validate them, then replace the asset
   directory and update the manifest.

### 6.1 Indexed palettes (T4 and T8)

- Palette capacity is 16 entries for T4 and 256 for T8.
- Pixels with alpha below the job's alpha threshold (default 128) are
  transparent. If any transparent pixel exists, palette entry 0 is reserved
  for `(0, 0, 0, 0)`, transparency mode is `palette_index` with `index: 0`,
  and remaining palette slots hold opaque colors. Pixels at or above the
  threshold are opaque in indexed formats; partial alpha is not kept.
- If there are no transparent pixels, mode is `none` and all slots may hold
  opaque colors.
- If the number of distinct opaque RGB colors fits the available slots, the
  palette is exact. Opaque colors are sorted by `(r, g, b)` and assigned in
  ascending order (slot 1.. for transparent assets, slot 0.. otherwise).
- Otherwise the converter builds a deterministic median-cut palette from all
  opaque pixels, then maps each pixel to the nearest palette color by squared
  RGB distance. Ties pick the lower palette index. Dithering is off by default.
- Unused palette entries are `(0, 0, 0, 0)`.

## 7. Validation and loading

The converter validates jobs before writing. The engine validates metadata
when it loads the manifest and again when it loads a texture. The example
validator (`make examples`) checks the same metadata rules for the specification
examples; it does not require `texture.bin`/`palette.bin` because those
examples contain no binary data.

| Check | Converter | Engine loader | Example validator |
| --- | --- | --- | --- |
| JSON syntax, strict fields, format version 1 | yes | yes | yes |
| ID pattern and uniqueness | yes | yes | yes |
| Texture format, dimensions, alignment, row bytes, `data_bytes` | yes | yes | yes |
| Palette presence, entry count and size | yes | yes | yes |
| `swizzled` is false | yes | yes | yes |
| Frame bounds, animations, clip names, fps | yes | yes | yes |
| Font grid fits content | yes | yes | yes |
| Output files exist and have exact byte size | yes | yes | no binaries |
| `palette.bin` size matches `palette.data_bytes` | yes | yes | no binaries |
| Data is inside the asset root (no path escape) | yes | yes | yes |

If a check fails, the asset does not load. The engine reports the asset ID and
the failing field or file size.

## 8. Versioning

- `format_version` is `1` for this specification. The engine rejects any other
  value with a readable error.
- Unknown fields are rejected. Adding a field requires a format version bump
  and matching loader/converter changes.
- Reserved for later versions: `swizzled: true`, atlas pages, multiple
  textures per asset. Current asset IDs and content references stay valid if
  those are added.
