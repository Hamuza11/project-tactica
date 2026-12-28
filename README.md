# Project Tactica

Project Tactica is a native 16:9 tactical RPG engine for the original Sony PSP
(PSP-1000 baseline) and an original playable strategy RPG demo. The gameplay
structure takes inspiration from Fire Emblem on the Game Boy Advance. The
engine, world, characters, art and story are original. This is not a Fire
Emblem recreation and it uses no Fire Emblem assets.

**Current status: Milestone 0 complete.** This milestone contains the
architecture and technical plan, the build system, specification examples and
a build smoke test. It contains **no gameplay yet**.

## Milestone 0 deliverables

| Deliverable | Document |
| --- | --- |
| Architecture and technical plan | [docs/00-milestone-0.md](docs/00-milestone-0.md), [docs/01-architecture.md](docs/01-architecture.md) |
| PSP graphics strategy and memory budget | [docs/02-psp-graphics-and-memory.md](docs/02-psp-graphics-and-memory.md) |
| Asset format specification | [docs/03-asset-format.md](docs/03-asset-format.md) |
| Desktop converter architecture | [docs/04-converter-architecture.md](docs/04-converter-architecture.md) |
| Content format specification | [docs/05-content-format.md](docs/05-content-format.md) |
| Battle, combat, AI, UI and save rules | [docs/06-gameplay-rules.md](docs/06-gameplay-rules.md) |
| Build system and toolchain | [docs/07-build-system.md](docs/07-build-system.md), [Makefile](Makefile), [mk/](mk/) |
| Roadmap, risks and verification plan | [docs/08-roadmap-and-verification.md](docs/08-roadmap-and-verification.md) |
| Machine-checked JSON examples | [docs/examples/](docs/examples/), [validate_examples.py](tools/scripts/validate_examples.py) |

## Quick start

```sh
make doctor       # show host, converter and PSP toolchain status
make test         # build and run the host C build smoke
make examples     # validate the JSON specification examples
make check        # run both checks above
make clean        # remove build output
```

The PSP build needs the [PSPDEV](https://pspdev.github.io/) toolchain:

```sh
export PSPDEV=/path/to/pspdev
export PATH="$PSPDEV/bin:$PATH"
make psp          # writes build/psp/EBOOT.PBP
```

At Milestone 0, `build/psp/EBOOT.PBP` is only a build smoke program. It prints
the engine version and has no gameplay. Milestone 1 replaces it with the first
playable battlefield.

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
tools/scripts/           Host helper scripts: doctor, example validator
tests/host/              Native host tests
docs/                    Technical documentation and specification examples
mk/                      Makefile fragments for host, tools and PSP builds
build/                   Generated output (ignored by git)
```

Planned milestone sequence: see [docs/08-roadmap-and-verification.md](docs/08-roadmap-and-verification.md).
