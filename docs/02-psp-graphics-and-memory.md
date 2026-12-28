# PSP Graphics Strategy and Memory Budget

This document covers the PSP-1000 target: 480x272 display, 2 MB VRAM (GE
eDRAM), 32 MB main RAM, PSPSDK Graphics Utility (GU) library. Values in KiB
use 1 KiB = 1,024 bytes.

## 1. Display and render target

- Native display: 480x272 pixels, 16:9. No scaling and no letterbox.
- Draw and display buffers: two 16-bit `GU_PSM_5650` buffers, stride 512
  pixels. A 16-bit buffer gives 65,536 colors and half the memory and memory
  bandwidth of 32-bit color. The alpha channel of the framebuffer is not used.
- Double buffering: draw into the back buffer, call `sceGuSwapBuffers`, wait
  for vblank. No tearing.
- No depth buffer. Depth test is disabled. A 2D game uses draw order, not
  depth. This saves 272 KiB of VRAM and avoids depth clears.
- Clear color: dark neutral color `(16, 18, 24)`. Title and scene assets cover
  the full screen where needed.
- Target rate: 60 frames per second (one logic tick per vblank, 59.94 Hz on
  PSP hardware). 30 frames per second is the minimum acceptable rate.
- Initial clock: 222 MHz CPU / 222 MHz bus / 111 MHz GE (PSP default). Setting
  333/333/166 with `scePowerSetClockFrequency` is allowed on PSP-1000, but only
  after profiling shows CPU or GE time is the bottleneck.

One-time GU setup after `sceGuInit()` (conceptual):

```c
sceGuStart(GU_DIRECT, display_list);
sceGuDrawBuffer(GU_PSM_5650, frame0, 512);
sceGuDispBuffer(480, 272, frame1, 512);
sceGuOffset(2048 - 480 / 2, 2048 - 272 / 2);
sceGuViewport(2048, 2048, 480, 272);
sceGuScissor(0, 0, 480, 272);
sceGuEnable(GU_SCISSOR_TEST);
sceGuDisable(GU_DEPTH_TEST);
sceGuDisable(GU_CULL_FACE);
sceGuFrontFace(GU_CW);
sceGuEnable(GU_TEXTURE_2D);
sceGuTexFilter(GU_NEAREST, GU_NEAREST);
sceGuTexFunc(GU_TFX_MODULATE, GU_TCC_RGBA);
sceGuFinish();
sceGuSync(GU_SYNC_FINISH, GU_SYNC_WHAT_DONE);
sceDisplayWaitVblankStart();
sceGuDisplay(1);
```

Each frame then calls `sceGuStart(GU_DIRECT, display_list)`, resets the
scissor and blend state, emits draw commands, and calls `sceGuFinish()`,
`sceGuSync(GU_SYNC_FINISH, GU_SYNC_WHAT_DONE)` and `sceGuSwapBuffers()`
before the next vblank wait. The display list is a static 128 KiB, 16-byte
aligned buffer in main RAM.

## 2. 2D sprite model

Every visible thing is a textured screen-aligned sprite (quad):

- Vertex format `GU_TEXTURE_16BIT | GU_COLOR_4444 | GU_VERTEX_16BIT |
  GU_TRANSFORM_2D`. One packed vertex is 10 bytes: `u16 u, v; u16 color; s16
  x, y, z`. `GU_SPRITES` draws two vertices per sprite.
- Positions are integer screen pixels. Origin is top-left, x right, y down.
  A viewport clips map sprites by moving the camera offset out of the
  position and setting a GU scissor rectangle for the map rectangle.
- UVs are texture texel coordinates, not normalized coordinates. The frame
  rectangle from asset metadata is used directly, with a half-texel rule left
  to the GU nearest sampler (exact integer texel bounds).
- Vertex color modulates the texture. The renderer uses 4-bit channels:
  white `(15,15,15,15)`, half transparent overlays, grey tint for units that
  already acted, and colored range highlights. True colors come from the
  texture or palette.
- Texture filtering is `GU_NEAREST` for both minification and magnification.
  Opaque layers (ground tiles, side panel backgrounds) disable blending.
  Layers with transparent pixels or translucent overlays (units, range
  overlays, cursor pulse, fades, effects) enable alpha blending. The renderer
  groups quads by render state.
