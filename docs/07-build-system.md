# Build System and Toolchain

## 1. Overview

GNU Make drives every build. There is one top-level [Makefile](../Makefile)
and five fragments in [mk/](../mk/):

| File | Purpose |
| --- | --- |
| `mk/config.mk` | Paths, compiler settings, explicit source lists |
| `mk/host.mk` | Host static library and native test programs |
| `mk/tools.mk` | Toolchain check and JSON example validation |
| `mk/psp.mk` | PSP target: pre-check, then inner make in `build/psp/` |
| `mk/psp_app.mk` | Inner makefile that includes PSPSDK's `build.mak` |

Outputs go under `build/`, which is ignored by git. `make clean` removes the
whole directory.

## 2. Prerequisites

Host work (Linux x86_64):

- GNU Make 4.x
- A C11 compiler (`cc` or `gcc`) with `ar`
- Python 3.10 or newer (standard library only for the current scripts)

PSP builds (Milestone 0 already builds a smoke EBOOT):

- [PSPDEV](https://pspdev.github.io/) toolchain, which contains PSPSDK,
  `psp-gcc`, `psp-fixup-imports`, `psp-strip`, `mksfoex` and `pack-pbp`.
- Tested release: **v20261203** (`psp-gcc` 15.2.0). Install that prebuilt
  release from <https://github.com/pspdev/pspdev/releases/tag/v20261203>
  (Ubuntu archive `pspdev-ubuntu-latest-x86_64.tar.gz`), or follow
  <https://pspdev.github.io/installation.html>. A newer release is allowed;
  record the version you use.
- Put `psp-config` in `PATH` and set `PSPDEV`:

```sh
export PSPDEV="$HOME/pspdev"            # folder that contains psp/ and bin/
export PATH="$PSPDEV/bin:$PATH"
psp-config --pspsdk-path
psp-gcc --version
```

Converter (Milestone 3 and later):

- Python 3.10 or newer, Tkinter and Pillow.
- Debian/Ubuntu: `sudo apt install python3-tk python3-pil`.
- Check with `make tools-check`.

No system packages are installed by the Makefile. Only `build/` is written.

## 3. Targets

Current targets in Milestone 0:

| Command | What it does |
| --- | --- |
| `make` or `make help` | Print the target list. |
| `make doctor` | Report host, converter and PSP toolchain status. Exit 0 if host basics pass, even when optional groups are missing. |
| `make host` | Build `build/host/libtactica_core.a` with the host compiler. |
| `make test` | Build and run `build/host/test_version`; prints `version test ok: 0.1.0-m0`. |
| `make examples` | Run `tools/scripts/validate_examples.py docs/examples`. |
| `make check` | Run `test` and `examples`. This is the main host check. |
| `make tools-check` | Run `doctor.py --require tools`; exits non-zero if Tkinter or Pillow is missing. |
| `make psp-check` | Run `doctor.py --require psp`; exits non-zero if the PSP toolchain is missing or incomplete. |
| `make psp` | Run `psp-check`, then build the PSP EBOOT smoke in `build/psp/`. |
| `make clean` | Remove `build/`. |

Planned targets, added with their features:

| Command | Milestone | What it will do |
| --- | --- | --- |
| `make tools-test` | M3 | Run the converter `unittest` suite without a display. |
| `make assets` | M3 | Run `python3 -m assetconv batch --project .` to regenerate `assets/runtime/`. |
| `make tools-gui` | M3 | Open the converter GUI on this project. |
| `make psp-dist` | M4/M5 | Stage `build/psp/dist/TACTICA/` with `EBOOT.PBP`, `content/` and `assets/runtime/`. |

## 4. Host build

`mk/host.mk` compiles each source with:

```text
cc -std=c11 -O2 -g -Wall -Wextra -Werror -pedantic
   -Iengine/include -MMD -MP -c <source> -o build/host/obj/<source>.o
```

- Warnings are errors on the host so risky code fails early.
- Header dependencies are tracked with `-MMD -MP`; changing a header rebuilds
  its users.
- Engine logic modules are archived into `build/host/libtactica_core.a`.
- Host tests are small C programs linked with that archive. They return 0 on
  success and print a short line. The first one is `tests/host/test_version.c`.

Host builds have no game window. They test rules, content parsing, save
round-trips, AI choices and other logic that does not need the GU. Visual
checks happen on PSP hardware or in an emulator.

## 5. PSP build

`make psp` first runs `psp-check`. It then creates `build/psp/` and runs a
recursive make with `mk/psp_app.mk`. That inner makefile sets:

```make
PSPSDK := $(shell psp-config --pspsdk-path)
TARGET := tactica
CFLAGS := -std=c11 -O2 -G0 -Wall -Wextra -Werror -I$(ROOT)/engine/include
EXTRA_TARGETS := EBOOT.PBP
PSP_EBOOT_TITLE := Project Tactica
PSP_FW_VERSION := 600
PSP_LARGE_MEMORY := 0
include $(PSPSDK)/lib/build.mak
```

and adds a pattern rule that compiles shared sources into `build/psp/obj/`.
PSPSDK's `build.mak` supplies the include and library paths, the linker
script, `psp-fixup-imports`, `mksfoex`, `psp-strip` and `pack-pbp`.

Outputs:

```text
build/psp/obj/...            PSP objects (with .d dependency files)
build/psp/tactica.elf        Unstripped linked ELF
build/psp/PARAM.SFO          EBOOT parameters, MEMSIZE=0 (no large memory)
build/psp/EBOOT.PBP          Packaged homebrew EBOOT
```

Key flags:

- `-G0` disables the small-data section. PSPSDK projects mix libraries with
  and without small data, and `-G0` avoids relocation surprises.
- `PSP_LARGE_MEMORY := 0` makes `build.mak` emit `MEMSIZE=0`. The build never
  asks for the 64 MB layout of later PSP models.
- `PSP_FW_VERSION := 600` targets current custom firmware and HEN setups.
- `PSP_EBOOT_TITLE := Project Tactica` sets the XMB title.
- Warnings are errors in the PSP build too.

### 5.1 PSP bootstrap and memory macros

`game/src/main_psp.c` declares:

```c
PSP_MODULE_INFO("ProjectTactica", 0, 0, 1);
PSP_MAIN_THREAD_ATTR(THREAD_ATTR_USER);
PSP_HEAP_SIZE_KB(-1);
PSP_HEAP_THRESHOLD_SIZE_KB(4096);
```

- With current PSPSDK, a negative heap size gives newlib the largest free
  block minus `PSP_HEAP_THRESHOLD_SIZE_KB`. Keeping 4,096 KiB outside the heap
  reserves room for thread stacks, I/O buffers and firmware dialogs.
- On a PSP-1000 the user partition is 24 MiB. Milestone 0's smoke program is
  tiny; later milestones allocate the fixed arenas from the budget in
  [02-psp-graphics-and-memory.md](02-psp-graphics-and-memory.md).
- The main thread uses the default stack in Milestone 0. Milestone 1 adds
  `PSP_MAIN_THREAD_STACK_SIZE_KB(256)` and the real exit callback thread.

### 5.2 Milestone 0 EBOOT is a smoke program

The Milestone 0 EBOOT prints:

```text
Project Tactica
Milestone 0 build smoke
Engine 0.1.0-m0
Display 480x272, PSP-1000 baseline
This EBOOT has no gameplay.
```

and then sleeps. It proves that the toolchain, EBOOT packaging and shared
engine core link on PSP. It has no graphics loop, input or game content. It is
replaced by the real game loop in Milestone 1.

## 6. Source lists and adding files

`mk/config.mk` keeps explicit source lists. There are no wildcards.

| Variable | Used by | Meaning |
| --- | --- | --- |
| `ENGINE_CORE_SOURCES` | host library, PSP | Shared C sources that compile on host and PSP |
| `HOST_TEST_SOURCES` | host tests | Host-only test programs |
| `PSP_GAME_SOURCES` | PSP | PSP bootstrap and demo wiring |
| `PSP_PLATFORM_SOURCES` | PSP | PSP-specific platform backend sources (empty in Milestone 0) |
| `PSP_ENGINE_SOURCES` | PSP | `ENGINE_CORE_SOURCES` plus `PSP_PLATFORM_SOURCES` |

When a milestone adds engine code:

1. Add pure logic sources to `ENGINE_CORE_SOURCES`. They must compile with
   both the host flags and the PSP flags.
2. Add PSP platform sources to `PSP_PLATFORM_SOURCES` (for example
   `engine/src/platform/psp/psp_gfx.c`). Host test shims go into a host-only
   list when tests need them.
3. Add host test programs to `HOST_TEST_SOURCES` and a rule in `mk/host.mk`
   that links and runs them.
4. Run `make clean` after changing source lists, then `make check` and
   `make psp`.

Engine headers live in `engine/include/tactica/`. Platform code includes
PSPSDK headers; no other engine code does.

## 7. Installing and running on PSP (later milestones)

Installation layout on a Memory Stick:

```text
ms0:/PSP/GAME/TACTICA/EBOOT.PBP
ms0:/PSP/GAME/TACTICA/content/project.json
ms0:/PSP/GAME/TACTICA/content/...
ms0:/PSP/GAME/TACTICA/assets/runtime/manifest.json
ms0:/PSP/GAME/TACTICA/assets/runtime/...
```

For Milestone 0, only `EBOOT.PBP` is needed:

1. Copy `build/psp/EBOOT.PBP` to `ms0:/PSP/GAME/TACTICA/EBOOT.PBP` (create
   the folder if needed).
2. On custom firmware, launch it from the Game menu. Homebrew runs in user
   mode; no kernel-mode code is required.
3. PPSSPP can open `build/psp/EBOOT.PBP` directly.

Do not place `content/` or `assets/` inside `EBOOT.PBP`. They are separate
files next to it so content can change without rebuilding the EBOOT.

## 8. Verification status (Milestone 0)

Performed on 2026-12-28 in the Linux development environment:

| Check | Result |
| --- | --- |
| `make test` with host `cc` 13.3.0 | Passed (`version test ok: 0.1.0-m0`) |
| `make examples` | Passed (6 assets, 22 definitions, 1 animation binding) |
| `make psp` with PSPDEV v20261203 and `psp-gcc` 15.2.0 | Passed; built `build/psp/EBOOT.PBP` (about 134 KiB) and `tactica.elf` |
| `make doctor` | Host and PSP checks pass with PSPDEV on `PATH`; Tkinter and Pillow are missing in this environment, so the converter section reports FAIL until Milestone 3 packages are installed |

Not verified in Milestone 0:

- The EBOOT was not run on a PSP-1000 or in PPSSPP. Build success does not
  prove runtime behavior; Milestone 1 starts runtime checks.
- No converter or converter tests exist yet.
- No gameplay or demo content exists yet.

## 9. Common problems

| Symptom | Cause and fix |
| --- | --- |
| `PSPDEV: not set` in `make psp-check` | Export `PSPDEV` and add `$PSPDEV/bin` to `PATH`. |
| `psp-config` not found | PSPDEV is not in `PATH`. Open a new shell after editing your profile or export `PATH` again. |
| `make tools-check` fails with missing `tkinter` or `PIL` | Install `python3-tk` and `python3-pil` (or Pillow with pip). This is required only for the Milestone 3 converter. |
| A new source file is ignored by the build | Add it to the right list in `mk/config.mk`, then run `make clean`. |
| `make psp` writes stale objects | Objects live in `build/psp/obj/`. `make clean` removes them. Header dependencies rebuild users automatically. |
| PSP link error mentioning `_main` or missing `main` | `PSP_SOURCES` was overridden or emptied. Do not override it on the command line; `make psp` passes it to the inner make for you. |
