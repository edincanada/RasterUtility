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

"""Build and run a separate consumer using only the installed CMake package."""
import argparse
from pathlib import Path
import os
import subprocess

from dev import ROOT, tool_environment


def main() -> None:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--prefix", type=Path, required=True)
    parser.add_argument("--build-type", choices=["Debug", "Release"], default="Debug")
    parser.add_argument("--output", type=Path, default=ROOT / "build/consumer")
    parser.add_argument("--build-only", action="store_true", help="Cross-compile and link without executing the consumer.")
    parser.add_argument("--core-only", action="store_true", help="Require only the core package and use custom adapters.")
    parser.add_argument("--raw-static", action="store_true", help="Also link only the installed archive and system runtimes.")
    parser.add_argument("--cmake-arg", action="append", default=[], help="Extra configure argument; use --cmake-arg=-DNAME=VALUE.")
    args = parser.parse_args()
    cmake, env = tool_environment()
    output = args.output.resolve()
    extra = []
    if args.raw_static:
        libraries = [p for p in args.prefix.resolve().rglob("*") if p.name in {"rasterutility.lib", "librasterutility.a"}]
        if len(libraries) != 1:
            raise SystemExit(f"Expected one bundled archive: {libraries}")
        extra = ["-DRASTERUTILITY_RAW_ARCHIVE=" + str(libraries[0]), "-DRASTERUTILITY_RAW_INCLUDE=" + str(args.prefix.resolve() / "include")]
    if args.build_only:
        prefixes = str(args.prefix.resolve())
        for arg in args.cmake_arg:
            if arg.startswith("-DCMAKE_PREFIX_PATH="):
                prefixes = arg.split("=", 1)[1]
        extra.append("-DCMAKE_FIND_ROOT_PATH=" + prefixes)
    subprocess.run([cmake, "-S", str(ROOT / "tests/consumer"), "-B", str(output), "-G", "Ninja",
                    "-DCMAKE_PREFIX_PATH=" + str(args.prefix.resolve()), "-DCMAKE_BUILD_TYPE=" + args.build_type,
                    "-DRASTERUTILITY_CONSUMER_ADAPTERS=" + ("OFF" if args.core_only else "ON"),
                    *extra, *args.cmake_arg], env=env, check=True)
    subprocess.run([cmake, "--build", str(output), "--parallel"], env=env, check=True)
    if not args.build_only:
        # Windows does not use RPATH. Resolve the relocated DLL alongside system runtimes.
        env["PATH"] = str(args.prefix.resolve() / "bin") + os.pathsep + env.get("PATH", "")
        for name in (["core_consumer"] if args.core_only else ["core_consumer", "consumer"]):
            subprocess.run([str(output / (name + (".exe" if os.name == "nt" else "")))], env=env, check=True)
        if args.raw_static:
            subprocess.run([str(output / ("raw_consumer.exe" if os.name == "nt" else "raw_consumer"))], env=env, check=True)


if __name__ == "__main__":
    main()