- Flipping: horizontal flip swaps left and right U values. Vertical flip swaps
  top and bottom V values. No scaled or rotated sprites in version 1. Crisp
  pixel art at 1x scale only; large illustrations (title, portraits) are
  authored at their display size.

Cost: a full field frame with 300 ground tiles, 30 units, path dots, cursor
and panel quads is under 700 sprites. Each sprite is 2 vertices (20 bytes).
That is a small display list and a light GE load.

## 3. Widescreen layout

The layout manager owns named screen rectangles for each mode. Coordinates
are screen pixels `(x, y, w, h)` with origin at the top-left.

| Mode | Map viewport | Context strip | Side panel | Use |
| --- | --- | --- | --- | --- |
| `FIELD` (baseline) | `(0, 0, 320, 240)` | `(0, 240, 320, 32)` | `(320, 0, 160, 272)` | Cursor, movement, menus, enemy phase |
| `FORECAST` | `(0, 0, 288, 240)` | `(0, 240, 288, 32)` | `(288, 0, 192, 272)` | Target selection and combat forecast |
| `TITLE` | none | none | none | Full-screen title background and menu |
| `DIALOGUE` | Previous map rect, dimmed | hidden | dimmed under overlay | Dialogue box over the battlefield or title art |

Layout behavior:

- `FIELD` map is 320x240. With 16 px tiles that shows 20 columns and 15 rows.
  A GBA screen showed 15x10 tiles at 16 px. The baseline view shows 93% more
  tiles on the same screen height.
- The 160x272 side panel has 8 px padding, giving 144x256 usable pixels. It
  shows the selected unit or hovered terrain, turn and phase, objective, and
  the contextual command list. The 320x32 context strip shows button hints for
  the current step (for example `Cross Select   Start Menu`).
- `FORECAST` gives the side panel 192 pixels so both combatants fit as two
  columns with HP, damage, hit, critical and counter information. The map
  viewport shrinks to 288x240 (18x15 tiles at 16 px). The camera re-clamps to
  the smaller viewport. Input stays on the map.
- `TITLE` uses the full 480x272 title image and overlays the menu buttons.
- `DIALOGUE` is an overlay with the box at `(16, 192, 448, 64)`. Portrait area
  is `(24, 200, 48, 48)`. Text area starts at `(80, 198)` with 376x54 pixels:
  a speaker/name line and up to four wrapped text lines at 6 px advance and
  10 px line height (10 + 4 x 10 = 50 px). Without a portrait, text starts at
  `(28, 198)` and uses the full 424 px width. The box dims what is behind it.
- The result screen reuses the dialogue box for result text, then shows a
  centered summary panel with `Cross` to continue.
- Future modes (full-screen battle, shop) use the same rectangle table; the
  camera and panel code take the map rectangle from the layout, so changing
  mode does not change gameplay code.

The map is allowed to be larger than the viewport (up to 64x64 tiles). The
camera follows the cursor and is clamped to map bounds. If a map is smaller
than the viewport, the camera stays at `(0, 0)` and unused area shows the
clear color.

## 4. Layer order

The renderer collects draw items and sorts or groups them by `layer`, then by
texture and state to reduce GU state changes. Layer numbers are separated so
future layers can be inserted.

| Layer | Content | Blend |
| --- | --- | --- |
| 0 | Clear / title background | none |
| 10 | Map ground tiles | none |
| 20 | Movement range (blue), attack range from reachable tiles (red), danger range (orange) | alpha |
| 25 | Path preview dots and destination brackets | alpha |
| 30 | Unit sprites, sorted by anchor y then unit index | alpha (binary or soft alpha) |
| 35 | Attack effect sprites and hit flashes | alpha / additive only if needed |
| 40 | Floating damage/XP numbers and hit sparkles | alpha |
| 50 | Cursor and target marker | alpha |
| 60 | Side panel, context strip, turn banner, forecast panel | mostly none |
| 70 | Dialogue box, map menu, save slots, result box | alpha background + opaque box |
| 80 | Fade to black / scene transition | alpha |

Units on the same tile cannot exist, so sorting by anchor y is stable. Tie
order uses runtime unit index, which is deterministic.

## 5. Text, fonts and UI drawing

- Text uses a bitmap font asset (`type: "font"`). Version 1 fonts cover
  printable ASCII 32..126 in 95 glyphs. Glyph cells are 8x8 in the demo font
  with 6 px advance and 10 px line height; the format allows 4..32 px cells.
