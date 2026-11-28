import os
from pathlib import Path
import re
from subprocess import run, PIPE, STDOUT
import sys
from tempfile import TemporaryDirectory

mode, startup, label, *extras = sys.argv[1:]
winixexplorer_root = Path(__file__).resolve().parents[2]
probe = Path(__file__).with_name("navigation.so").resolve()
log = probe.with_name(f"{label}-{mode}-{startup}.log")
with TemporaryDirectory(prefix="winixexplorer-thispc-test-", ignore_cleanup_errors=True) as temp:
    root = Path(temp)
    env = os.environ | {"LC_ALL": "C.UTF-8", "LANGUAGE": "en", "QT_QPA_PLATFORM": "offscreen", "NO_AT_BRIDGE": "1"}
    if "address" in extras:
        env["WINIXEXPLORER_TEST_ADDRESS_FROM_THIS_PC"] = "1"
    for folder in ("config", "data", "state", "cache", "runtime"):
        (root / folder).mkdir(mode=0o700)
        env["XDG_" + folder.upper() + ("_DIR" if folder == "runtime" else "_HOME")] = str(root / folder)
    cmd = ["timeout", "20s", "dbus-run-session", "--", "sh", "-c",
           'export WINIXEXPLORER_KIO_TEST_PID=$$; export LD_PRELOAD="$1"; shift; exec "$@"', "kio-qa", str(probe),
           str(winixexplorer_root / f"build-{mode}/bin/winixexplorer"), "--new-window"]
    if "launcher" in extras:
        name = "run-winixexplorer-preview.sh" if mode == "preview" else "run-winixexplorer.sh"
        cmd[-2:] = [str(winixexplorer_root / name)]
    if startup == "explicit":
        cmd.append("thispc:/")
    with log.open('w') as output:
        proc = run(cmd, env=env, stdout=output, stderr=STDOUT)
output = log.read_text()
matches = re.findall(r"Can not find a KIO worker for protocol 'thispc'", output)
print(f"{mode} {startup}: result={proc.returncode}, thispc worker warnings={len(matches)}")
print("\n".join(line for line in output.splitlines() if line.startswith(("PASS", "FAIL", "Missing"))))
if proc.returncode:
    print(f"See {log}")
    sys.exit(proc.returncode)
if label != "before" and matches:
    print(f"See {log}")
    sys.exit(1)
