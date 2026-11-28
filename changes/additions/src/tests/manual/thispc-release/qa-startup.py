from concurrent.futures import ThreadPoolExecutor
import os
from pathlib import Path
from subprocess import DEVNULL, PIPE, Popen, run
import sys
from tempfile import mkdtemp
from shutil import rmtree
from time import monotonic, sleep

root = Path(__file__).resolve().parent
system_kio = Path("/usr/lib/x86_64-linux-gnu/libKF6KIOFileWidgets.so.6").resolve()

def validate_process(mode, startup, binary):
    log = root / f"smoke-{mode}-{startup}.log"
    cmd = [binary] if binary.endswith(".sh") else [binary, "--new-window"]
    if startup == "explicit":
        cmd.append("thispc:/")
    with log.open("w") as output:
        process = Popen(cmd, stdout=output, stderr=output)
        dbus_call = ["gdbus", "call", "--session", "--dest", f"org.winix.Explorer-{process.pid}",
                     "--object-path", "/winixexplorer/WinixExplorer_1", "--method"]
        try:
            deadline = monotonic() + 12
            while monotonic() < deadline and process.poll() is None:
                result = run(dbus_call + ["org.winix.Explorer.MainWindow.isUrlOpen", "thispc:/"],
                             stdout=PIPE, stderr=DEVNULL, text=True, timeout=3)
                if result.returncode == 0 and result.stdout.strip() == "(true,)":
                    break
                sleep(0.1)
            else:
                raise RuntimeError(f"This PC did not open. See {log}")
            maps = (Path("/proc") / str(process.pid) / "maps").read_text()
            loaded_kio = {line.split()[-1] for line in maps.splitlines() if "libKF6KIOFileWidgets.so" in line}
            assert loaded_kio == {str(system_kio)}, loaded_kio
            sleep(1)
            run(dbus_call + ["org.winix.Explorer.MainWindow.quit"], stdout=DEVNULL, stderr=DEVNULL, timeout=3)
            assert process.wait(timeout=4) == 0
        finally:
            if process.poll() is None:
                process.terminate()
                process.wait(timeout=4)
    warnings = [line for line in log.read_text().splitlines()
                if "thispc" in line.lower() and ("worker" in line.lower() or "protocol" in line.lower())]
    assert not warnings, warnings
    print(f"{mode} {startup}: This PC opened, stock KIO loaded, {len(warnings)} thispc warnings", flush=True)

def run_case(case):
    mode, startup, binary = case
    profile = Path(mkdtemp(prefix="winixexplorer-thispc-release-"))
    try:
        env = os.environ | {"LC_ALL": "C.UTF-8", "LANGUAGE": "en", "QT_QPA_PLATFORM": "offscreen", "NO_AT_BRIDGE": "1"}
        for variable in ("LD_PRELOAD", "LD_LIBRARY_PATH", "QT_PLUGIN_PATH", "QT_LOGGING_RULES"):
            env.pop(variable, None)
        for key in ("config", "data", "state", "cache", "runtime"):
            directory = profile / key
            directory.mkdir(mode=0o700)
            env["XDG_" + key.upper() + ("_DIR" if key == "runtime" else "_HOME")] = str(directory)
        with (root / f"session-{mode}-{startup}.log").open("w") as error:
            run(["dbus-run-session", "--", sys.executable, __file__, mode, startup, str(binary)],
                env=env, stderr=error, check=True, timeout=30)
    finally:
        for mount in ('doc', 'gvfs'):
            path = profile / 'runtime' / mount
            try:
                if path.is_mount():
                    run(['fusermount3', '-u', str(path)], stdout=DEVNULL, stderr=DEVNULL, timeout=2)
            except OSError:
                pass
        rmtree(profile, ignore_errors=True)

if len(sys.argv) == 4:
    validate_process(*sys.argv[1:])
else:
    if sys.argv[1:] == ["development"]:
        cases = [(f"dev-{mode}", startup, root.parent / launcher)
                 for mode, launcher in (("standalone", "run-winixexplorer.sh"), ("preview", "run-winixexplorer-preview.sh"))
                 for startup in ("default", "explicit")]
    else:
        cases = [(mode, startup, root / mode / "bin/winixexplorer")
                 for mode in ("standalone", "preview") for startup in ("default", "explicit")]
    with ThreadPoolExecutor(max_workers=2) as pool:
        list(pool.map(run_case, cases))
