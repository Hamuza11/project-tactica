# Engine Architecture

## 1. Goals and constraints

Project Tactica is a reusable tactical RPG engine for the Sony PSP. The demo
game is one user of the engine, not part of the engine itself.

Hard constraints:

- Runs on a PSP-1000: 32 MB main RAM, 2 MB VRAM, 480x272 screen.
- Native code built with PSPSDK. No interpreter or managed runtime.
- Gameplay logic does not include PSPSDK headers.
- Content changes (units, classes, weapons, items, terrain, maps, dialogue,
  animations) do not need an engine recompile.
- Combat, movement and AI are deterministic and testable on a Linux host.

## 2. Layers

```text
+--------------------------------------------------------------+
| game/                                                        |
| Demo entry point, title/battle wiring, demo-only helpers     |
| Uses engine public API. No PSPSDK headers in game logic.    |
+--------------------------------------------------------------+
| engine presentation and rules                                |
| ui/  dialogue/  save/  ai/  combat/  units/  map/            |
| Pure C. Depends on core and graphics/input/audio interfaces.|
+--------------------------------------------------------------+
| engine core                                                  |
| core/ (state stack, arenas, clock, events)                   |
| content/ (JSON registry, validation, lookup)                 |
+--------------------------------------------------------------+
| engine services                                              |
| graphics/  input/  audio/  + platform interface              |
+-------------------------------+------------------------------+
| platform/psp/                 | platform/host/               |
| PSPSDK: GU, sceCtrl, sceIo,   | File and time stubs for      |
| sceAudio, vblank              | host tests. No game window.  |
+-------------------------------+------------------------------+
```

Dependency rules:

1. Only `engine/src/platform/psp/` and the bootstrap `game/src/main_psp.c`
   include `<psp*.h>` headers.
2. `core/`, `map/`, `units/`, `combat/`, `ai/`, `content/` and `save/` use
   only the C standard library and engine headers. They do not draw pixels.
3. `ui/`, `dialogue/` and `graphics/` use the graphics API, not GU directly.
4. The `game/` layer never reaches into module-private headers. It uses
   `engine/include/tactica/` only.
5. A module does not call upward into a higher layer. For example, `combat/`
   emits events; `ui/` reads those events. Combat does not call UI code.

## 3. Directory layout

```text
engine/
  include/tactica/        Public headers by module (core.h, battle.h, ...)
  src/
    core/                 Boot, main loop, state stack, arenas, fixed clock
    platform/
      include/tactica/platform.h
      psp/                GU backend, PSP input, PSP files, vblank, clock
      host/               File and clock shims for tests
    graphics/             Texture handles, sprite batch, tilemap, font, animation
    input/                Logical buttons, edge detection, repeat
    audio/                SFX and music interface
    map/                  Grid, terrain lookup, camera, Dijkstra reachability, path
    units/                Runtime unit state, inventory, equipment, actions
    combat/               Preview, deterministic resolution, event records
    ai/                   Enemy action selection
    ui/                   Layout modes, panels, menus, cursor flow, forecast
    dialogue/             Line runner and dialogue box state
    save/                 Versioned save payload and checksum
    content/              Project loading, JSON registry, validation
game/
  src/                    PSP bootstrap and demo scenes
  include/                Demo-only headers
content/                  Game definitions in JSON
assets/source/            Original art files (inputs)
assets/specs/             Converter job specs
assets/runtime/           Converter outputs and metadata (runtime data)
tools/assetconv/          Desktop converter package (Milestone 3)
tools/scripts/            Host helper scripts
tests/host/               Host tests for pure logic and content
docs/                     Specifications
mk/                       Make fragments
```

During PSP development, the data root is the folder that holds `EBOOT.PBP`.
The installed layout on a Memory Stick is:

```text
ms0:/PSP/GAME/TACTICA/EBOOT.PBP
ms0:/PSP/GAME/TACTICA/content/project.json
ms0:/PSP/GAME/TACTICA/content/...
ms0:/PSP/GAME/TACTICA/assets/runtime/manifest.json
ms0:/PSP/GAME/TACTICA/assets/runtime/...
```

Host tests take a project root path as an argument. They do not need a PSP.

