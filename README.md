# Project Tactica

Project Tactica is a native 16:9 tactical RPG engine for the original Sony PSP
(PSP-1000 baseline) and an original playable strategy RPG demo. The gameplay
structure takes inspiration from Fire Emblem on the Game Boy Advance. The
engine, world, characters, art and story are original. This is not a Fire
Emblem recreation and it uses no Fire Emblem assets.

**Current status: Milestone 2 complete.** The PSP EBOOT is now a playable
battle: grid movement with blue move range, red threat range and path dots;
action menu (Attack, Item, Wait, Cancel); target selection with the `FORECAST`
layout; deterministic combat with counters, hits, misses, weapon uses, XP and
level-up; healing items; enemy AI with phase banners, movement tweens, hit
flashes and floating numbers; map menu (Resume, End Turn); danger range
overlay on Triangle; victory and defeat result overlays with a new-battle
restart. A full battle was played to victory (turn 6) and to defeat (turn 11)
in **PPSSPPHeadless v2.0.2** with the PSP-1000 profile (`PSPModel = 0`), not
on physical PSP-1000 hardware. Save/load, title screen and dialogue arrive in
Milestone 5.

## Milestone 2 deliverables

| Deliverable | Document / artifact |
| --- | --- |
| Playable battle EBOOT | `build/psp/EBOOT.PBP` after `make psp` |
| Milestone 2 report and verification captures | [docs/10-milestone-2.md](docs/10-milestone-2.md), [docs/verification/m2/](docs/verification/m2/) |
| Rules modules: grid and reach, units, battle, combat, AI, UI helpers | `engine/include/tactica/{map,units,battle,combat,ai,ui}.h`, `engine/src/{map,units,battle,combat,ai,ui}/` |
| Host tests for Milestone 2 rules | `tests/host/{m2_fixture.h,test_map.c,test_combat.c,test_battle.c,test_ai.c,test_ui.c}` |
| Demo battle flow, overlays, effects and panels | `game/src/demo_app.c` |

## Milestone 1 deliverables

| Deliverable | Document / artifact |
| --- | --- |
| Milestone 1 report and verification captures | [docs/09-milestone-1.md](docs/09-milestone-1.md), [docs/verification/m1/](docs/verification/m1/) |
| PSP bootstrap, GU renderer, input, camera, battlefield logic | `game/src/`, `engine/include/tactica/`, `engine/src/` |
| Original placeholder art and generator | [tools/scripts/gen_m1_placeholder.py](tools/scripts/gen_m1_placeholder.py), `game/src/demo_assets.c` |
| Build system and host tests | [docs/07-build-system.md](docs/07-build-system.md), [Makefile](Makefile), `tests/host/` |

## Milestone 0 foundation

| Deliverable | Document |
| --- | --- |
| Architecture and technical plan | [docs/00-milestone-0.md](docs/00-milestone-0.md), [docs/01-architecture.md](docs/01-architecture.md) |
| PSP graphics strategy and memory budget | [docs/02-psp-graphics-and-memory.md](docs/02-psp-graphics-and-memory.md) |
| Asset format specification | [docs/03-asset-format.md](docs/03-asset-format.md) |
| Desktop converter architecture | [docs/04-converter-architecture.md](docs/04-converter-architecture.md) |
| Content format specification | [docs/05-content-format.md](docs/05-content-format.md) |
| Battle, combat, AI, UI and save rules | [docs/06-gameplay-rules.md](docs/06-gameplay-rules.md) |
| Roadmap, risks and verification plan | [docs/08-roadmap-and-verification.md](docs/08-roadmap-and-verification.md) |
| Machine-checked JSON examples | [docs/examples/](docs/examples/), [validate_examples.py](tools/scripts/validate_examples.py) |

## Quick start

```sh
make doctor       # show host, converter and PSP toolchain status
make test         # build and run the 9 host tests
make examples     # validate the JSON specification examples
make check        # run the host tests and example validation
make clean        # remove build output
```

The PSP build needs the [PSPDEV](https://pspdev.github.io/) toolchain:

```sh
export PSPDEV=/path/to/pspdev
export PATH="$PSPDEV/bin:$PATH"
make psp          # writes build/psp/EBOOT.PBP
```

`build/psp/EBOOT.PBP` is the Milestone 2 battle demo on the Old Watchtower
map (Rin, Toma, two Hollow Raiders, one Tower Archer; fixed seed
`0x02F6E2B1`). On the PSP pad:

| Input | Action |
| --- | --- |
| D-pad or analog nub | Move the cursor or menu highlight |
| Cross | Select a unit, confirm a destination, confirm a command, use an item, attack, advance the result |
| Circle | Cancel or go back; in the action menu it undoes the move |
| Triangle (free cursor) | Toggle the danger range overlay |
| Start (free cursor) | Open the map menu (Resume, End Turn) |

The EBOOT embeds temporary original placeholder art until the Milestone 3
converter replaces it. Save/load, the title screen and dialogue are Milestone
5 scope.

The desktop converter is planned for Milestone 3. It will use Python 3,
Tkinter and Pillow. `make tools-check` checks those dependencies now; the
converter itself arrives in Milestone 3.

## Repository layout

```text
content/                 Game definitions (JSON); added in Milestone 4
engine/include/tactica/  Public engine headers
engine/src/              Engine modules (core, platform, graphics, ...)
game/                    Demo entry point and game-specific glue
assets/source/           Original source artwork (never changed by tools)
assets/specs/            Converter job definitions
assets/runtime/          Converted assets and metadata (generated)
tools/assetconv/         Linux desktop asset converter (Milestone 3)
tools/scripts/           Host helper scripts: doctor, example validator, placeholder art generator
tests/host/              Native host tests
docs/                    Technical documentation, milestone reports and verification captures
mk/                      Makefile fragments for host, tools and PSP builds
build/                   Generated output (ignored by git)
```

Planned milestone sequence: see [docs/08-roadmap-and-verification.md](docs/08-roadmap-and-verification.md).
