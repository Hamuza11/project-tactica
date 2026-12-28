# Milestone 0: Architecture and Technical Plan

## 1. Purpose

Milestone 0 fixes the technical direction of Project Tactica before gameplay
code is written. It answers these questions:

- How are engine systems separated and which code runs on host and PSP?
- How does the game use the PSP 480x272 screen and its 2 MB of video memory?
- How much main RAM and video RAM does each subsystem get on a PSP-1000?
- What is a runtime texture, what is a metadata file, and how does the engine
  load them?
- How does the desktop converter fit into the workflow?
- What does a content definition look like and how is it validated?
- How are gameplay rules deterministic and testable?
- How are host tests, the converter and native PSP EBOOTs built?

Milestone 0 does **not** implement gameplay, the converter or the demo
content. Those start in Milestone 1.

## 2. Deliverables

| Required milestone item | Where it is defined |
| --- | --- |
| Engine architecture | [01-architecture.md](01-architecture.md) |
| PSP graphics strategy | [02-psp-graphics-and-memory.md](02-psp-graphics-and-memory.md) sections 1-6 |
| Memory budget (main RAM and VRAM) | [02-psp-graphics-and-memory.md](02-psp-graphics-and-memory.md) section 7 |
| Asset format specification | [03-asset-format.md](03-asset-format.md) |
| Desktop converter architecture | [04-converter-architecture.md](04-converter-architecture.md) |
| Content format specification | [05-content-format.md](05-content-format.md) |
| Gameplay rules (movement, combat, AI, UI, save) | [06-gameplay-rules.md](06-gameplay-rules.md) |
| Build system | [Makefile](../Makefile), [mk/](../mk/), [07-build-system.md](07-build-system.md) |
| Milestone plan, risks and verification plan | [08-roadmap-and-verification.md](08-roadmap-and-verification.md) |
| Executable specification examples | [docs/examples/](examples/), checked by [validate_examples.py](../tools/scripts/validate_examples.py) |

## 3. Key decisions

| # | Decision | Reason |
| --- | --- | --- |
| D1 | C11 for engine and game. PSP-specific C only in `engine/src/platform/psp/` and the bootstrap `game/src/main_psp.c`. | The PSP toolchain has a modern C compiler. Keeping PSPSDK calls behind a platform boundary lets battle logic run in host tests. |
| D2 | GNU Make is the build driver. Host builds use the system C compiler. PSP builds call PSPSDK's `build.mak` from `build/psp/`. | No new build dependency. PSPSDK's own EBOOT flow stays in use. Adding files does not require a new build tool. |
| D3 | Rendering uses GU 2D sprites only: two 16-bit framebuffers, no depth buffer, no 3D, nearest filtering. | Fits a 2D tile and sprite game, saves memory and keeps the renderer small. |
| D4 | Screen layout uses all 480x272 pixels. Baseline field layout: 320x240 map, 160x272 side panel, 320x32 context strip. Forecast and dialogue modes use a layout manager to resize or overlay regions. | Shows 20x15 tiles at 16 px per tile instead of stretching a GBA frame. Menus and text get dedicated space. |
| D5 | Textures are linear (not swizzled) in format version 1. Storage width and height are powers of two, 16 to 512. Textures live in VRAM. | Avoids swizzle bugs in the first playable milestones. Swizzling is added only if real PSP measurements show a need. |
| D6 | One padded texture per asset in version 1. The converter writes raw `texture.bin` (and `palette.bin` for indexed formats) plus a JSON metadata file. | A simple, testable pipeline. Atlas packing can be added later without changing asset IDs or content references. |
| D7 | Five texture formats are supported: RGBA8888, RGBA5551, RGBA4444, T4 and T8. Palettes are RGBA8888. | These are the native textures a 2D engine needs. T4/T8 give the largest VRAM savings per byte. |
| D8 | Content is strict JSON: one definition per file, IDs for references, unknown fields are errors, validation runs before a battle starts. | Data can change without recompiling. Errors point to a file and a field. No hidden defaults hide mistakes. |
| D9 | Gameplay uses integer math and an explicit xorshift32 RNG stored in the save file. Combat is resolved by pure functions that emit events. | Same inputs give the same result. Combat can be tested on the host without a PSP. |
| D10 | Engine memory uses fixed arenas allocated at boot. No general-purpose allocation runs during normal play. VRAM uses pinned assets plus a scene arena that is reset on scene changes. | Predictable memory use and no fragmentation on a 32 MB PSP-1000. |
| D11 | The desktop converter is a Python 3 application with a Tkinter GUI and Pillow image decoding. It shares its conversion core with a batch command and a CLI. | Simple Linux setup, good file format coverage, and one tested conversion path for GUI and batch use. |
| D12 | The target is the PSP-1000: 32 MB main RAM (24 MB user partition), 2 MB VRAM. The build never requests `PSP_LARGE_MEMORY`. Extra RAM on later models is not used. | The demo must run on the first PSP model. Later models are only a compatibility check. |

## 4. Scope limits for version 1

These limits keep the first complete game small. They are documented so the
content format and engine code do not quietly grow around them.

- 2D display only. No 3D, no mipmaps, no multi-clut, no swizzled textures.
- Map grid is one ground tile layer. Terrain, movement cost and visuals come
  from characters in the map rows. Extra visual layers, if needed later, are
  a format version change.
- Teams are `player` and `enemy`. Neutral units are not in version 1.
- Combat has one strike and at most one counterattack. No doubling, no weapon
  triangle, no skills, no promotion.
- Items only restore HP to the user.
- Dialogue is linear. There are no branches or choices.
- Combat effects play in the battlefield view. There is no separate full-screen
  battle cut-in. The combat forecast widens the side panel; dialogue overlays
  the screen.
- Audio has a module boundary in the architecture but is scheduled for later
  milestones. The demo does not depend on sound.
- The converter supports one texture per asset and no atlas packing in
  version 1.

## 5. Verification done for Milestone 0

Performed in the development environment on 2026-12-28:

| Check | Command | Result |
| --- | --- | --- |
| Host build and version test | `make test` | Passed: `version test ok: 0.1.0-m0` |
| Example content and asset metadata | `make examples` | Passed: 6 assets, 22 definitions, 1 animation binding |
| PSP EBOOT build | `make psp` with PSPDEV v20261203 and `psp-gcc` 15.2.0 | Passed: `build/psp/EBOOT.PBP` built (about 134 KiB) through `psp-fixup-imports`, `mksfoex` and `pack-pbp` |
| Converter tool check | `make doctor` | Reports Tkinter and Pillow missing in this environment; the converter is not built yet |

Limits of this verification:

- The EBOOT was built, not run. It was not executed on a PSP-1000 or in an
  emulator. Runtime display, input and hardware behavior start in Milestone 1.
- No gameplay, converter or game content exists yet. The examples are
  specifications, not playable content.

## 6. Exit criteria and next step

Milestone 0 is complete when the architecture, formats, budgets, converter
plan, content plan and build system exist and the build/example checks pass.
That is the state of this repository.

The next step is Milestone 1: a native EBOOT that draws a tilemap, moves a
camera and grid cursor, reads the PSP pad and lets the player select a unit.
See [08-roadmap-and-verification.md](08-roadmap-and-verification.md).