- The font asset is a normal texture (T4 in the demo) and is pinned in VRAM.
  Drawing a string emits one quad per glyph from a single texture. Lines are
  batched into one draw call.
- Text wrapping uses glyph advance and the box width. A word wraps to the next
  line when it would pass the right edge. `text` in dialogue has no manual
  newline in version 1; wrapping is automatic. Maximum dialogue text is 180
  characters. At 6 px advance, 376 px fits 62 characters per line, so 180
  characters normally wrap to 3 lines. With the speaker line that is 4 x 10 =
  40 pixels, which fits the 54 px text area. If word wrapping ever needs more
  than four text lines, the dialogue runner splits the line into pages: each
  page shows the speaker line and up to four text lines, and Cross advances to
  the next page.
- UI colors are white text on dark panels, selected menu row highlighted with
  a colored bar. Panels are a 9-slice sprite sheet (`ui_panel`) or flat
  colored quads; Milestone 1 can use flat quads and the pinned cursor asset.
- Portraits are `image` assets up to 64x64 pixels drawn at 48x48 in the
  dialogue box (`portrait_rin` is 48x48).
- Configurable animation speed: every playback uses a speed percentage
  (default 100). A clip's effective frame time is `1000 / (fps * speed / 100)`
  milliseconds (for example, fps 4 at speed 200 gives 125 ms per frame).
  Menu text reveal uses a separate characters-per-second value.
  `gfx_set_animation_speed()` changes the global percentage; an animation
  definition or runtime call can override fps for a clip.

Fonts and text are ASCII only in version 1. The content validator rejects
non-ASCII display strings so there are no missing glyph boxes.

## 6. Textures and GU state

The full texture byte layout is in [03-asset-format.md](03-asset-format.md).
The renderer-side rules are:

- Formats: `GU_PSM_8888` (RGBA8888), `GU_PSM_5551` (RGBA5551), `GU_PSM_4444`
  (RGBA4444), `GU_PSM_T4` (4-bit indexed) and `GU_PSM_T8` (8-bit indexed).
  Palettes use `GU_PSM_8888` (RGBA8888, 32-bit entries).
- Storage sizes are powers of two from 16x16 to 512x512. T4 storage width is
  at least 32 because one row must hold at least one 16-byte block
  (32 texels). Row stride in bytes must be a multiple of 16. The converter
  pads to meet these rules; the engine rejects metadata that breaks them.
- Texture data in format version 1 is linear (not swizzled). A texture base
  address is 16-byte aligned. Row stride is `storage_width * bytes_per_texel`
  (for T4, `storage_width / 2`). Linear reads are fast enough for a small 2D
  scene, and the format is much simpler to test. The metadata field
  `swizzled` lets a later version turn on the 16-byte by 8-row GU swizzle
  layout without changing asset IDs.
- Texture upload/setup per texture switch:

```c
sceGuTexMode(psm, 0, 0, 0);                 /* no mips, single CLUT, linear */
sceGuTexImage(0, storage_w, storage_h, storage_w, tex_vram_ptr);
sceGuTexFilter(GU_NEAREST, GU_NEAREST);
sceGuTexFunc(GU_TFX_MODULATE, GU_TCC_RGBA);
if (indexed) {
    sceGuClutMode(GU_PSM_8888, 0, entries == 16 ? 0x0F : 0xFF, 0);
    sceGuClutLoad(entries / 8, palette_vram_ptr);  /* 8 entries = 32 bytes */
}
```

`entries / 8` is the number of 32-byte palette blocks: 2 blocks for T4
(16 entries, 64 bytes) and 32 blocks for T8 (256 entries, 1,024 bytes).

- GPU CLUT loading is state, not memory. Every indexed texture draw call
  loads its palette (from a VRAM palette pointer) after `sceGuTexImage`.
  Textures are grouped so the same texture and CLUT are set once per batch.
- The renderer controls state explicitly: `GU_TFX_MODULATE` with
  `GU_TCC_RGBA`; alpha blending enabled for overlay/soft alpha layers, using
  `GU_SRC_ALPHA, GU_ONE_MINUS_SRC_ALPHA` for straight alpha; disabled for
  opaque layers. All colors are non-premultiplied.
- No mipmaps, no multi-clut, no DXT, no 3D transforms, no lighting, no fog,
  no depth. These features cost time or memory and add no value to 2D pixel
  art.

