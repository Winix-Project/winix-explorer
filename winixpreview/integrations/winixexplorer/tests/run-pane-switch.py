#!/usr/bin/env python3
"""Exercise the real host/plugin panes in a disposable desktop profile."""
import argparse
import os
from pathlib import Path
import shutil
import subprocess
import tempfile

parser = argparse.ArgumentParser(description=__doc__)
parser.add_argument("host_build", type=Path)
parser.add_argument("preview_plugins", type=Path)
parser.add_argument("output", type=Path)
parser.add_argument("--preview-prefix", type=Path)
parser.add_argument("--host-library-dir", type=Path)
parser.add_argument("--experience-plugins", type=Path)
parser.add_argument("--ribbon-plugins", type=Path)
parser.add_argument("--platform", default="offscreen")
parser.add_argument("--scale", default="1")
parser.add_argument("--expect-switch", choices=("0", "1"), default="1")
parser.add_argument("--optional-only", action="store_true")
args = parser.parse_args()
output = args.output.resolve()
output.mkdir(parents=True, exist_ok=True)
with tempfile.TemporaryDirectory(prefix="winix-pane-switch-") as temp:
    profile = Path(temp)
    for name in ("config", "data", "cache", "state"):
        (profile / name).mkdir()
    shutil.copyfile("/usr/share/color-schemes/BreezeLight.colors", profile / "config/kdeglobals")
    env = os.environ.copy()
    env.pop("WINIXEXPLORER_DESKTOP_CONFIG_HOME", None)
    env.update(XDG_CONFIG_HOME=str(profile / "config"), XDG_DATA_HOME=str(profile / "data"),
               XDG_CACHE_HOME=str(profile / "cache"), XDG_STATE_HOME=str(profile / "state"),
               XDG_CONFIG_DIRS="/etc/xdg", QT_QPA_PLATFORM=args.platform, QT_QPA_PLATFORMTHEME="kde",
               QT_SCALE_FACTOR=args.scale, QT_ACCESSIBILITY="0", LANGUAGE="en", LC_ALL="C.UTF-8",
               WINIX_COLOR_CONFIG=str(profile / "config/appearance"), WINIX_PANE_SHOTS=str(output),
               WINIX_EXPECT_PANE_SWITCH=args.expect_switch,
               XDG_DATA_DIRS=f"{args.host_build.resolve()}/share:{Path.home() / ".local/share"}:/usr/local/share:/usr/share")
    env["QT_PLUGIN_PATH"] = ":".join(str(p.resolve()) for p in
        (args.preview_plugins, args.experience_plugins, args.ribbon_plugins) if p)
    libraries = ([args.preview_prefix.resolve() / "lib"] if args.preview_prefix else [])
    if args.host_library_dir:
        libraries.append(args.host_library_dir.resolve())
    if libraries:
        env["LD_LIBRARY_PATH"] = ":".join(map(str, libraries))
    cases = ["optionalIntegration"] if args.optional_only else []
    with (output / "test.log").open("w") as log:
        result = subprocess.run(["dbus-run-session", "--", str(args.host_build.resolve() / "bin/paneswitchtest"),
                                 *cases, "-o", "-,txt"], env=env, stdout=log, stderr=subprocess.STDOUT, timeout=180)
    print((output / "test.log").read_text()[-6000:] if result.returncode else f"PASS: {output}")
    raise SystemExit(result.returncode)
