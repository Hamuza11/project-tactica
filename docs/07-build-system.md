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

PSP builds (Milestone 2 builds the playable battle EBOOT):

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

Current targets in Milestone 2:

| Command | What it does |
| --- | --- |
| `make` or `make help` | Print the target list. |
| `make doctor` | Report host, converter and PSP toolchain status. Exit 0 if host basics pass, even when optional groups are missing. |
| `make host` | Build `build/host/libtactica_core.a` with the host compiler. |
| `make test` | Build and run `test_version`, `test_memory`, `test_input`, `test_battlefield`, `test_map`, `test_combat`, `test_battle`, `test_ai` and `test_ui`; each prints a `... ok` line. |
| `make examples` | Run `tools/scripts/validate_examples.py docs/examples`. |
| `make check` | Run `test` and `examples`. This is the main host check. |
| `make tools-check` | Run `doctor.py --require tools`; exits non-zero if Tkinter or Pillow is missing. |
| `make psp-check` | Run `doctor.py --require psp`; exits non-zero if the PSP toolchain is missing or incomplete. |
| `make psp` | Run `psp-check`, then build the PSP battle demo EBOOT in `build/psp/`. |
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
  success and print a short line. The current tests are `test_version.c`,
  `test_memory.c`, `test_input.c`, `test_battlefield.c`, `test_map.c`,
  `test_combat.c`, `test_battle.c`, `test_ai.c` and `test_ui.c`;
  `m2_fixture.h` holds the shared Milestone 2 fixture definitions.

Host builds have no game window. They test rules, content parsing, save
round-trips, AI choices and other logic that does not need the GU. Visual
checks happen on PSP hardware or in an emulator.

## 5. PSP build

`make psp` first runs `psp-check`. It then creates `build/psp/` and runs a
recursive make with `mk/psp_app.mk`. That inner makefile sets:

```make
PSPSDK := $(shell psp-config --pspsdk-path)
TARGET := tactica
CFLAGS := -std=c11 -O2 -G0 -Wall -Wextra -Werror -I$(ROOT)/engine/include -I$(ROOT)/game/include
LIBS := -lpspgu -lpsprtc
EXTRA_TARGETS := EBOOT.PBP
PSP_EBOOT_TITLE := Project Tactica
PSP_FW_VERSION := 600
PSP_LARGE_MEMORY := 0
include $(PSPSDK)/lib/build.mak
```

