#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-2.0-or-later
import os
from pathlib import Path
import shlex
import signal
import subprocess
import sys
import tempfile

host = Path(sys.argv[1]).resolve()
artifacts = Path(sys.argv[2]).resolve()
plugins = [str(Path(path).resolve()) for path in sys.argv[3:]]
artifacts.mkdir(parents=True, exist_ok=True)
source = Path(__file__).with_name("contextmenucheck.cpp").resolve()
root = source.parent.parent
testdir = host / "src/tests"
target = testdir / "CMakeFiles/thispcnavigationtest.dir"
flags = {}
for line in (target / "flags.make").read_text().splitlines():
    if line.startswith(("CXX_DEFINES = ", "CXX_INCLUDES = ", "CXX_FLAGS = ")):
        key, value = line.split(" = ", 1)
        flags[key] = shlex.split(value)
link = shlex.split((target / "link.txt").read_text())

with tempfile.TemporaryDirectory(prefix="dx-menu-") as directory:
    temp = Path(directory)
    test_handle = temp / "contextmenucheck.o"
    test_binary = temp / "contextmenucheck"
    subprocess.run([
        link[0], *flags["CXX_FLAGS"], *flags["CXX_DEFINES"], *flags["CXX_INCLUDES"],
        "-I", str(root / "src"), "-I", str(root.parent / "this-pc/src"), "-c", str(source), "-o", str(test_handle),
    ], check=True)
    link = [arg for arg in link if not arg.endswith(("thispcnavigationtest.cpp.o", "mocs_compilation.cpp.o"))]
    output = link.index("-o")
    link[output + 1] = str(test_binary)
    link.insert(output, str(test_handle))
    subprocess.run(link, cwd=testdir, check=True)

    failures = False
    for theme in ("dark", "light"):
        profile = temp / theme
        for name in ("home", "config", "data", "cache", "state", "run"):
            (profile / name).mkdir(parents=True, mode=0o700)
        for size in ("normal", "large"):
            (profile / "cache/thumbnails" / size).mkdir(parents=True, mode=0o700)
        language = os.environ.get("WINIX_MENU_LANGUAGE", "en")
        locale = "ar_TN.UTF-8" if language == "ar" else "en_GB.UTF-8" if language == "en_GB" else "en_US.UTF-8"
        environment = {
            **os.environ,
            "HOME": str(profile / "home"),
            "QT_QPA_PLATFORM": os.environ.get("QT_QPA_PLATFORM", "offscreen"),
            "QT_PLUGIN_PATH": os.pathsep.join(plugins),
            "LANG": locale,
            "LC_ALL": locale,
            "GIO_USE_VFS": "local",
            "GIO_USE_VOLUME_MONITOR": "unix",
            "NO_AT_BRIDGE": "1",
            "LANGUAGE": language,
            "XDG_DATA_DIRS": os.pathsep.join([str(Path(path).parent / "share") for path in plugins]
                                           + [os.environ.get("XDG_DATA_DIRS", "/usr/local/share:/usr/share")]),
            **{f"XDG_{name.upper()}_HOME": str(profile / name) for name in ("config", "data", "cache", "state")},
            "XDG_RUNTIME_DIR": str(profile / "run"),
            "WINIX_MENU_THEME": theme,
            "WINIX_MENU_ARTIFACTS": str(artifacts),
            "WINIX_MENU_PART": str(host / "bin/winixexplorerpart.so"),
        }
        if environment["QT_QPA_PLATFORM"] == "wayland":
            environment["XDG_RUNTIME_DIR"] = os.environ["XDG_RUNTIME_DIR"]
        with (artifacts / f"{theme}.log").open("w") as log:
            phases = range(3) if os.environ.get("WINIX_PLACES_VISIBILITY_ONLY") else (None,)
            for phase in phases:
                phase_environment = environment if phase is None else {**environment, "WINIX_PLACES_VISIBILITY_PHASE": str(phase)}
                try:
                    result = subprocess.run(["dbus-run-session", "--", str(test_binary)], env=phase_environment,
                                            stdout=log, stderr=subprocess.STDOUT, timeout=150)
                finally:
                    # Activated services can outlive the session. Only this
                    # disposable profile's processes belong to the probe.
                    for entry in Path("/proc").iterdir():
                        if not entry.name.isdigit():
                            continue
                        try:
                            if os.fsencode("HOME=" + str(profile / "home")) in (entry / "environ").read_bytes().split(b"\0"):
                                os.kill(int(entry.name), signal.SIGTERM)
                        except OSError:
                            pass
                if result.returncode != 0:
                    break
            failures |= result.returncode != 0
        print(f"{theme} ({result.returncode}): {artifacts / (theme + '.log')}")
    sys.exit(int(failures))