## 4. Module responsibilities

| Module | Owns | Does not own |
| --- | --- | --- |
| `core` | Boot order, frame loop, fixed 60 Hz logic tick, state stack, arenas, frame timing, event queue | Game rules, drawing details |
| `platform` | GU setup, display buffers, vblank wait, pad reads, file reads, save directory, clock, logging | Menu flow, content meaning |
| `graphics` | Texture handles and VRAM placement, sprite and tile drawing, layered render queue, font drawing, animation playback | Battle state, input decisions, camera |
| `input` | Logical actions (`confirm`, `cancel`, `cursor`, `menu`, `danger`) from PSP buttons; edge and repeat detection | What an action means in a menu |
| `audio` | Sound effect and music requests, audio channel budget | Gameplay decisions |
| `map` | Grid geometry, terrain costs/bonuses, Dijkstra reachable set, path reconstruction, map bounds, pixel camera follow and clamping | Unit stats, UI overlays |
| `units` | Runtime unit records, resolved stats, HP/XP, inventory instances, durability, equipment, acted flag | Content file parsing, combat formulas |
| `combat` | Range checks, weapon compatibility, hit/crit/damage preview, deterministic strike and counter resolution, XP and level-up, event records | Input, drawing, RNG seeding source |
| `ai` | For each enemy: reachable set, target evaluation, destination choice, one action request | Executing rules (it calls combat/map/units) |
| `ui` | Layout modes and screen rectangles, side panel, context strip, action menu, target selection, forecast, turn banner, map menu | Rendering primitives, rules |
| `dialogue` | Current dialogue, line index, text wrapping state, advance/skip | Speaker portraits' pixels |
| `save` | Save payload layout, version, CRC32, slot metadata; snapshot and restore of battle state | Memory Stick path strings (platform layer provides them) |
| `content` | Project/manifest loading, definition registry, asset metadata, strict validation, error list, building a battle from a map | Runtime mutable state |

## 5. Data and ownership

There are four main data groups:

1. **Definitions (immutable).** Loaded from `content/project.json`, asset
   metadata and content files. Stored once in the content arena. Runtime
   objects refer to definitions by small IDs or pointers that stay valid for
   the whole session.
2. **Battle state (mutable).** The map's terrain grid, runtime unit records,
   turn number, phase, acted flags, RNG state and battle result. Only battle
   functions change it. UI reads it.
3. **Presentation state (mutable).** Current screen state, cursor tile,
   selected unit, movement path preview, open overlay, animation timers,
   camera position. It never decides combat results.
4. **Resources (owned by graphics/audio).** VRAM textures, CLUTs, staging
   buffers. Owned through handles; scenes release their resources on exit.

Battle functions follow a simple model:

- `battle_move_unit(state, unit, destination)` validates and applies a move,
  marks the unit as moved but not yet acted.
- `battle_use_item(state, unit, inventory_index)` validates and applies a
  healing item, marks the unit acted.
- `battle_wait(state, unit)` marks the unit acted.
- `battle_end_player_phase(state)` ends the player phase.
- `combat_resolve(state, attacker, defender, events, event_cap)` applies one
  attack (primary strike and possible counter), consumes RNG and returns
  ordered events.
- `battle_check_objectives(state)` returns `ongoing`, `victory` or `defeat`.

Every action that changes battle state ends with an objective check. If the
result is not `ongoing`, the battle is frozen and the game moves to the
result flow.

## 6. Frame loop

The main loop is single-threaded, apart from a possible platform audio feed
thread. One frame does this:

1. Read input once (edge-triggered actions plus held directions).
2. Advance the fixed 60 Hz logic tick. Each vblank normally gives one tick.
   If a frame is late, catch up by at most two ticks, then drop extra time
   instead of spiralling.
3. Update the active state and any overlays (menus, dialogue, forecast).
   Animations advance in milliseconds based on the tick count.
4. Build the frame's draw list and submit it to the renderer.
5. Present the back buffer and wait for vblank.

Logic does not use frame delta values for rules. A move, strike or AI choice
gives the same result at 30 or 60 frames per second. Only visual timers
(cursor pulse, movement tween, text reveal, flashes) use time.

