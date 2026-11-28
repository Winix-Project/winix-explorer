#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
"""Build against a tested Unix Makefiles host; exercise optional settings pages."""
import os
from pathlib import Path
import shlex
import subprocess
import sys
import tempfile

if len(sys.argv) not in (4, 5):
    raise SystemExit(f"Usage: {sys.argv[0]} HOST_BUILD PREVIEW_PLUGINS ARTIFACTS [RIBBON_PLUGINS]")
host, preview, artifacts = map(lambda arg: Path(arg).resolve(), sys.argv[1:4])
ribbon = Path(sys.argv[4]).resolve() if len(sys.argv) == 5 else None
source = Path(__file__).with_name("settingsintegrationtest.cpp")
build = artifacts / "build"
build.mkdir(parents=True, exist_ok=True)
qt_libexec = subprocess.check_output(["qmake6", "-query", "QT_INSTALL_LIBEXECS"], text=True).strip()
subprocess.run([str(Path(qt_libexec) / "moc"), "-o", str(build / "settingsintegrationtest.moc"), str(source)], check=True)
testdir = host / "src/tests"
target = testdir / "CMakeFiles/thispcnavigationtest.dir"
flags = {}
for line in (target / "flags.make").read_text().splitlines():
    if line.startswith(("CXX_DEFINES = ", "CXX_INCLUDES = ", "CXX_FLAGS = ")):
        key, value = line.split(" = ", 1)
        flags[key] = shlex.split(value)
link = shlex.split((target / "link.txt").read_text())
obj = build / "settingsintegrationtest.o"
subprocess.run([link[0], *flags["CXX_FLAGS"], *flags["CXX_DEFINES"], *flags["CXX_INCLUDES"],
                "-I", str(build), "-c", str(source), "-o", str(obj)], check=True)
link = [arg for arg in link if not arg.endswith(("thispcnavigationtest.cpp.o", "mocs_compilation.cpp.o"))]
binary = build / "settingsintegrationtest"
link.insert(link.index("-o"), str(obj))
link[link.index("-o") + 1] = str(binary)
subprocess.run(link, cwd=testdir, check=True)

variants = {"base": [host / "bin"], "preview": [host / "bin", preview]}
if ribbon:
    variants["preview-ribbon"] = [host / "bin", preview, ribbon]
failed = False
for variant, plugins in variants.items():
    with tempfile.TemporaryDirectory(prefix="dx-preview-settings-") as temporary:
        profile = Path(temporary)
        environment = {**os.environ, "LANG": "en_US.UTF-8", "LANGUAGE": "en",
                       "WINIXCOPY_PREFIX": str(profile / "absent-winixcopy"),
                       "QT_QPA_PLATFORM": os.environ.get("QT_QPA_PLATFORM", "offscreen"),
                       "QT_PLUGIN_PATH": os.pathsep.join(map(str, plugins)),
                       "WINIX_SETTINGS_SHOTS": str(artifacts / variant)}
        environment.pop("WINIX_SETTINGS_PREVIEW", None)
        environment.pop("WINIX_SETTINGS_RESTART", None)
        if variant != "base":
            environment["WINIX_SETTINGS_PREVIEW"] = "1"
        for name in ("config", "data", "cache", "state", "runtime"):
            path = profile / name
            path.mkdir(mode=0o700)
            environment[f"XDG_{name.upper()}_HOME" if name != "runtime" else "XDG_RUNTIME_DIR"] = str(path)
        if environment["QT_QPA_PLATFORM"] == "wayland":
            environment["XDG_RUNTIME_DIR"] = os.environ["XDG_RUNTIME_DIR"]
        log = artifacts / f"{variant}.log"
        with log.open("w") as output:
            result = subprocess.run([str(binary)], env=environment, stdout=output, stderr=subprocess.STDOUT, timeout=90)
        print(f"{variant} ({result.returncode}): {log}", flush=True)
        failed |= result.returncode != 0
raise SystemExit(int(failed))
