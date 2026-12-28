# Desktop Asset Converter Architecture

Status: design for Milestone 3. The converter is not implemented in
Milestone 0. This document fixes its structure, dependencies and workflow so
the engine asset format and the converter stay in step.

## 1. Goals

The converter is a real Linux desktop application that turns source artwork
into runtime assets for the PSP engine. It must let a designer:

1. Select an image file and see it in a preview.
2. Crop and resize (nearest-neighbor) with visible results.
3. Slice a sprite sheet by grid or by automatic frame detection.
4. Preview individual frames and animation playback after format conversion.
5. Choose a texture format and palette reduction options.
6. Set sprite origin, animation names, frame order, speed and loop mode.
7. Export files and metadata directly into the RPG project's `assets/runtime/`
   directory.
8. Save the job settings so a batch command can regenerate every asset after
   the source art changes.

Hard rules:

- Source files in `assets/source/` are read-only. The converter never modifies
  or deletes them.
- Runtime output is written only under the project's runtime asset root,
  using a staging folder inside it. Job files are written only under
  `assets/specs/`.
- Both GUI export and batch mode call the same conversion core. There is no
  second implementation for the GUI.
- An error never leaves a half-written asset or a manifest that lists a
  missing asset.

## 2. Technology choice

| Part | Choice | Reason |
| --- | --- | --- |
| Language | Python 3.10 or newer | No compile step for the tool, easy tests, enough speed for 512x512 sheets |
| GUI | Tkinter (standard library) | Small dependency, native widgets on Linux, Canvas is enough for a pixel preview with zoom |
| Image decoding/encoding | Pillow | Reads PNG, JPEG, BMP, TGA, GIF, WebP, TIFF and more with correct alpha handling |
| Package layout | `tools/assetconv/assetconv/` Python package | Can be run as `python3 -m assetconv`; conversion core importable without Tk |
| Tests | `unittest` from the standard library | No extra test framework |

System packages on Debian/Ubuntu:

```sh
sudo apt install python3 python3-tk python3-pil
```

Pillow can also be installed with pip (`python3 -m pip install Pillow`).
Tkinter must come from the system package `python3-tk`.

Input formats:

| Format | Support | Notes |
| --- | --- | --- |
| PNG | required | Full alpha and palette PNGs decoded to RGBA8888. |
| JPEG | required | No alpha; becomes opaque. |
| BMP | required | 24-bit and 32-bit; no alpha unless the file has an alpha mask. |
| TGA | required | 24-bit and 32-bit with alpha. |
| GIF | extra | First frame only. |
| WebP | extra | First frame, alpha kept. |
| TIFF | extra | First frame, alpha kept. |
| PNM/PPM | extra | Opaque. |

Limits: source up to 4096x4096 pixels, 64 MiB file size. Output content up to
512x512 pixels (the PSP texture limit). Errors are shown before conversion.

## 3. Package layout

```text
tools/assetconv/
  assetconv/
    __init__.py
    __main__.py          python3 -m assetconv entry point
    cli.py               gui / batch / validate / convert argument parsing
    model.py             dataclasses: JobSpec, FrameRect, TextureSpec, AssetMeta
    imageio.py           Pillow load -> RGBA, source checks, hashing
    transform.py         crop and nearest-neighbor resize
    slicing.py           grid slicing, automatic frame detection, output assembly
    palette.py           indexed palette generation (exact and median-cut)
    formats.py           RGBA8888 / RGBA5551 / RGBA4444 / T4 / T8 encoders and decoders
    packing.py           storage padding, row layout, texture.bin and palette.bin bytes
    metadata.py          runtime metadata JSON build and validation
    project.py           project paths, asset root, manifest read/write
    batch.py             spec discovery, all-or-nothing batch conversion
    validate.py          offline checks of specs and existing outputs
    jobs.py              read/write assets/specs/<asset_id>.json
    gui/
      __init__.py
      app.py             main window, toolbar, event wiring
      preview.py         zoomed image canvas, checkerboard, grid/box overlay
      frames_panel.py    frame list, origin editing, order controls
      animations_panel.py clip editor and playback preview
      export_panel.py    format, palette, size estimate, export button
      batch_panel.py     batch run and validation log
  tests/
    test_formats.py
    test_palette.py
    test_slicing.py
    test_metadata.py
    test_batch.py
    golden/              small known images and expected bytes
```

