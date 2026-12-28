# Roadmap, Risks and Verification Plan

## 1. Working rules

- Build one vertical slice at a time. Keep the build and tests passing before
  starting the next milestone.
- Target the PSP-1000 from the first playable build. Never use
  `PSP_LARGE_MEMORY`, volatile memory or extra VRAM of later models as a
  requirement.
- Keep engine logic free of PSPSDK calls. New rules get host tests with fixed
  inputs and RNG seeds.
- Test every rule on the host before checking it on PSP hardware or an
  emulator. State clearly which device or emulator was used.
- Do not claim a feature works without a check that exercised it. A build
  passing is not a runtime test.
- Commit each working milestone. Do not commit generated build output.
- All demo art, names, maps and text are original. No Fire Emblem assets.

## 2. Milestone summary

| Milestone | Outcome | Main proof |
| --- | --- | --- |
| M0 | Architecture, formats, memory budget, build system | Docs, passed host/PSP smoke builds, validated JSON examples |
| M1 (complete) | Minimal playable battlefield | EBOOT draws a scrolling tilemap, cursor and selectable units; PSP pad works; verified in PPSSPPHeadless v2.0.2 with PSP-1000 config ([report](09-milestone-1.md)) |
| M2 (complete) | Tactical systems | One full battle with movement, combat, enemy turns, victory and defeat; verified in PPSSPPHeadless v2.0.2 with PSP-1000 config ([report](10-milestone-2.md)) |
| M3 | Desktop asset converter | Custom sprite sheet imported, converted, exported and animated in the PSP game |
| M4 | Content pipeline | Demo runs from JSON content; new unit/class/map added without recompiling |
| M5 | Original playable demo | Title, dialogue, complete battle, save/load playable on PSP-1000 |
| M6 | Optimization and polish | Measured performance and memory report; polished UI, audio and documentation |

## 3. Milestone details

### Milestone 1: Minimal playable battlefield

**Status (2026-12-28): complete.** Version `0.2.0-m1`. Verified in
PPSSPPHeadless v2.0.2 with the PSP-1000 profile (`PSPModel = 0`); physical
PSP-1000 hardware was not available. See
[09-milestone-1.md](09-milestone-1.md) for measurements, captures and limits.

Scope:

- Real PSP bootstrap: module info, exit callback, user-mode main loop, 256 KiB
  main stack, 60 Hz loop driven by vblank.
- GU renderer foundation: two 5650 framebuffers (stride 512), no depth, 2D
  sprite vertices, nearest filtering, scissor rectangles, static 128 KiB
  display list, alpha blending setup.
- Platform input: PSP pad read once per frame, logical actions, edge and
  repeat detection.
- Graphics basics: texture handles, sprite batching, tilemap drawing from a
  tileset, camera, layers.
- First layout: `FIELD` rectangles (320x240 map, 160x272 side panel, 320x32
  context strip), font rendering, cursor sprite.
- Static placeholder map (original art, generated for development) larger than
  the viewport, with terrain variety. Placeholder unit sprites in two teams.
- Cursor navigation over the grid, camera follow and clamping, unit hover and
  selection; side panel shows unit or terrain data. Palette swaps, range
  overlays and action menus are not part of M1.
- Original placeholder art may be embedded or loaded through a minimal
  temporary path. It must be replaced by converter output in M3.

Exit checks:

- `make check` and `make psp` pass.
- `build/psp/EBOOT.PBP` runs on a PSP-1000 or a clearly named emulator
  (PPSSPP with PSP-1000 settings named with its version).
- Tilemap scrolls with the cursor over edges; camera clamps at map bounds.
- Cross selects a player unit; side panel changes; Start does nothing yet.
- Frame time and memory boot log are captured; target is 60 fps at 222/222/111
  or the measured numbers are recorded before optimization.

Milestone 1 results: all exit checks above passed in PPSSPPHeadless v2.0.2
(PSP-1000 config). `make check` and `make psp` pass; memory and VRAM boot logs
match the tables in [02-psp-graphics-and-memory.md](02-psp-graphics-and-memory.md);
the 12-second real-time run held 59.9 fps with zero dropped vblanks. Real
PSP-1000 timing is still open.

### Milestone 2: Tactical systems

**Status (2026-12-28): complete.** Version `0.3.0-m2`. Verified in
PPSSPPHeadless v2.0.2 with the PSP-1000 profile (`PSPModel = 0`); physical
PSP-1000 hardware was not available. See
[10-milestone-2.md](10-milestone-2.md) for measurements, captures and limits.

Scope:

- `map/`: Dijkstra reachable tiles, paths, terrain costs, blocking rules,
  attack-range helpers.
