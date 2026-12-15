from pathlib import Path
from subprocess import run
from tempfile import TemporaryDirectory

with TemporaryDirectory() as directory:
    binary = Path(directory) / "mt7921-recovery"
    run(["clang++", "-std=c++14", "-Wall", "-Wextra", "-Werror",
         str(Path(__file__).with_name("mt7921-recovery.cpp")), "-o", str(binary)], check=True)
    run([str(binary)], check=True)