`palette.py`, `formats.py`, `packing.py`, `metadata.py` and `batch.py` do not
import Tkinter. `make tools-check` checks for Tkinter and Pillow. `make
tools-test` runs the unit tests without opening a window.

## 4. Pipeline

Both GUI preview and export use this pipeline:

```text
source file
  -> imageio.load_rgba()
  -> transform.crop()
  -> transform.resize_nearest()
  -> slicing.slice()  (whole / grid / auto)
  -> slicing.assemble()  (compact grid or original layout)
  -> packing.pad_to_storage()  (zero-filled power-of-two storage)
  -> formats.encode()  (per-pixel convert, palette quantization)
  -> packing.build_buffers()  (texture.bin bytes, palette.bin bytes)
  -> metadata.build()  ->  validate  ->  project.stage_and_commit()
```

Preview shows the image at the quantized stage: for T4/T8 the palette is
built first and pixels are shown with their final palette colors and
transparency. Changing format, alpha threshold or frame slicing refreshes the
preview without writing files.

### 4.1 Crop and resize

- Crop `(x, y, w, h)` is applied to the source first. `null` means the whole
  image.
- Resize uses nearest-neighbor sampling to the requested width and height.
  `null` keeps the cropped size.
- After resize, the whole processed image must be at most 512x512.

### 4.2 Slicing modes

**whole** — the processed image is one frame `(0, 0, width, height)`. Used for
`image` and `font` assets.

**grid** — the sheet is divided into uniform cells:

```json
{
  "mode": "grid",
  "frame_width": 32,
  "frame_height": 32,
  "columns": 3,
  "rows": 2,
  "margin_x": 0,
  "margin_y": 0,
  "spacing_x": 0,
  "spacing_y": 0,
  "first_frame": 0,
  "frame_count": 6,
  "sheet_columns": 3
}
```

- Cell `(col, row)` starts at
  `x = margin_x + col * (frame_width + spacing_x)`,
  `y = margin_y + row * (frame_height + spacing_y)`.
- Frames are read row by row. `first_frame` and `frame_count` select a range
  of cells; `frame_count: null` means all remaining cells.
- Export removes margins and spacing and compacts selected frames row by row
  into `sheet_columns` columns (default `columns`). The output content size is
  `out_cols * frame_width` by `out_rows * frame_height`, then padded to
  storage size. Frame rectangles in metadata are the compact rectangles.
- Tilesets use grid mode with `sheet_columns = columns`.

**auto** — automatic frame detection, for sheets drawn on a transparent
background with separated sprites:

1. Pixels with alpha at least `alpha_threshold` (default 128) are foreground.
2. Find 8-connected foreground regions.
3. Drop regions with fewer than `min_pixels` pixels (default 4).
4. Compute each region's bounding box. Merge boxes whose horizontal or
   vertical gap is at most `gap` pixels (default 0). Repeat until no boxes
   merge.
5. Sort boxes into rows by overlapping vertical ranges (row tolerance is half
   the smallest box height, at least 1 pixel), then sort each row by x.
6. Frame rectangles stay at their original positions in the processed image
   (no repacking). Export content size equals the detected bounding box of the
   frames; frame coordinates are shifted so the top-left of the bounding box
   is `(0, 0)` and padded to storage size.

Automatic detection returns an editable frame list in the GUI. The user can
delete, reorder or merge frames before export. Touching sprites or noisy
backgrounds are handled with grid mode instead. Automatic detection never
guesses frames for opaque images; it asks the user to use grid mode.

### 4.3 Sheet assembly and padding

- Export content is the compact sheet (grid) or the detected bounding sheet
  (auto) or the whole image.
- Storage width and height are the smallest powers of two that are at least
  16 and hold the content, with T4 width at least 32. Content up to 512x512.
- Padding texels are zero.
- No swizzle in version 1. `swizzled` is always written as `false`.

### 4.4 Color conversion and palettes

Follows section 6 of [03-asset-format.md](03-asset-format.md) exactly:

- RGBA8888 exact; RGBA4444 and RGBA5551 use rounded bit reduction; RGBA5551
  alpha threshold default 128.