- `units/`: runtime unit records, stat resolution, inventory instances,
  durability, equipment, acted flags, defeat removal.
- `combat/`: preview and deterministic resolution with events, hit/crit/damage
  formulas, counterattack, weapon breaking, XP, level-up.
- Turn manager: player and enemy phases, End Turn, acted reset, victory and
  defeat checks with defeat-first order.
- Basic AI: attack scoring, destination tie-breaks, no-attack movement with a
  distance field, waiting when no useful action exists.
- UI flow: FREE, MOVE_SELECT, ACTION_MENU, TARGET_SELECT, ITEM_LIST, movement
  range overlays, path dots, forecast with `FORECAST` layout, phase banners,
  hit flashes and floating numbers. Items can be used if item data is present.
- Host test suite for rules, including the worked example and fixed-seed
  combat, AI choices, objectives and save snapshot data structure.

Exit checks:

- A full battle on the test map can be played from start to result, including
  enemy turns, victory and defeat.
- Host tests pass for movement, combat, XP, items, AI, turn order and
  objectives.
- The same battle runs on PSP-1000 or a named emulator at interactive speed.
- No rule code includes PSPSDK headers.

Milestone 2 results: all exit checks above passed in PPSSPPHeadless v2.0.2
(PSP-1000 config). `make check` runs nine host tests and the examples
validator; `make psp` builds without warnings. A full battle reached victory
on turn 6 and defeat on turn 11, including enemy turns, items, forecast,
counters, effects and result restart. The battle arena uses 83,940 B of its
524,288 B cap on PSP. A 12-second busy run held 59.9 fps with zero dropped
vblanks. Real PSP-1000 timing is still open; save/load, title and dialogue
remain Milestone 5 scope.

### Milestone 3: Asset converter

Scope:

- Python package `tools/assetconv/assetconv/` with the core described in
  [04-converter-architecture.md](04-converter-architecture.md):
  loaders, crop, nearest resize, grid slicing, auto detection, sheet
  assembly, palettes, five texture formats, packing, metadata, manifest,
  batch and validation.
- Tkinter GUI: source preview with zoom and checkerboard, frame grid and
  detection boxes, frame strip, animation editor and playback, format and
  palette controls, size estimates and warnings, export, batch window,
  validation log.
- CLI: `gui`, `batch`, `validate`, `convert`.
- Unit tests for encoders, palettes, slicing, metadata, batch transactions and
  determinism.
- Runtime asset loader on PSP: parse metadata JSON, check byte sizes, copy
  `texture.bin` and `palette.bin` to VRAM, load palettes, and play clips.
- Replace temporary M1 placeholder loading with converted assets. Demonstrate
  the sprite-sheet workflow with a custom original sheet.

Exit checks:

- Converter tests pass under `make tools-test`.
- Batch conversion of the example sheet regenerates identical bytes and leaves
  `assets/source/` unchanged.
- GUI opens, imports PNG with transparency, JPEG, BMP and TGA, previews
  quantized frames, and plays an animation.
- A custom sprite sheet is converted, its metadata exported, and the
  animation is shown running in the PSP game on PSP-1000 or a named emulator.
- No engine source edit is needed to change frames, animations or texture
  format for that asset.

### Milestone 4: Content pipeline

Scope:

- Vendor a small single-file JSON parser (cJSON, MIT license) under
  `third_party/cjson/`; isolate it behind the content module.
- `content/`: load `content/project.json`, asset manifest, asset metadata and
  every listed definition; build the registry in the 2,048 KiB content arena;
  validate every rule in [05-content-format.md](05-content-format.md).
- Error reporting: up to 32 collected errors in the log, error screen with up
  to 12 errors, and fatal scene asset load errors.
- Scene asset preloading and VRAM arena accounting using converted assets.
- Move the demo data (classes, units, weapons, items, terrain, maps, dialogue,
  animation definitions) into `content/`. Engine source no longer names demo
  IDs.
- Host tests for valid loading, every validation error class, malformed JSON,
  missing references, malformed maps and arena overflow.
- `make psp-dist` staging folder for Memory Stick installation.

Exit checks:

- The M2/M3 test battle runs with all its data loaded from JSON.
- Changing a unit, class, map, weapon or dialogue in JSON changes the game
  without recompiling.
- Adding a new unit and class that use an existing spritesheet, and placing
  them in a map, works with JSON edits only.
- Invalid content shows a clear error with file and field; no battle starts.
- Content arena use is logged and below budget.

### Milestone 5: Original playable demo

Scope (working title: **Tactica: The Hollow Watch**):

- Original title screen using a converted title image and menu (New Game,
  Continue, slot list).
- Original scenario on the Old Watchtower map: 24x16 tiles, five terrain
  types (plain, forest, hill, water, ruin wall), patrol path tile variant.
