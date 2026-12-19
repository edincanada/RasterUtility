# Copyright 2026 Ed Arvelaez
#
# Licensed under the Apache License, Version 2.0 (the "License");
# you may not use this file except in compliance with the License.
# You may obtain a copy of the License at
#
#     http://www.apache.org/licenses/LICENSE-2.0
#
# Unless required by applicable law or agreed to in writing, software
# distributed under the License is distributed on an "AS IS" BASIS,
# WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
# See the License for the specific language governing permissions and
# limitations under the License.

"""The same configure/build/test entry point is used locally, in VS Code, and in CI."""
from __future__ import annotations

import argparse
import os
from pathlib import Path
import shutil
import subprocess

ROOT = Path(__file__).resolve().parents[1]


def tool_environment() -> tuple[str, dict[str, str]]:
    env = dict(os.environ)
    cmake = shutil.which("cmake")
    if os.name == "nt":
        vswhere = Path(env.get("ProgramFiles(x86)", r"C:\Program Files (x86)")) / "Microsoft Visual Studio/Installer/vswhere.exe"
        if vswhere.exists():
            installation = subprocess.check_output(
                [str(vswhere), "-latest", "-products", "*", "-requires", "Microsoft.VisualStudio.Component.VC.Tools.x86.x64", "-property", "installationPath"], text=True
            ).strip()
            if installation:
                vs = Path(installation)
                if not env.get("INCLUDE"):
                    command = f'call "{vs / "VC/Auxiliary/Build/vcvars64.bat"}" >nul && set'
                    output = subprocess.check_output(command, shell=True, text=True)
                    for line in output.splitlines():
                        key, sep, value = line.partition("=")
                        if sep and key:
                            env[key.upper()] = value
                extras = [vs / "VC/Tools/Llvm/x64/bin", vs / "Common7/IDE/CommonExtensions/Microsoft/CMake/Ninja"]
                env["PATH"] = os.pathsep.join(map(str, extras)) + os.pathsep + env.get("PATH", "")
                if not cmake:
                    candidate = vs / "Common7/IDE/CommonExtensions/Microsoft/CMake/CMake/bin/cmake.exe"
                    if candidate.exists():
                        cmake = str(candidate)
    if not cmake:
        raise SystemExit("CMake 4 is required. Install it or add it to PATH.")
    return cmake, env


def main() -> None:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("action", choices=["configure", "build", "test", "unit", "integration", "artwork", "coverage", "install", "package"])
    parser.add_argument("--preset", default="debug")
    parser.add_argument("--prefix", type=Path)
    parser.add_argument("--target", help="Explicit build target, for maintenance tools.")
    parser.add_argument("--cmake-arg", action="append", default=[], help="Extra configure argument: --cmake-arg=-DNAME=VALUE")
    args = parser.parse_args()
    cmake, env = tool_environment()
    preset = "coverage-windows" if os.name == "nt" and args.preset == "coverage" else args.preset
    if args.action == "configure":
        command = [cmake, "--preset", preset, *args.cmake_arg]
    elif args.action in {"build", "coverage", "package"}:
        command = [cmake, "--build", "--preset", preset, "--parallel"]
        if args.action == "coverage":
            command += ["--target", "coverage"]
        elif args.action == "package":
            command += ["--target", "package"]
        elif args.target:
            command += ["--target", args.target]
    elif args.action in {"test", "unit", "integration", "artwork"}:
        ctest = str(Path(cmake).with_name("ctest.exe" if os.name == "nt" else "ctest"))
        command = [ctest if Path(ctest).exists() else "ctest", "--preset", preset]
        if args.action != "test":
            command += ["-L", args.action]
    else:
        prefix = args.prefix or ROOT / "build/install" / preset
        command = [cmake, "--install", str(ROOT / "build" / preset), "--prefix", str(prefix)]
    subprocess.run(command, cwd=ROOT, env=env, check=True)


if __name__ == "__main__":
    main()