## 7. Memory budget

### 7.1 Main RAM (PSP-1000)

The PSP-1000 has 32 MB of main RAM. The kernel and volatile area take 8 MB;
a user-mode program has a 24 MB user partition: 24,576 KiB. The build uses
`PSP_HEAP_SIZE_KB(-1)` and `PSP_HEAP_THRESHOLD_SIZE_KB(4096)`. On current
PSPSDK this leaves 4 MiB outside the newlib heap for thread stacks, system
I/O buffers and firmware dialogs. The newlib heap is the rest of the user
partition minus the program image. `PSP_LARGE_MEMORY` stays 0. Volatile
memory (4 MB on PSP-1000) is not used; it disappears on sleep and system
dialogs.

| Item | Budget (KiB) | Notes |
| --- | ---: | --- |
| Kernel/stack/I/O reserve outside newlib heap | 4,096 | `PSP_HEAP_THRESHOLD_SIZE_KB(4096)` |
| Program image (`.text`, `.rodata`, `.data`, `.bss`), stripped | 1,536 | Cap checked with `psp-size` / file sizes |
| Display list + render buffers | 128 | One 16-byte aligned list, no per-frame heap use |
| Content registry + parsed definitions | 2,048 | Immutable after project load |
| Battle state | 512 | Up to 64x64 map, 32 units x 8 inventory entries |
| Asset metadata + resource handles | 512 | Manifest, metadata objects, textures handles |
| Main-RAM asset/staging arena | 1,024 | File staging, audio samples, non-VRAM data |
| Audio buffers | 768 | Planned SFX/BGM decode buffers |
| UI, dialogue, save buffers | 384 | Wrapping, menu state, save staging |
| Scene transition spare | 1,024 | Loading space between scenes |
| Heap safety reserve (never allocated in normal play) | 4,096 | Emergency and debug margin |
| Uncommitted headroom | 8,448 | Must remain available at boot |
| **Total user partition** | **24,576** | 24 MiB |

Accounting:

- Budgeted engine arenas carved from the heap total 10,496 KiB
  (128 + 2,048 + 512 + 512 + 1,024 + 768 + 384 + 1,024 + 4,096).
- With a 1,536 KiB image cap, the newlib heap is at most
  24,576 - 4,096 - 1,536 = 18,944 KiB. After the arenas, at least
  8,448 KiB stays uncommitted (less newlib bookkeeping).
- The boot log prints total free bytes, newlib heap bytes, each arena size
  and the largest free block. Milestones compare the log with this table.
- The main stack is declared as 256 KiB (`PSP_MAIN_THREAD_STACK_SIZE_KB`) and
  is part of the 4,096 KiB reserve. Engine recursion is kept shallow.

### 7.2 VRAM (GE eDRAM)

VRAM is 2,048 KiB. It is used only for framebuffers, textures and palettes.

| Item | Budget (KiB) | Bytes | Notes |
| --- | ---: | ---: | --- |
| Framebuffer 0 | 272 | 278,528 | 512 stride x 272 rows x 2 bytes (5650) |
| Framebuffer 1 | 272 | 278,528 | Same, second buffer |
| Pinned textures | 128 | 131,072 | Font, cursor, UI panel, range tile (loaded at boot, never freed) |
| Scene texture arena | 1,024 | 1,048,576 | All scene textures, 16-byte aligned; reset on scene change |
| CLUT arena | 64 | 65,536 | Up to 64 T8 palettes (1 KiB each) or a mix with T4 palettes |
| Unallocated margin | 288 | 294,912 | GE state, alignment slack, future needs |
| **Total** | **2,048** | **2,097,152** | 2 MiB |

Why these numbers:

- The two 16-bit framebuffers use 544 KiB. No depth buffer is allocated.
- Typical demo textures: title background 256 KiB (T8, 512x512 storage),
  tileset 1 KiB (T4 64x32), one unit sheet 16 KiB (RGBA5551, 128x64 storage),
  portraits 16 KiB each (RGBA8888, 64x64 storage), font 4 KiB (T4). A battle
  scene fits well inside 1,024 KiB.
- Limits per texture: content up to 512x512; storage is the smallest power of
  two of at least 16 that holds the content (width at least 32 for T4). A
  512x512 RGBA8888 texture is 1,024 KiB and can only be the single scene
  texture. The converter prints a warning above 256 KiB; scenes check the
  summed size before loading.