- At least three player units: Rin (Wayfinder), Toma (Warden), and a third
  ranged or support unit. At least two enemy unit types: Hollow Raider and
  Tower Archer, with more than one raider deployed.
- Intro, victory and defeat dialogues with portrait use.
- Complete player flow: movement, attack, items, wait, forecast, danger range,
  cancel, End Turn, map menu.
- AI enemy phase, phase banners, hit effects, damage numbers, defeat removal.
- Victory and defeat conditions, result overlays, return to title.
- Save system: 3 slots, save from map menu, Continue from title, CRC and
  schema validation, bad-save rejection.
- All demo artwork is original. Initial demo art may be simple placeholder
  pixel art made for this project. Source art lives in `assets/source/`,
  specs in `assets/specs/`, outputs in `assets/runtime/`.

Exit checks:

- From a clean build: `make check`, `make assets`, `make psp` pass.
- Play a full battle on PSP-1000 or a named emulator from title to victory,
  including intro dialogue and result dialogue.
- Trigger defeat and see the defeat dialogue and result screen.
- Save in a slot, quit to title, Continue, and confirm units, positions, HP,
  items, turn, acted flags and RNG-dependent outcomes continue correctly.
- Exercise every terrain type and both enemy types.
- Corrupt or truncate a save file and confirm a readable error with the title
  screen still usable.
- Save files and converted assets are separate from `EBOOT.PBP`; replacing a
  content JSON file changes the game without rebuilding the EBOOT.

### Milestone 6: Optimization and polish

Scope:

- Profile on real PSP-1000 and PPSSPP: frame time sections, vblank drops, RAM
  and VRAM high-water marks, arena use, texture sizes, number of draw calls.
- Fix only measured bottlenecks. Evaluate, in order: texture switches, CLUT
  reloads, display list size, T4/T8 use, swizzled textures, atlas packing,
  static panel caching. Measure before and after each change.
- Audio module: basic sound effects and music within the 768 KiB buffer
  budget; graceful silence if audio initialization fails. Audio must never
  block the 60 Hz loop.
- Interface polish: clearer cursor, range legend, disabled command styling,
  text speed, animation speed setting, save slot summaries, loading and error
  screens.
- Converter polish: responsive preview, helpful validation messages, batch
  report, additional tested formats (GIF, WebP, TIFF, PPM).
- Finish documentation: build instructions, asset format, content format,
  converter guide, engine API notes and troubleshooting.
- Write the performance and compatibility report with the test devices,
  emulator versions, build settings and measured numbers.

Exit checks:

- Frame budget table in [02-psp-graphics-and-memory.md](02-psp-graphics-and-memory.md)
  is met on PSP-1000, or remaining exceptions are documented with numbers.
- Main RAM and VRAM budget logs stay within their tables throughout title and
  battle.
- Full playthrough, save/load and defeat path are checked on PSP-1000 or a
  named emulator after the final optimization.
- Final deliverables (section 5) exist and match the documentation.

## 4. Verification plan

### 4.1 Automated checks

| Layer | Tool | Runs on |
| --- | --- | --- |
| Engine rules and utilities | C host tests linked with `libtactica_core.a` | Linux host, every `make check` |
| Content/asset examples and specs | `validate_examples.py` and converter validator | Linux host |
| Converter core | Python `unittest` | Linux host, every `make tools-test` |
| PSP build | `make psp`, `psp-check` | Linux host with PSPDEV |
| Static memory limits | Arena high-water logs, compile-time caps, VRAM load checks | PSP build / emulator |

### 4.2 Runtime checks

- Primary: PSP-1000 (32 MB main RAM, 2 MB VRAM), running from a Memory Stick
  under current custom firmware. Record the model, firmware and install path.
- Secondary: PPSSPP set to PSP-1000 memory profile. Record the emulator
  version. Any result verified only in PPSSPP must say so.
- Milestone 1 and 2 runtime checks: PPSSPPHeadless v2.0.2, appended config
  `[SystemParam]` / `PSPModel = 0`, EBOOT at
  `ms0:/PSP/GAME/TACTICA/EBOOT.PBP`. No physical PSP-1000 was available.
  Milestone 2 scripts plan the input timeline on the host with the engine
  library and the demo's seed, then replay it through `--press` and
  `--screenshot-at`; see `docs/verification/m2/`.
- Each milestone has a short manual script (what to press, what to look for).
  Screenshots or short notes are kept with the milestone report.
- A feature is "tested" only after the check passed on the named target. If
  only the build was run, say "builds, not run".

### 4.3 Performance measurement method

- Use `sceRtcGetCurrentTick` around logic, presentation, and GE flush/sync;
  read vblank count over 5-second windows.
