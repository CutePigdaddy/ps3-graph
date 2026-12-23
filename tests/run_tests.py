#!/usr/bin/env python3
"""Build and run the GraphLibrary.h test suite using only Python 3 standard library.

Usage examples:
    python tests/run_tests.py
    python tests/run_tests.py --compiler g++ --timeout 180
    python tests/run_tests.py --ndebug          # verify checks survive -DNDEBUG

Exit codes:
    0  all tests passed
    1  compilation failed, test binary failed, or timed out
    2  compiler or Python setup invalid
"""

import argparse
import os
from pathlib import Path
import shlex
import shutil
import subprocess
import sys

TESTS_DIR = Path(__file__).resolve().parent
ROOT_DIR = TESTS_DIR.parent
SOURCE = TESTS_DIR / "test_graph_library.cpp"
DEFAULT_BUILD_DIR = TESTS_DIR / ".build"


def find_compiler(explicit):
    candidates = []
    if explicit:
        candidates.append(explicit)
    env_cxx = os.environ.get("CXX")
    if env_cxx and not explicit:
        candidates.extend(shlex.split(env_cxx))
    if not explicit:
        candidates.extend(["g++", "clang++"])
    for cand in candidates:
        exe = cand if os.path.sep in cand or (os.path.altsep and os.path.altsep in cand) else shutil.which(cand)
        if exe and Path(exe).is_file():
            return exe
        # Allow bare compiler names on Windows where which() needs PATHEXT handling.
        resolved = shutil.which(cand)
        if resolved:
            return resolved
    return None


def main():
    parser = argparse.ArgumentParser(description="Compile and run GraphLibrary.h tests (C++17).")
    parser.add_argument("--compiler", default=None, help="C++ compiler executable (default: CXX env, g++, clang++).")
    parser.add_argument("--build-dir", default=str(DEFAULT_BUILD_DIR), help="Directory for build artifacts.")
    parser.add_argument("--timeout", type=float, default=180.0, help="Timeout in seconds per subprocess (default: 180).")
    parser.add_argument("--ndebug", action="store_true", help="Also pass -DNDEBUG (CHECK assertions still active).")
    parser.add_argument("--std", default="c++17", help="C++ standard flag value (default: c++17).")
    args = parser.parse_args()

    compiler = find_compiler(args.compiler)
    if compiler is None:
        print("[ERROR] No C++ compiler found. Install MinGW-w64 g++ or Clang, or pass --compiler /path/to/g++.")
        return 2
    if not SOURCE.is_file():
        print(f"[ERROR] Test source missing: {SOURCE}")
        return 2

    build_dir = Path(args.build_dir).resolve()
    build_dir.mkdir(parents=True, exist_ok=True)
    exe_name = "graph_library_tests.exe" if os.name == "nt" else "graph_library_tests"
    exe_path = build_dir / exe_name

    compile_cmd = [
        compiler,
        f"-std={args.std}",
        "-O2",
        "-Wall",
        "-Wextra",
        "-I",
        str(ROOT_DIR),
    ]
    if args.ndebug:
        compile_cmd.append("-DNDEBUG")
    compile_cmd.extend([str(SOURCE), "-o", str(exe_path)])

    env = dict(os.environ)
    env["LC_ALL"] = "C"  # Request English compiler diagnostics where supported.

    print(f"[INFO] Header : {ROOT_DIR / 'GraphLibrary.h'}")
    print(f"[INFO] Source : {SOURCE}")
    print(f"[INFO] Binary : {exe_path}")
    print(f"[INFO] Compile command ({len(compile_cmd)} argv items, space-safe):")
    print("       " + subprocess.list2cmdline(compile_cmd))

    try:
        comp = subprocess.run(
            compile_cmd,
            cwd=str(ROOT_DIR),
            capture_output=True,
            text=True,
            encoding="utf-8",
            errors="replace",
            timeout=args.timeout,
            env=env,
        )
    except subprocess.TimeoutExpired:
        print(f"[ERROR] Compilation timed out after {args.timeout} s.")
        return 1

    if comp.stdout:
        print(comp.stdout.rstrip())
    if comp.stderr:
        print(comp.stderr.rstrip())
    if comp.returncode != 0:
        print(f"[ERROR] Compilation failed with exit code {comp.returncode}.")
        return 1

    print(f"[INFO] Running tests (timeout={args.timeout:g}s)...")
    try:
        run = subprocess.run(
            [str(exe_path)],
            cwd=str(ROOT_DIR),
            capture_output=True,
            text=True,
            encoding="utf-8",
            errors="replace",
            timeout=args.timeout,
            env=env,
        )
    except subprocess.TimeoutExpired:
        print(f"[ERROR] Test binary timed out after {args.timeout} s.")
        return 1

    if run.stdout:
        print(run.stdout.rstrip())
    if run.stderr:
        print("[STDERR from test binary]")
        print(run.stderr.rstrip())

    if run.returncode != 0:
        print(f"[ERROR] Test binary exited with code {run.returncode}.")
        return 1
    if "failed=0" not in run.stdout or "SUMMARY:" not in run.stdout:
        print("[ERROR] Test summary missing or reported failures; treating run as failed.")
        return 1

    print("[OK] All tests passed.")
    return 0


if __name__ == "__main__":
    sys.exit(main())
