#!/usr/bin/env python3
"""Run configured CTest cases in disposable profiles, retaining per-case evidence.

The preview sandbox needs the real systemd user bus. Other components receive a
private D-Bus session and runtime directory. No desktop configuration is shared.
"""
import argparse
import json
import os
from pathlib import Path
import re
import signal
import shutil
import subprocess
import sys
import tempfile
import time

ROOT = Path(__file__).resolve().parent.parent
COMPONENTS = ("host", "this-pc", "explorer-experience", "winixpreview")


def mounted_paths(profile):
    mounts = []
    for line in Path("/proc/self/mountinfo").read_text().splitlines():
        name = re.sub(r"\\([0-7]{3})", lambda match: chr(int(match[1], 8)), line.split()[4])
        path = Path(name)
        if path == profile or path.is_relative_to(profile):
            mounts.append(path)
    return mounts


class DisposableProfile:
    """Never let recursive temporary-directory cleanup traverse a live mount."""
    def __enter__(self):
        self.path = Path(tempfile.mkdtemp(prefix="winix-audit-"))
        return str(self.path)

    def __exit__(self, exception_type, exception, traceback):
        if mounted_paths(self.path):
            message = "Preserved isolated test profile with a live mount: " + str(self.path)
            print(message, file=sys.stderr)
            if exception_type is None:
                raise RuntimeError(message)
            return False
        shutil.rmtree(self.path, ignore_errors=True)
        return False


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--output", required=True, type=Path)
    parser.add_argument("--component", action="append", choices=COMPONENTS)
    parser.add_argument("--host-plugins", choices=("base", "all"), default="base")
    parser.add_argument("--build-root", type=Path, help="Parent containing alternate build-COMPONENT directories")
    parser.add_argument("--stage", type=Path, help="Parent of alternate install-COMPONENT plugin prefixes")
    parser.add_argument("--filter", default=".", help="Regular expression matching test names")
    parser.add_argument("--test-argument", action="append", default=[], help="Append an argument to each selected test command")
    args = parser.parse_args()
    output = args.output.resolve()
    output.mkdir(parents=True, exist_ok=True)
    selected = re.compile(args.filter)
    results = []
    for component in args.component or COMPONENTS:
        build = (args.build_root.resolve() if args.build_root else ROOT / "work") / ("build-" + component)
        listing = subprocess.run(["ctest", "--test-dir", str(build), "--show-only=json-v1"],
                                 check=True, capture_output=True, text=True)
        tests = json.loads(listing.stdout)["tests"]
        if not tests:
            raise RuntimeError(f"No configured tests for {component}")
        for test in tests:
            if not selected.search(test["name"]):
                continue
            properties = {p["name"]: p["value"] for p in test.get("properties", [])}
            with DisposableProfile() as temporary:
                profile = Path(temporary)
                # Do not inherit another test's feature switches or real desktop
                # overrides. Preserve the transport only for sandboxed Preview.
                environment = {k: v for k, v in os.environ.items()
                               if not k.startswith(("WINIX", "EXPECT_", "INLINE_CREATION"))}
                for entry in properties.get("ENVIRONMENT", []):
                    key, value = entry.split("=", 1)
                    environment[key] = value
                for kind in ("config", "data", "cache", "state"):
                    path = profile / kind
                    path.mkdir(mode=0o700)
                    environment[f"XDG_{kind.upper()}_HOME"] = str(path)
                home = profile / "home"
                home.mkdir(mode=0o700)
                for name in (".qttest/config", ".qttest/share", ".qttest/cache/thumbnails/normal", ".qttest/cache/thumbnails/large"):
                    (home / name).mkdir(parents=True, exist_ok=True, mode=0o700)
                for name in ("normal", "large"):
                    (profile / "cache/thumbnails" / name).mkdir(parents=True, exist_ok=True, mode=0o700)
                environment.update(HOME=str(home), LANG="en_US.UTF-8", LC_ALL="en_US.UTF-8",
                                   LANGUAGE="en", QT_QPA_PLATFORM="offscreen", QT_QPA_PLATFORMTHEME="kde",
                                   QT_STYLE_OVERRIDE="breeze", XDG_CONFIG_DIRS="/etc/xdg",
                                   GIO_USE_VFS="local", GIO_USE_VOLUME_MONITOR="unix", NO_AT_BRIDGE="1",
                                   WINIX_COLOR_CONFIG=str(profile / "config/appearance"),
                                   WINIX_COLOR_SHOTS=str(output / "shots" / test["name"]),
                                   WINIX_HEADER_TEST_PROFILE="1")
                # Unrelated settings suites must not start the installed Copy
                # daemon on their disposable bus. Its own suite provides a CLI fixture.
                if component == "host" and test["name"] != "winixcopysettingspagetest":
                    environment["WINIXCOPY_PREFIX"] = str(profile / "absent-copy")
                # Exercise both the normal locale and the desktop launcher's
                # C.UTF-8 technical locale with an explicit UI language.
                if test["name"] == "recyclebintranslationtest":
                    environment.update(LANG="en_GB.UTF-8", LC_ALL="en_GB.UTF-8", LANGUAGE="en_GB")
                elif test["name"] == "recyclebintranslationcposixtest":
                    environment.update(LANG="C.UTF-8", LC_ALL="C.UTF-8", LANGUAGE="en_GB:en")
                (profile / "config/kdeglobals").write_bytes(Path("/usr/share/color-schemes/BreezeLight.colors").read_bytes())
                with (profile / "config/kdeglobals").open("a") as globals_file:
                    globals_file.write("\n[Icons]\nTheme=breeze\n")
                for config_root in (profile / "config", home / ".qttest/config"):
                    menus = config_root / "menus"
                    menus.mkdir(exist_ok=True)
                    for menu_name in ("applications.menu", "winix-test-applications.menu"):
                        (menus / menu_name).write_bytes((ROOT / "tools/fixtures/winix-test-applications.menu").read_bytes())
                environment["XDG_MENU_PREFIX"] = "winix-test-"
                build_root = args.build_root.resolve() if args.build_root else ROOT / "work"
                stage_root = args.stage.resolve() if args.stage else ROOT / "work"
                environment["XDG_DATA_DIRS"] = os.pathsep.join(map(str, (
                    build_root / "build-host", build_root / "build-host/share",
                    stage_root / "install-context-menu/share", Path("/usr/local/share"), Path("/usr/share"))))
                if component == "host" and test["name"] == "thispcnavigationtest" and args.host_plugins == "all":
                    environment["WINIX_THISPC_LAYOUT_CAPTURE_DIR"] = str(output / "shots/this-pc")
                environment.pop("LD_PRELOAD", None)
                if args.stage:
                    library = args.stage.resolve() / "install-winixpreview/lib"
                    environment["LD_LIBRARY_PATH"] = str(library) + (os.pathsep + environment["LD_LIBRARY_PATH"] if environment.get("LD_LIBRARY_PATH") else "")
                plugins = [build_root / "build-host/bin"]
                if component == "host" and args.host_plugins == "all":
                    for addon in ("this-pc", "ribbon", "context-menu", "explorer-experience", "winixpreview-plugin"):
                        plugins.append((args.stage.resolve() if args.stage else ROOT / "work") / ("install-" + addon) / "plugins")
                    environment.update(EXPECT_INLINE_CREATION="1", EXPECT_SAME_FOLDER_PASTE="1",
                                       WINIX_EXPECT_ALT_PROPERTIES="1", WINIX_EXPECT_SELECTION_MODE="0",
                                       WINIX_EXPECT_ICON_SELECTION_SETTINGS="1", WINIX_RENAME_PROVIDER="1",
                                       WINIX_EXPECT_FULL_ICON_SELECTION="1",
                                       WINIX_EXPECT_EXPERIENCE_SETTINGS="1", WINIX_EXPECT_COPY_NAMING_SETTING="1",
                                       WINIX_EXPECT_PANE_SWITCH="1", WINIX_TITLEBAR_PROVIDER="1")
                elif component == "host":
                    environment.update(WINIX_COLOR_EXPECT_NO_PROVIDER="1", WINIX_EXPECT_PANE_SWITCH="0")
                environment["QT_PLUGIN_PATH"] = os.pathsep.join(map(str, plugins))
                command = [*test["command"], *args.test_argument]
                if component != "winixpreview":
                    runtime = profile / "runtime"
                    runtime.mkdir(mode=0o700)
                    # Expose only the user manager socket required by Preview's
                    # systemd-run, retaining private portal/KIO runtime paths.
                    if component == "host" and test["name"] == "paneswitchtest" and args.host_plugins == "all":
                        manager = Path(os.environ["XDG_RUNTIME_DIR"]) / "systemd"
                        (runtime / "systemd").symlink_to(manager, target_is_directory=True)
                    environment["XDG_RUNTIME_DIR"] = str(runtime)
                    command = ["dbus-run-session", "--", *command]
                log = output / f"{component}-{test['name']}.log"
                started = time.monotonic()
                with log.open("w") as stream:
                    process = subprocess.Popen(command, env=environment,
                                               cwd=properties.get("WORKING_DIRECTORY", str(build)),
                                               stdout=stream, stderr=subprocess.STDOUT, start_new_session=True)
                    try:
                        code = process.wait(timeout=max(300, properties.get("TIMEOUT", 0)))
                    except subprocess.TimeoutExpired:
                        os.killpg(process.pid, signal.SIGKILL)
                        process.wait()
                        code = 124
                # D-Bus activation can leave service children after a test exits.
                # Terminate only children that inherited this exact disposable home.
                for proc in Path("/proc").iterdir():
                    if not proc.name.isdigit():
                        continue
                    try:
                        values = (proc / "environ").read_bytes().split(b"\0")
                        if os.fsencode("HOME=" + str(home)) in values:
                            os.kill(int(proc.name), signal.SIGTERM)
                    except (OSError, ProcessLookupError):
                        pass
                gvfs_mount = profile / "runtime/gvfs"
                if component != "winixpreview" and gvfs_mount.is_mount():
                    unmount = shutil.which("fusermount3")
                    if not unmount:
                        raise RuntimeError("A disposable GVFS mount needs fusermount3 for cleanup; install fuse3")
                    subprocess.run([unmount, "-u", str(gvfs_mount)], check=True,
                                   stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL, timeout=5)
                row = dict(component=component, test=test["name"], exit=code,
                           seconds=round(time.monotonic() - started, 2), log=str(log))
                results.append(row)
                (output / "results.json").write_text(json.dumps(results, indent=2) + "\n")
                print(f"{component}/{test['name']}: {'PASS' if code == 0 else 'FAIL'} ({row['seconds']}s)", flush=True)
    if not results:
        parser.error("No tests matched the filter")
    return int(any(row["exit"] for row in results))


if __name__ == "__main__":
    raise SystemExit(main())