- Log arena sizes and free bytes at boot and on scene changes.
- Test a quiet field frame and a busy frame (movement range, danger range,
  many units, effects).
- Compare every optimization against the same scene and build flags.

## 5. Final deliverables checklist

| # | Deliverable | Planned output |
| --- | --- | --- |
| 1 | PSP tactical RPG engine | `engine/` with documented public headers |
| 2 | Native PSP EBOOT | `build/psp/EBOOT.PBP` of the demo |
| 3 | Original playable demo | `content/`, `game/`, original assets |
| 4 | Linux desktop asset converter | `tools/assetconv/` (GUI, CLI, batch, tests) |
| 5 | Documented asset formats | [03-asset-format.md](03-asset-format.md) and converter guide |
| 6 | Data-driven content pipeline | `content/` loader, validator and format in [05-content-format.md](05-content-format.md) |
| 7 | Example sprite sheets and converted assets | `assets/source/`, `assets/specs/`, `assets/runtime/` |
| 8 | Build instructions | [07-build-system.md](07-build-system.md) and README |
| 9 | Technical documentation | docs set, kept current with code |
| 10 | Performance and compatibility report | Added in Milestone 6; interim Milestone 1 results are in [09-milestone-1.md](09-milestone-1.md) |

Definition of success: a designer can draw artwork in a preferred drawing
application, import it into the desktop converter, export PSP-compatible
assets and metadata, define new content in JSON, and play that content in a
native 480x272 tactical RPG on a PSP-1000, without changing engine source
code.

## 6. Risks and mitigations

| Risk | Impact | Mitigation | Trigger / check |
| --- | --- | --- | --- |
| PSP hardware not available for a check | Results only in emulator; hardware bugs missed | State emulator clearly; keep PSP-1000 profile; do not claim hardware success; arrange hardware checks before M5 sign-off. M1 and M2 used PPSSPPHeadless v2.0.2 with `PSPModel = 0`; hardware is still open | Any milestone claiming PSP runtime success |
| PSPSDK/toolchain setup differences | Build fails on another machine | Record the tested PSPDEV release (v20261203) in the build doc; `make psp-check` gives clear errors; `-G0`, explicit paths | `make psp` on a fresh machine |
| VRAM too small for scene art | Scene load fails or needs formats changes | 1,024 KiB scene arena, T4/T8 formats, 256 KiB warning, preload size check; measure actual scene sets in M3/M5 | Scene load rejection or arena use above 1 MiB |
| Main RAM or arena overflow | Crash or missing feature | Fixed arenas with caps, boot logs, 4 MiB heap reserve; size checks on load | High-water log near budget |
| Fragmentation | Random allocation failures late in play | No general heap allocation after boot; VRAM arenas reset per scene; fixed inventory caps | Forbidden calls / arena overflow |
| Converter output differs from preview or engine | Art looks wrong or fails load | One shared conversion core for GUI and batch; byte-level encoder tests; golden assets; engine size checks | Converter unit tests, first PSP load of converted sheet |
| Indexed palette quality is poor for soft art | Ugly sprites in T4/T8 | Keep RGBA4444/RGBA8888 for soft art; preview quantized result; show color reduction count and warnings | Designer rejects preview |
| Scope growth (skills, branching, 3D, full battle cut-ins) | Demo not finished | Version 1 scope limits in [00-milestone-0.md](00-milestone-0.md); new rule types need explicit format bump | Change request outside listed kinds/enums |
| Text overflow | Unreadable or clipped dialogue | ASCII-only validator, 180 character cap, fixed 6 px advance wrapping, preview in UI; wrap test in M4 | Dialogue rendering check |
| AI stalls or repeats actions | Enemy phase hangs | One action per enemy per phase, acted flags, fixed iteration order, distance-field fallback, host tests with fixed scenarios | Enemy phase host test |
| Save corruption or incompatible content | Lost progress or crash | Versioned format, CRC32, size/schema checks, atomic temp write; reject without touching state | Save tests and manual corrupt-save test |
| Performance regression | Below 60 fps on PSP-1000 | Frame budget, per-section timing, busy-scene benchmark each milestone, optimize only measured costs | Frame time above 16.7 ms or dropped vblanks |
| Audio integration complexity | Blocks loop or adds memory pressure | Audio optional for demo; isolated module; fixed buffer budget; measure later | M6 audio check |

## 7. Immediate next step

Milestone 2 is complete and verified in PPSSPPHeadless v2.0.2 with the
PSP-1000 profile. The next step is Milestone 3: build the Linux desktop
asset converter (core library, Tkinter GUI, CLI, tests) and replace the
embedded placeholder art with converted runtime assets. A physical PSP-1000
check of the EBOOT remains open.
