from concurrent.futures import ThreadPoolExecutor
import os
from pathlib import Path
from subprocess import DEVNULL, PIPE, Popen, run
import sys
from tempfile import TemporaryDirectory
from time import monotonic, sleep

qa = Path(__file__).resolve().parent
root = qa.parents[1]
private_library = qa.parent / "runtime/libKF6KIOFileWidgets.so.6"
system_library = Path("/usr/lib/x86_64-linux-gnu/libKF6KIOFileWidgets.so.6").resolve()

def inside_session(mode, startup, variant):
    name = f"{variant}-{mode}-{startup}"
    log = qa / f"smoke-{name}.log"
    with TemporaryDirectory(prefix="winixexplorer-launch-smoke-", ignore_cleanup_errors=True) as temp:
        fixture = Path(temp)
        env = os.environ | {"LC_ALL": "C.UTF-8", "LANGUAGE": "en", "QT_QPA_PLATFORM": "offscreen", "NO_AT_BRIDGE": "1"}
        env.pop("LD_PRELOAD", None)
        env.pop("LD_LIBRARY_PATH", None)
        for folder in ("config", "data", "state", "cache", "runtime"):
            path = fixture / folder
            path.mkdir(mode=0o700)
            env["XDG_" + folder.upper() + ("_DIR" if folder == "runtime" else "_HOME")] = str(path)
        if variant == "system":
            library_dir = fixture / "system"
            library_dir.mkdir()
            (library_dir / private_library.name).symlink_to(system_library)
            env["LD_LIBRARY_PATH"] = str(library_dir)
        script = root / ("run-winixexplorer-preview.sh" if mode == "preview" else "run-winixexplorer.sh")
        launch = [str(script)] + (["thispc:/"] if startup == "explicit" else [])
        with log.open("w") as output:
            app = Popen(launch, env=env, stdout=output, stderr=output)
            service = ["gdbus", "call", "--session", "--dest", f"org.winix.Explorer-{app.pid}",
                       "--object-path", "/winixexplorer/WinixExplorer_1", "--method"]
            try:
                deadline = monotonic() + 12
                while monotonic() < deadline and app.poll() is None:
                    result = run(service + ["org.winix.Explorer.MainWindow.isUrlOpen", "thispc:/"],
                                 stdout=PIPE, stderr=DEVNULL, text=True, timeout=3)
                    if result.returncode == 0 and result.stdout.strip() == "(true,)":
                        break
                    sleep(0.1)
                else:
                    raise RuntimeError(f"{name}: This PC did not open")
                maps = (Path("/proc") / str(app.pid) / "maps").read_text()
                actual = {line.split()[-1] for line in maps.splitlines() if "libKF6KIOFileWidgets.so" in line}
                expected = system_library if variant == "system" else private_library.resolve()
                assert actual == {str(expected)}, (name, actual, expected)
                sleep(1)
                run(service + ["org.winix.Explorer.MainWindow.quit"], stdout=DEVNULL, stderr=DEVNULL, timeout=3)
                assert app.wait(timeout=4) == 0, name
            finally:
                if app.poll() is None:
                    app.terminate()
                    app.wait(timeout=4)
    warnings = [line for line in log.read_text().splitlines() if "worker" in line.lower() and "'thispc'" in line]
    print(f"{name}: opened This PC, thispc warnings={len(warnings)}", flush=True)
    assert (len(warnings) > 0) == (variant == "system"), (name, log)

if len(sys.argv) > 1:
    inside_session(*sys.argv[1:])
else:
    scenarios = [(mode, startup, variant)
                 for mode in ("standalone", "preview")
                 for startup, variant in (("explicit", "system"), ("explicit", "private"), ("default", "private"))]
    def run_case(case):
        run(["dbus-run-session", "--", sys.executable, __file__, *case], check=True, timeout=30)
    with ThreadPoolExecutor(max_workers=2) as pool:
        list(pool.map(run_case, scenarios))
