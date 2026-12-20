"""Build and run the firmware's C++ unit tests (tests/native)."""

from pathlib import Path
import shutil
import subprocess

import pytest

ROOT = Path(__file__).parents[1]
SOURCE = ROOT / "tests/native/test_knob_logic.cpp"
COMPILER = shutil.which("c++") or shutil.which("g++") or shutil.which("clang++")


@pytest.mark.skipif(COMPILER is None, reason="no C++ compiler")
def test_knob_logic(tmp_path):
    exe = tmp_path / "test_knob_logic"
    subprocess.run(
        [COMPILER, "-std=c++17", "-Wall", "-Wextra", "-Werror",
         "-I", str(ROOT / "esphome"), str(SOURCE), "-o", str(exe)],
        check=True,
    )
    result = subprocess.run([str(exe)], capture_output=True, text=True)
    print(result.stdout)
    assert result.returncode == 0, result.stdout