- T4/T8: transparent pixels (alpha below threshold) map to index 0 when any
  transparent pixel exists. Exact palette if distinct opaque colors fit the
  remaining slots, otherwise deterministic median-cut then nearest-color
  mapping. No dithering by default. Dithering is a job option; when enabled it
  is deterministic error diffusion limited to the sheet.
- The preview calls the same quantizer so it matches the exported bytes.

## 5. Job specification

Each asset has one job file at `assets/specs/<asset_id>.json`. It is the
source of truth for batch regeneration and is saved by the GUI. Example:

```json
{
  "format_version": 1,
  "asset_id": "demo_hero",
  "type": "spritesheet",
  "source": "assets/source/characters/demo_hero.png",
  "crop": null,
  "resize": null,
  "slice": {
    "mode": "grid",
    "frame_width": 32,
    "frame_height": 32,
    "columns": 3,
    "rows": 2,
    "margin_x": 0,
    "margin_y": 0,
    "spacing_x": 0,
    "spacing_y": 0,
    "first_frame": 0,
    "frame_count": 6,
    "sheet_columns": 3
  },
  "texture": {
    "format": "RGBA5551",
    "alpha_threshold": 128,
    "dither": false
  },
  "origin": { "x": 16, "y": 30 },
  "font": null,
  "animations": [
    { "name": "idle", "frames": [0, 1], "fps": 4, "loop": true },
    { "name": "move", "frames": [2, 3], "fps": 8, "loop": true },
    { "name": "attack", "frames": [4, 5], "fps": 10, "loop": false }
  ]
}
```

- `source` is relative to the project root and must stay inside
  `assets/source/`.
- `slice` for auto mode uses `{ "mode": "auto", "alpha_threshold": 128,
  "gap": 0, "min_pixels": 4, "frames": [ ...optional manual overrides... ] }`.
- `font` carries the font layout object when `type` is `font`; otherwise
  `null`.
- Runtime metadata is derived from the job plus the processed pixels. The job
  is not shipped to the PSP.

## 6. Graphical user interface

One main window, four areas:

```text
+------------------------------------------------------------------------------+
| [Open Image] [Open Project]  Project: watchtower_demo        [Batch...] [Export] |
+-----------------------------------------+------------------------------------+
|                                         | Tabs: Frames | Animation | Output |  |
|  Source preview                         |                                        |
|  checkerboard for transparency          |  Frame width / height, grid settings  |
|  frame grid or detected boxes           |  or auto-detect controls               |
|  zoom 1x / 2x / 4x / 8x nearest         |  origin x, y and per-frame offsets     |
|  clipped outside a selected frame       |  format, alpha threshold, dither      |
|                                         |  output size estimate and warnings     |
+-----------------------------------------+------------------------------------+
| Frame strip: thumbnails with frame numbers, selection, reorder buttons        |
| Playback: [Play/Pause]  clip name  fps  loop   speed 50-200%                  |
+------------------------------------------------------------------------------+
| Validation log: info, warnings, errors                                       |
+------------------------------------------------------------------------------+
```

Key behavior:

- **Open Image:** file dialog (PNG, JPEG, BMP, TGA, GIF, WebP, TIFF, PPM).
  Loading errors appear in the log and do not change the current asset.
- **Frames tab:** grid width/height, columns/rows, margins, spacing, range,
  sheet columns, or auto-detect controls. After auto-detection, boxes appear
  in the preview and in the frame strip for review.
- **Origin:** click inside the preview to set the origin, or type x/y. Origin
  is shown as a crosshair on frames.
- **Animation tab:** clip list; create, rename, delete; frame order list with
  add, remove, move up/down; fps 1..30; loop check box; play/pause preview
  using final converted colors; speed slider 50..200%. Frame indices refer to
  the frame list; the preview never depends on wall-clock time for conversion.
- **Output tab:** texture format (RGBA8888, RGBA5551, RGBA4444, T4, T8),
  alpha threshold, palette summary (color count, reduced count, transparent
  index), estimated `texture.bin` and palette bytes, and warnings (format
  exceeds 256 KiB, palette reduced, storage padding).
- **Export button:** validates the job, converts, writes the runtime asset
  directory and updates the manifest, then reports bytes written. If the asset
  ID already exists, it replaces that asset's directory only after the new
  files validate. Source files are never a write target.
- **Batch window:** lists every spec with status; Run converts all valid specs
  or stops before writing if any spec fails validation.
