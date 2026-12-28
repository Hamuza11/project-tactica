#!/usr/bin/env python3
"""Report host, converter and PSP toolchain status for Project Tactica.

Exit status:
  0  Every required check passed.
  1  A required check failed (host basics, or a group named by --require).
"""
from __future__ import annotations

import argparse
import importlib.util
import os
import platform
import shutil
import subprocess
import sys
from pathlib import Path

OK = "OK"
WARN = "WARN"
FAIL = "FAIL"

PSP_TOOLS = [
    "psp-config",
    "psp-gcc",
    "psp-strip",
    "psp-prxgen",
    "psp-fixup-imports",
    "mksfoex",
    "pack-pbp",
]


def report(status: str, name: str, detail: str = "") -> None:
    line = f"[{status:4}] {name}"
    if detail:
        line += f": {detail}"
    print(line)


def run_version(cmd: list[str]) -> str | None:
    try:
        done = subprocess.run(
            cmd, stdout=subprocess.PIPE, stderr=subprocess.STDOUT,
            text=True, timeout=10, check=False,
        )
    except (OSError, subprocess.TimeoutExpired):
        return None
    if done.returncode != 0:
        return None
    first = done.stdout.strip().splitlines()
    return first[0] if first else ""


def check_host() -> bool:
    ok = True
    report(OK, "platform", f"{platform.system()} {platform.machine()}")
    if platform.system() != "Linux":
        report(WARN, "platform", "the PSP build is supported on Linux only in this project")

    if sys.version_info >= (3, 10):
        report(OK, "python", platform.python_version())
    else:
        report(FAIL, "python", f"{platform.python_version()} found, 3.10 or newer is required")
        ok = False

    make = shutil.which("make")
    if make:
        report(OK, "make", run_version([make, "--version"]) or make)
    else:
        report(FAIL, "make", "not found in PATH")
        ok = False

    cc = os.environ.get("HOST_CC") or shutil.which("cc") or shutil.which("gcc")
    if cc:
        report(OK, "host C compiler", run_version([cc, "--version"]) or cc)
    else:
        report(FAIL, "host C compiler", "cc/gcc not found in PATH")
        ok = False
    return ok


def check_tools() -> bool:
    ok = True
    if importlib.util.find_spec("tkinter") is not None:
        report(OK, "tkinter", "available")
    else:
        report(FAIL, "tkinter", "missing; install python3-tk (converter GUI, Milestone 3)")
        ok = False

    if importlib.util.find_spec("PIL") is not None:
        try:
            import PIL

            report(OK, "Pillow", getattr(PIL, "__version__", "available"))
        except Exception as exc:  # pragma: no cover - defensive report
            report(FAIL, "Pillow", f"import failed: {exc}")
            ok = False
    else:
        report(FAIL, "Pillow", "missing; install python3-pil or Pillow (converter, Milestone 3)")
        ok = False
    return ok


def check_psp() -> bool:
    ok = True
    pspdev = os.environ.get("PSPDEV")
    if pspdev and Path(pspdev).is_dir():
        report(OK, "PSPDEV", pspdev)
    else:
        report(FAIL, "PSPDEV", "not set or not a directory; export PSPDEV=<pspdev install path>")
        ok = False

    psp_config = shutil.which("psp-config")
    if not psp_config:
        report(FAIL, "psp-config", "not found in PATH; add $PSPDEV/bin to PATH")
        return False

    report(OK, "psp-config", psp_config)
    sdk = run_version([psp_config, "--pspsdk-path"])
    if sdk:
        report(OK, "PSPSDK", sdk)
    else:
        report(FAIL, "PSPSDK", "psp-config --pspsdk-path failed")
        ok = False

    missing = [tool for tool in PSP_TOOLS if shutil.which(tool) is None]
    if missing:
        report(FAIL, "PSP tools", "missing: " + ", ".join(missing))
        ok = False
    else:
        report(OK, "PSP tools", f"{len(PSP_TOOLS)} tools in PATH")
    return ok


def main(argv: list[str] | None = None) -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument(
        "--require",
        action="append",
        default=[],
        metavar="GROUP[,GROUP]",
        help="required optional groups: psp, tools (repeatable, comma separated)",
    )
    args = parser.parse_args(argv)
    required: set[str] = set()
    for item in args.require:
        for group in item.split(","):
            group = group.strip().lower()
            if group:
                required.add(group)
    unknown = required - {"psp", "tools"}
    if unknown:
        parser.error("unknown --require group(s): " + ", ".join(sorted(unknown)))

    print("Project Tactica environment check")
    print("---------------------------------")
    host_ok = check_host()

    print()
    print("Converter (Milestone 3):")
    tools_ok = check_tools()

    print()
    print("PSP toolchain (needed for: make psp):")
    psp_ok = check_psp()

    required_ok = host_ok
    if "tools" in required:
        required_ok = required_ok and tools_ok
    if "psp" in required:
        required_ok = required_ok and psp_ok

    print()
    if required_ok:
        print("Result: required checks passed.")
        return 0
    failed = []
    if not host_ok:
        failed.append("host")
    if "tools" in required and not tools_ok:
        failed.append("converter tools")
    if "psp" in required and not psp_ok:
        failed.append("PSP toolchain")
    print("Result: FAILED (" + ", ".join(failed) + ").")
    return 1


if __name__ == "__main__":
    sys.exit(main())