### State stack

```text
App
 |- TitleState
 |    |- SaveSlotOverlay (Continue)
 |- BattleState
 |    |- DialogueOverlay (intro / victory / defeat)
 |    |- MapMenuOverlay (Resume / Save / End Turn / Quit)
 |    |- SaveSlotOverlay
 |    |- ResultOverlay (victory / defeat; after result dialogue)
 |- ErrorState (missing content, bad save, load failure)
```

A state has `enter`, `leave`, `update` and `draw`. Overlays receive input
first. The state below an overlay can be paused or still drawn depending on
the overlay. For example, the dialogue box pauses the battlefield and draws it
dimmed behind the box.

## 7. Arenas and memory rules

Engine memory is reserved at boot. After that, normal play performs no
general-purpose heap allocation.

| Arena | Size cap | Lifetime | Contents |
| --- | --- | --- | --- |
| Display list | 128 KiB | Boot | One aligned GU command list used every frame |
| Content arena | 2,048 KiB | Project load | Parsed registry, file scratch, content strings |
| Battle arena | 512 KiB | Battle start to battle end | Grid, units, inventory instances, event records |
| Asset metadata arena | 512 KiB | Boot | Parsed manifest and asset metadata, resource handles |
| Main-RAM asset/staging arena | 1,024 KiB | Scene | File staging, audio sample data, non-VRAM data |
| Audio buffers | 768 KiB | Boot | Music and sound buffers |
| UI/dialogue/save buffers | 384 KiB | Boot | Text wrapping, menu state, save staging |
| Scene transition spare | 1,024 KiB | Boot | Temporary loading space between scenes |
| Heap safety reserve | 4,096 KiB | Boot | Not allocated in normal play |

Rules:

- All arenas are aligned. Sizes are fixed by the memory budget in
  [02-psp-graphics-and-memory.md](02-psp-graphics-and-memory.md).
- A module gets its memory from its arena and checks for overflow. A full
  arena returns an error; it never corrupts adjacent memory.
- VRAM is separate. Pinned textures live in a 128 KiB region. Scene textures
  live in a 1,024 KiB region that is reset between scenes. CLUTs use a 64 KiB
  pool. Details are in section 7 of the graphics document.
- Assets referenced by a scene are preloaded before the scene starts. No
  Memory Stick read happens during a turn, menu or animation.

## 8. Coordinates and units

| Space | Origin | Unit | Notes |
| --- | --- | --- | --- |
| Screen | Top-left | Pixel | x right, y down. 0..479, 0..271. |
| Map tile | Top-left of map | Tile | Integer `(tx, ty)`. |
| Map world | Top-left of map | Pixel | `tx * tile_size`, `ty * tile_size`. |
| Camera | Top-left of map viewport | Pixel | Clamped to `[0, map_pixels - viewport]`. Screen point = world point - camera. |
| Unit anchor | Bottom-center of its tile | Pixel | `(tx * tile_size + tile_size / 2, (ty + 1) * tile_size)`. |
| Texture | Top-left | Texel | Frames are rectangles in the sheet. GU vertex UVs are texel coordinates. |
| Sprite origin | Top-left of a frame | Pixel | Asset `origin` is the point of the frame placed on the anchor. Frame `offset` shifts it. |
| Time | Engine boot | Millisecond tick | Animation timers use ms. Rules do not depend on time. |

All drawing coordinates are integer pixels. `tile_size` is a map property and
is 16 pixels in the demo. The renderer does not assume a fixed tile size.

## 9. Determinism and randomness

- Gameplay stats, damage, hit, critical, range and AI scores use integers.
  Floating point is allowed only for presentation (camera easing, fades).
- Random numbers come from one explicit xorshift32 state stored in
  `BattleState` and in save files. The seed is passed to `battle_init`, so
  tests use a fixed seed.
- Resolutions draw rolls in one fixed order. The exact order is in
  [06-gameplay-rules.md](06-gameplay-rules.md).
- AI iterates units and candidate tiles in a fixed order and breaks ties by
  documented rules. It does not read wall-clock time.
- Host tests compare event lists and state snapshots for fixed inputs.

## 10. RNG

