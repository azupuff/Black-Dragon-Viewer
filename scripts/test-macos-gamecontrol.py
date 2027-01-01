"""Exercise the Mac controller engine with an SDL virtual gamepad after building."""
from pathlib import Path
import os
import shlex
import subprocess
import tempfile

root = Path(__file__).resolve().parents[1]
build = root / "build-darwin-arm64"
commands = subprocess.check_output(
    [root / ".venv/bin/ninja", "-t", "commands", "blackdragon-bin"],
    cwd=build, text=True,
).splitlines()
# Reuse this viewer's include paths, ABI flags and linked libraries, without
# the viewer's precompiled header, object files or post-build commands.
compile_args = shlex.split(next(line for line in commands
                               if line.endswith("/llpanelpreferencegamecontrol.cpp")))
link_args = shlex.split(next(part for part in commands[-1].split(" && ")
                             if ' -o "newview/Black Dragon.app/' in part))
with tempfile.TemporaryDirectory() as tmp:
    binary = Path(tmp) / "controller-test"
    subprocess.run(
        compile_args[:compile_args.index("-Xclang")]
        + ["-O1", "-I../indra/newview",
           "../indra/newview/tests/bdgamecontrol_test.cpp", "-o", binary]
        + [obj for obj in link_args if obj.endswith(("/llgamecontrol.cpp.o", "/llgamecontroltranslator.cpp.o", "/llsdl.cpp.o"))]
        + link_args[link_args.index("-o") + 2:],
        cwd=build, check=True,
        env=dict(os.environ, CLANG_MODULE_CACHE_PATH=str(build / "ModuleCache")),
    )
    frameworks = build / "packages/lib/release"
    subprocess.run([binary, Path(tmp) / "settings.xml"], cwd=root, check=True,
                   env=dict(os.environ, DYLD_LIBRARY_PATH=f"{frameworks}:{build}/llwebrtc"))
