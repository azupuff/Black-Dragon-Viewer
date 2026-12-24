"""Run the observer regression under AddressSanitizer after build-macos-arm64.sh."""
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
                               if line.endswith("/llspeakingindicatormanager.cpp")))
link_args = shlex.split(next(part for part in commands[-1].split(" && ")
                             if ' -o "newview/Black Dragon.app/' in part))
with tempfile.TemporaryDirectory() as tmp:
    binary = Path(tmp) / "observer-test"
    subprocess.run(
        compile_args[:compile_args.index("-Xclang")]
        + ["-O1", "-fsanitize=address", "-I../indra/newview",
           "../indra/newview/tests/bdobserverlist_test.cpp", "-o", binary]
        + link_args[link_args.index("-o") + 2:],
        cwd=build, check=True,
        env=dict(os.environ, CLANG_MODULE_CACHE_PATH=str(build / "ModuleCache")),
    )
    frameworks = build / "newview/Black Dragon.app/Contents/Frameworks"
    subprocess.run([binary], check=True,
                   env=dict(os.environ, DYLD_LIBRARY_PATH=str(frameworks)))