```c
static uint32_t rng_next(uint32_t *state)
{
    uint32_t x = *state;
    x ^= x << 13;
    x ^= x >> 17;
    x ^= x << 5;
    *state = x;
    return x;
}
```

The seed must not be zero. A percent roll is `rng_next(state) % 100`.

## 11. Error handling

| Error kind | Handling |
| --- | --- |
| Project or content validation error | Collect errors as `file:field: message`. Show up to 12 errors on the error screen and log all to `stdout` (PPSSPP) or PSPLink. Do not start a battle. |
| Missing or bad asset file | Fatal load error before the scene starts. Report asset ID, file and reason (missing, wrong size, bad format version, `swizzled=true`). |
| Arena or VRAM full | Fatal load error naming the pool and requested bytes. Never draw with a dangling handle. |
| Bad save file | Reject with a message. Do not overwrite the file. Title screen remains usable. |
| Unexpected state in rules | Return an error code from the function and log it. Do not use `assert` for user data. Host tests use the same error codes. |

## 12. Save system

The save system writes small binary files, one per slot, through platform
file calls. The directory is `ms0:/PSP/SAVEDATA/TACTICA_DEMO/` on PSP. Host
tests use a temporary directory.

File layout:

```text
offset  size  field
0       4     magic "TACS"
4       2     format version (1)
6       2     payload bytes
8       4     CRC32 of payload
12      N     payload (little-endian fields)
```

The payload stores:

- map definition ID, turn number, phase;
- RNG state;
- for each deployed unit: definition ID, team, tile x/y, level, XP, current
  HP, resolved stats (including current max HP), acted flag, alive flag,
  inventory entries (definition ID, remaining uses, kind), equipped inventory
  index or `0xFF`;
- nothing else. Objectives, terrain and definitions come from content.

Loading validates magic, version, length and CRC32 first, then rebuilds the
battle from content and checks that every saved tile is inside the map and
that unit counts and inventory sizes fit the battle arena. A failed load
leaves the current state unchanged.

Writes go to `slotN.tmp`, are read back and checked, then replace `slotN.sav`
by remove and rename. There are 3 slots. Saving is allowed only during the
player phase with no unit action pending (the FREE cursor state). The map
menu and its save-slot overlay are the only overlays open during a save.

## 13. Reuse boundary: engine versus demo

The engine never refers to demo IDs such as `rin`, `old_watchtower` or
`demo_hero`. The demo provides:

- `game/src/main_psp.c`: PSP bootstrap and project root selection.
- `game/src/demo_app.c`: title flow, loading `content/project.json`, starting
  the demo map, and demo-specific screen wiring.
- `content/` and converted assets.

To build a different tactical RPG with this engine, a developer replaces
`content/`, `assets/` and the small `game/` wiring, or runs the engine with a
different project root. Adding units, classes, weapons, items, terrain, maps
and dialogue does not touch engine source. Adding a new rule (for example a
new item effect type) does touch the engine and needs a format version
change; the supported rule set is listed in
[05-content-format.md](05-content-format.md) and
[06-gameplay-rules.md](06-gameplay-rules.md).

## 14. Public API outline

Exact signatures are written with each module in its milestone. The header
boundaries are:

| Header | Main responsibilities |
| --- | --- |
| `tactica/version.h` | Version string and numbers (present in Milestone 0) |
| `tactica/core.h` | `engine_init`, `engine_run`, `engine_shutdown`, state stack |
| `tactica/content.h` | Load project, validate, lookup definitions and assets |
| `tactica/battle.h` | Build battle from map, actions, phase end, objectives |
| `tactica/map.h` | Reachable tiles, path reconstruction, terrain queries |
| `tactica/combat.h` | Preview and resolve strikes, XP, event records |
| `tactica/ai.h` | Choose and run one enemy action |
| `tactica/ui.h`, `tactica/dialogue.h` | Layout, panels, overlays, dialogue runner |
| `tactica/save.h` | Serialize, deserialize and validate snapshots |
| `tactica/graphics.h`, `tactica/input.h`, `tactica/audio.h` | Platform-facing services |

Headers contain plain C types and fixed-width integers. No PSPSDK type appears
in a public header.
