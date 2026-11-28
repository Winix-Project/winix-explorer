from pathlib import Path
import shlex
import subprocess

directory = Path("build-standalone")
flags = directory / "src/CMakeFiles/winixexplorerstatic.dir/flags.make"
includes = next(line.split("=", 1)[1] for line in flags.read_text().splitlines() if line.startswith("CXX_INCLUDES"))
subprocess.run([
    "c++", "-std=c++20", "-fPIC", "-shared", "-DQT_WIDGETS_LIB", "-DQT_GUI_LIB", "-DQT_TESTLIB_LIB",
    "-I/usr/include/x86_64-linux-gnu/qt6/QtTest", *shlex.split(includes),
    str(directory / "this-pc-verification.cpp"), "-l:libKF6XmlGui.so.6", "-l:libKF6KIOCore.so.6", "-lQt6Test", "-lQt6Widgets", "-lQt6Gui", "-lQt6Core", "-ldl",
    "-o", str(directory / "this-pc-verification.so"),
], check=True)