- Closing with unsaved job changes asks to save, discard or cancel.

The GUI never blocks on a batch conversion without progress feedback. Large
sheets are processed in the background thread of the tool, while the
conversion core itself stays free of Tk calls.

## 7. Command line and batch mode

Planned commands, run from the repository root:

```sh
PYTHONPATH=tools/assetconv python3 -m assetconv gui --project .
PYTHONPATH=tools/assetconv python3 -m assetconv batch --project .
PYTHONPATH=tools/assetconv python3 -m assetconv validate --project .
PYTHONPATH=tools/assetconv python3 -m assetconv convert --project . --spec assets/specs/demo_hero.json
```

- `--project` defaults to the current directory. The tool reads
  `content/project.json` for `asset_root` and `asset_manifest`.
- **batch** discovers `assets/specs/*.json` in sorted order. It validates all
  jobs and source files, converts everything into
  `assets/runtime/.staging/`, and only then commits each `<asset_id>/`
  directory and rewrites `manifest.json`. Any error aborts before runtime
  files change. Running batch twice with unchanged sources and specs produces
  identical bytes.
- **validate** checks every spec and, when present, compares existing runtime
  metadata and byte sizes with expected results. It does not write files.
- **convert** runs the same path as batch for one spec.
- Exit status is 0 on success and 1 on any error. Errors list spec file,
  field and message.

Make targets: `make tools-check` already exists and checks Python, Tkinter
and Pillow. The following targets are added in Milestone 3:

```sh
make tools-test    # unittest suite for the conversion core
make assets        # batch conversion of assets/specs into assets/runtime
make tools-gui     # open the GUI on the project (manual, needs a display)
```

## 8. Project integration and adding new art

Directory contract shared with the engine:

| Path | Owner | Purpose |
| --- | --- | --- |
| `assets/source/` | Artist | Original files. Converter reads only. |
| `assets/specs/` | Converter / designer | Job settings. Saved by GUI, read by batch. |
| `assets/runtime/` | Converter | Metadata, raw texture/palette files, manifest. Engine reads only. |
| `content/` | Designer | Units, classes, maps etc. that reference asset IDs. |

Adding a new character without engine source changes:

1. Draw the sprite sheet and save it under `assets/source/characters/`.
2. Open the converter, select the project and image, set frame size, origin,
   format and animations, and preview.
3. Export. The converter writes `assets/runtime/<asset_id>/` and updates
   `assets/runtime/manifest.json`.
4. Add or edit a unit or class JSON that references `sprite_asset` (and
   `portrait` in dialogue, if any). Add new definition files to
   `content/project.json`.
5. Run `make assets` (or `python3 -m assetconv validate`) and `make examples`.
6. Run the game. No engine recompilation is needed for new art, new units,
   new classes or new animations.

## 9. Test plan and Milestone 3 acceptance

Unit tests on the host (no display needed):

- **Encoders:** one known RGBA pixel per bit pattern produces exact bytes for
  RGBA8888, RGBA4444, RGBA5551, T4 (even/odd nibble order) and T8; row
  padding; power-of-two selection including T4 minimum width 32; 16-byte row
  alignment.
- **Palettes:** exact palette when colors fit; transparent index 0 rules;
  no-transparency mode uses all slots; median-cut reduction is deterministic;
  nearest-color mapping and tie-break; RGBA5551 alpha threshold boundary.
- **Slicing:** grid cells with margins and spacing; frame range; compaction;
  auto-detect single blobs, merged blobs, tiny noise removal and row-major
  order; no detection on opaque images.
- **Pipeline:** crop then resize order; nearest-neighbor pixels; output
  `data_bytes` and frame bounds match metadata.
- **Batch:** all-or-nothing on validation failure; manifest sorted; source
  tree byte-for-byte unchanged after batch (hash check); second run produces
  identical runtime bytes.

Manual checks in Milestone 3:

- Open PNG (with transparency), JPEG, BMP and TGA in the GUI.
- Change format and see the quantized preview; play an animation preview.
- Use auto-detect on a separated sheet and grid slice on a packed sheet.
- Export a custom sprite sheet, add a content definition that uses it, and
  show the resulting animation running in the PSP game (PSP-1000 or a named
  emulator). This is the Milestone 3 acceptance test.