and adds a pattern rule that compiles shared sources into `build/psp/obj/`.
PSPSDK's `build.mak` supplies the include and library paths, the linker
script, `psp-fixup-imports`, `mksfoex`, `psp-strip` and `pack-pbp`. The
inner makefile links the GU and RTC libraries through `LIBS`
(`-lpspgu -lpsprtc`); `build.mak` adds the standard PSPSDK libraries.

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
PSP_MAIN_THREAD_STACK_SIZE_KB(256);
PSP_HEAP_SIZE_KB(-1);
PSP_HEAP_THRESHOLD_SIZE_KB(4096);
```

- With current PSPSDK, a negative heap size gives newlib the largest free
  block minus `PSP_HEAP_THRESHOLD_SIZE_KB`. Keeping 4,096 KiB outside the heap
  reserves room for thread stacks, I/O buffers and firmware dialogs.
- On a PSP-1000 the user partition is 24 MiB. Milestone 1 reserves the
  6,400 KiB fixed arenas from the newlib heap at boot through
  `tac_mem_init()`; the measured accounting is in
  [09-milestone-1.md](09-milestone-1.md).
- The main thread uses a 256 KiB stack. `tac_psp_setup_callbacks()` starts a
  small exit-callback thread and registers `sceKernelRegisterExitCallback`;
  the main loop stops on the running flag and the process ends with
  `sceKernelExitGame()`.

### 5.2 Milestone 2 EBOOT: playable battle

`make psp` now builds the Milestone 2 battle demo. The EBOOT boots into a
60 Hz GU loop with:

- the 24x16 Old Watchtower tilemap (16 px tiles) inside the 320x240 `FIELD`
  map viewport, with camera follow and bounds clamping, and the 288x240 map
  with 192 px panel in the `FORECAST` layout;
- a grid cursor moved by the PSP D-pad or analog nub, with press edge and
  repeat (250 ms delay, 90 ms interval);
- Cross/Circle/Start/Triangle actions: unit selection, move range and
  threat overlays, path dots, action menu, target selection with forecast,
  item list, map menu (Resume, End Turn), danger range overlay and result
  restart;
- 5 original placeholder units on two teams, battle state in the 512 KiB
  battle arena (83,940 B used on PSP), enemy AI phase with movement tweens,
  phase banners, hit flashes, floating numbers and greyed acted units;
- side panel, context strip, T4 font text, two-frame cursor/unit idle
  animation and embedded placeholder textures from Milestone 1 that the
  Milestone 3 converter path will replace.

The boot log reports the kernel reserve, newlib sbrk region, fixed arenas,
loaded assets, VRAM use, battle creation (`[battle] created seed=...`) and
layout. Battle logs use `[battle]`, `[combat]`, `[ai]`, `[ui]` and `[phase]`
prefixes. The EBOOT was run in PPSSPPHeadless v2.0.2 with the PSP-1000
profile; results, screenshots and logs are in
[10-milestone-2.md](10-milestone-2.md) and `docs/verification/m2/`.

## 6. Source lists and adding files

`mk/config.mk` keeps explicit source lists. There are no wildcards.

| Variable | Used by | Meaning |
| --- | --- | --- |
| `ENGINE_CORE_SOURCES` | host library, PSP | Shared C sources that compile on host and PSP |
| `HOST_TEST_SOURCES` | host tests | Host-only test programs |
| `PSP_GAME_SOURCES` | PSP | PSP bootstrap and demo wiring |
| `PSP_PLATFORM_SOURCES` | PSP | PSP-specific backend: `psp_gfx.c`, `psp_input.c`, `psp_system.c` |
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

Engine headers live in `engine/include/tactica/`. Only the PSP platform
sources and `game/src/main_psp.c` include PSPSDK headers; no other engine or
demo code does.

## 7. Installing and running on PSP

Installation layout on a Memory Stick:

```text
ms0:/PSP/GAME/TACTICA/EBOOT.PBP
ms0:/PSP/GAME/TACTICA/content/project.json
ms0:/PSP/GAME/TACTICA/content/...
ms0:/PSP/GAME/TACTICA/assets/runtime/manifest.json
ms0:/PSP/GAME/TACTICA/assets/runtime/...
```

For Milestone 1, only `EBOOT.PBP` is needed (placeholder art is embedded):

1. Copy `build/psp/EBOOT.PBP` to `ms0:/PSP/GAME/TACTICA/EBOOT.PBP` (create
   the folder if needed).
2. On custom firmware, launch it from the Game menu. Homebrew runs in user
   mode; no kernel-mode code is required.
3. PPSSPP can open `build/psp/EBOOT.PBP` directly. For PSP-1000 settings,
   pass `--appendconfig` with a file containing `[SystemParam]` and
   `PSPModel = 0`, or select PSP-1000 in the frontend.

Do not place `content/` or `assets/` inside `EBOOT.PBP`. They are separate
files next to it so content can change without rebuilding the EBOOT.

## 8. Verification status (Milestone 2)

Performed on 2026-12-28 in the Linux development environment:

| Check | Result |
| --- | --- |
| `make check` with host `cc` 13.3.0 | Passed: version `0.3.0-m2`, memory, input, battlefield, map, combat, battle, ai and ui host tests; examples validator OK |
| `make psp` with PSPDEV v20261203 and `psp-gcc` 15.2.0 | Passed without warnings; `build/psp/EBOOT.PBP` 247,516 B, `tactica.elf` 1,182,648 B, `psp-size` dec 275,252 B |
| Runtime in PPSSPPHeadless v2.0.2, `PSPModel = 0` appended config | Full battle to victory on turn 6 and to defeat on turn 11; movement overlays, path dots, action menu, item list, forecast layout, combat and counters, AI phase, banners, effects, danger overlay, cancel/refusal paths, map menu and result restart verified; 12 s busy run at 59.9 fps with 0 dropped vblanks |
| `make doctor` | Host and PSP checks pass with PSPDEV on `PATH`; Tkinter and Pillow are still missing, so the converter section reports FAIL until Milestone 3 packages are installed |

Details, screenshots and logs: [10-milestone-2.md](10-milestone-2.md) and
`docs/verification/m2/`.

Not verified in Milestone 2:

- Real PSP-1000 hardware was not available. All runtime results above are
  from PPSSPPHeadless v2.0.2 with the PSP-1000 configuration; hardware and
  Memory Stick behavior remain unverified.
- Analog nub runtime behavior was not exercised in the emulator (analog
  mapping is covered by host tests).
- Crits, level-ups, weapon breaking, item depletion and commander objective
  variants are covered by host tests only; they did not occur in the emulator
  playthroughs.
- Save/load, title screen, dialogue and Quit to Title are Milestone 5 scope.
- No converter or converter tests exist yet; placeholder art is embedded.

## 9. Common problems

| Symptom | Cause and fix |
| --- | --- |
| `PSPDEV: not set` in `make psp-check` | Export `PSPDEV` and add `$PSPDEV/bin` to `PATH`. |
| `psp-config` not found | PSPDEV is not in `PATH`. Open a new shell after editing your profile or export `PATH` again. |
| `make tools-check` fails with missing `tkinter` or `PIL` | Install `python3-tk` and `python3-pil` (or Pillow with pip). This is required only for the Milestone 3 converter. |
| A new source file is ignored by the build | Add it to the right list in `mk/config.mk`, then run `make clean`. |
| `make psp` writes stale objects | Objects live in `build/psp/obj/`. `make clean` removes them. Header dependencies rebuild users automatically. |
| PSP link error mentioning `_main` or missing `main` | `PSP_SOURCES` was overridden or emptied. Do not override it on the command line; `make psp` passes it to the inner make for you. |
| PPSSPP uses its default PSP-2000 profile | Pass `--appendconfig` with `[SystemParam]` and `PSPModel = 0` (or pick PSP-1000 in the frontend) when reproducing PSP-1000 runs. |