- Pinned textures are limited to 128 KiB. If they grow past that, allocation
  fails at boot with a clear error; the budget is not silently exceeded.

### 7.3 Texture placement and loading

1. At boot, the manifest and all asset metadata are parsed into the metadata
   arena. Asset IDs point to metadata records, not pixel data.
2. `TITLE`, `BATTLE` and `RESULT` each declare the asset IDs they use. Before
   a scene starts, the resource manager computes each asset's VRAM bytes from
   metadata (`row_bytes * storage_height`, plus `entries * 4` for palettes).
3. Pinned textures are loaded once. Scene textures are loaded into the scene
   arena. The loader reads files in 4 KiB chunks through a staging buffer and
   writes to the 16-byte aligned VRAM destination. Data is already in PSP
   format, so no per-pixel conversion happens on the PSP.
4. On scene exit, all scene textures and CLUTs are released together by
   resetting the arena. There is no general-purpose VRAM allocator and no
   fragmentation.
5. A missing file, wrong byte count, unsupported format or full arena stops
   the scene load and shows an error. A partial scene is never drawn.

## 8. Resource management rules

- No asset is loaded inside a turn update, menu action, dialogue advance or
  animation callback. All needed assets are loaded before the scene accepts
  input.
- The title screen preloads title art, font and cursor. A battle preloads its
  tileset, all unit sprite sheets, all portraits used by its dialogues, the
  font, cursor and UI pieces. Result text reuses the battle scene set.
- Dialogue portraits are part of the battle preload set even if the dialogue
  only plays at the end.
- Unloading is arena reset on scene change. Switching Title -> Battle ->
  Title releases the battle textures before the title textures load again.
- The asset metadata arena holds metadata for all manifest assets, so lookup
  never needs file I/O. That arena is capped at 512 KiB; the converter warns
  if metadata grows unexpectedly large.

## 9. Performance plan and frame budget

Frame budget at 60 frames per second is 16.7 ms. Targets for a busy field
frame:

| Stage | Budget | How it is measured |
| --- | ---: | --- |
| Input + logic + AI step | 2.0 ms | Tick timestamps around update |
| Presentation state + draw list build | 3.0 ms | Tick timestamps around draw list build |
| GU command flush, GE draw, sync, swap | 8.0 ms | Tick before finish to after sync + swap |
| Margin | 3.7 ms | Total must stay under 16.7 ms |
| **Total** | **16.7 ms** | Frame-to-frame tick and dropped-vblank counter |

Measurement rules:

- Use `sceRtcGetCurrentTick` (microsecond resolution) for section timing and
  `sceDisplayGetVcount` for frame pacing. An optional debug overlay (dev
  builds, toggled by holding Select for one second) shows frame time, section
  times, vblank drops, arena high-water marks and free memory.
- Profile on a real PSP-1000 and in PPSSPP. The PSP-1000 result is the one
  that counts. PPSSPP is for fast iteration and compatibility checks.
- Do not optimize blindly. First make a correct, measured baseline. Then fix
  the largest measured cost. Re-measure before and after.
- Planned optimizations, only if measurements justify them: swizzled
  textures, texture atlas packing to cut texture switches, T4/T8 for more
  assets, caching static HUD panels as a single texture, avoiding redundant
  CLUT loads, precomputed range overlays.
- Avoid: per-frame `malloc`, per-frame file I/O, per-sprite texture switches,
  floating-point matrix stacks, depth buffer, 32-bit framebuffers, mipmaps,
  loading textures into main RAM when they are drawn every frame.

## 10. Memory safety checks at each milestone

| Milestone | Check |
| --- | --- |
| M1 | Boot log matches heap and VRAM tables; tilemap, cursor and selection run at 60 fps on PSP-1000 or PPSSPP |
| M2 | Battle arena request for a 64x64 map with 32 units is under 512 KiB; combat host tests pass |
| M3 | Converted textures load in VRAM; largest scene set is reported and under 1,024 KiB |
| M4 | Content arena load for the demo project is logged and under 2,048 KiB; corrupt content errors are readable |
| M5 | Full playthrough with save/load on PSP-1000 or clearly named emulator; watermarks recorded |
| M6 | Final measured frame times, RAM and VRAM report on PSP-1000; remaining margin documented |
