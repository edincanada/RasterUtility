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

"""Inspect distribution archives and build consumers after relocating each package."""
import argparse
import json
import os
from pathlib import Path
import re
import shutil
import stat
import subprocess
import sys
import tempfile
import time
import zipfile

from dev import ROOT, tool_environment


def cache_values(build):
    return dict(re.findall(r"^([^/#\r\n][^:=\r\n]*):[^=\r\n]*=(.*)$", (build / "CMakeCache.txt").read_text(), re.M))


def extract(archive, destination):
    for item in archive.infolist():
        path = destination / item.filename
        if item.is_dir():
            path.mkdir(parents=True, exist_ok=True)
        elif stat.S_ISLNK(item.external_attr >> 16):
            path.parent.mkdir(parents=True, exist_ok=True)
            path.symlink_to(archive.read(item).decode())
        else:
            archive.extract(item, destination)


def inspect_package(package, component, output):
    with zipfile.ZipFile(package) as archive:
        names = archive.namelist()
        libraries = [Path(n).name for n in names if n.endswith((".a", ".lib", ".dll", ".dylib")) or ".so" in Path(n).name]
        for name in names:
            if name.endswith(".cmake") and ROOT.as_posix().encode() in archive.read(name).replace(b"\\", b"/"):
                raise SystemExit(f"Build-machine path in package: {name}")
        if component == "STATIC":
            if libraries not in (["rasterutility.lib"], ["librasterutility.a"]):
                raise SystemExit(f"Static distribution must contain exactly one archive: {libraries}")
            required = ["adapters.hpp", "libwebp.txt", "lunasvg.txt", "plutovg.txt", "stb.txt", "stb_image_resize.txt"]
        elif component == "SHARED":
            if not libraries or any("rasterutility" not in name.lower() for name in libraries):
                raise SystemExit(f"Unexpected shared libraries: {libraries}")
            if any(Path(n).name == "adapters.hpp" or n.endswith(".cpp") or "/licenses/" in n for n in names):
                raise SystemExit("Shared core contains backend files")
            required = ["raster_utility.hpp", "export.hpp"]
        else:
            if libraries or any(Path(n).name == "raster_utility.hpp" for n in names):
                raise SystemExit("Adapter sources must contain no compiled libraries or duplicated core")
            required = ["adapters.hpp", "codec.cpp", "resize.cpp", "svg.cpp", "stb.cpp", "default_adapters.cpp", "validation.hpp", "DefaultAdapters.cmake"]
        for name in required:
            if not any(Path(n).name == name for n in names):
                raise SystemExit(f"{component} package missing {name}")
        if any("/webp/" in n or Path(n).name in {"lunasvg.h", "plutovg.h", "stb_image.h"} for n in names):
            raise SystemExit("Distribution leaked backend development headers")
        extract(archive, output / component)


def inspect_shared_binary(prefix, env):
    binaries = [p for p in prefix.rglob("*") if p.is_file() and not p.is_symlink()
                and (p.suffix in {".dll", ".dylib"} or ".so" in p.name)]
    for binary in binaries:
        if binary.suffix == ".dll":
            inspector = shutil.which("llvm-readobj", path=env.get("PATH"))
            command = [inspector, "--coff-imports", "--coff-exports", str(binary)] if inspector else ["dumpbin", "/DEPENDENTS", "/EXPORTS", str(binary)]
        elif binary.suffix == ".dylib":
            command = ["otool", "-L", str(binary)]
        else:
            command = ["readelf", "--wide", "--dynamic", "--dyn-syms", str(binary)]
            inspector = shutil.which("llvm-readobj", path=env.get("PATH"))
            if inspector:
                command = [inspector, "--needed-libs", "--dyn-symbols", str(binary)]
        information = subprocess.check_output(command, env=env, text=True)
        # Public encode_webp/IWebPEncoder names are core API, not backend imports.
        if re.search(r"\bWebP[A-Z]|(?i:libwebp|webp\.dll|sharpyuv|lunasvg|plutovg|stbi_|stbir_)", information):
            raise SystemExit(f"Shared core references an imaging backend: {binary}")
    if not binaries:
        raise SystemExit("Shared core package has no runtime library")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--build-dir", type=Path, required=True)
    parser.add_argument("--build-type", default="Release", choices=["Debug", "Release"])
    parser.add_argument("--build-only", action="store_true")
    parser.add_argument("--cmake-arg", action="append", default=[])
    args = parser.parse_args()
    build = args.build_dir.resolve()
    cache = cache_values(build)
    distribution = cache["RASTERUTILITY_DISTRIBUTION"]
    cmake, env = tool_environment()
    if distribution == "STATIC":
        command = [cmake, "--build", str(build), "--config", args.build_type, "--target", "rasterutility"]
        subprocess.run(command, env=env, check=True)
        inputs = json.loads((build / f"bundle-{args.build_type}.json").read_text(encoding="utf-8"))
        bundled = Path(inputs["archive"])
        before = bundled.stat().st_mtime_ns
        # Exercise a backend-only rebuild without changing dependency source contents.
        time.sleep(1.05)
        Path(inputs["dependency"]).touch()
        subprocess.run(command, env=env, check=True)
        if bundled.stat().st_mtime_ns <= before:
            raise SystemExit("A changed backend archive did not rebuild the static bundle")
        print("Backend-only archive rebuild verified", flush=True)
    subprocess.run([cmake, "--build", str(build), "--config", args.build_type, "--target", "package"], env=env, check=True)
    output = Path(tempfile.mkdtemp(prefix="distribution-check-", dir=build))
    components = ["STATIC"] if distribution == "STATIC" else ["SHARED", "AdapterSources"]
    for component in components:
        pattern = "*-AdapterSources.zip" if component == "AdapterSources" else f"*-{args.build_type}-{component}.zip"
        packages = list(build.glob(pattern))
        if len(packages) != 1:
            raise SystemExit(f"Expected one {component} archive, found {packages}")
        inspect_package(packages[0], component, output)
    verify = [sys.executable, str(ROOT / "scripts/verify_install.py"), "--build-type", args.build_type]
    if args.build_only:
        verify.append("--build-only")
    extra = ["--cmake-arg=" + arg for arg in args.cmake_arg]
    prefix = output / distribution
    if distribution == "SHARED":
        inspect_shared_binary(prefix, env)
    disabled_backends = ["--cmake-arg=-DCMAKE_DISABLE_FIND_PACKAGE_WebP=TRUE", "--cmake-arg=-DCMAKE_DISABLE_FIND_PACKAGE_lunasvg=TRUE"]
    subprocess.run([*verify, "--prefix", str(prefix), "--core-only", "--output", str(output / "consumer-core"),
                    *disabled_backends, *extra], env=env, check=True)
    if distribution == "STATIC":
        subprocess.run([*verify, "--prefix", str(prefix), "--raw-static", "--output", str(output / "consumer-static"),
                        *disabled_backends, *extra], env=env, check=True)
    else:
        # Reuse pinned dependency checkouts when available; these are consumer-owned backends,
        # not RasterUtility implementation sources. Fresh CI can fetch them independently.
        backend_args = []
        for dependency, variable in [("WEBP", "WebP"), ("LUNASVG", "lunasvg"), ("STB", "stb"), ("STB_RESIZE", "stb_resize")]:
            source = cache.get("FETCHCONTENT_SOURCE_DIR_" + dependency) or cache.get(variable + "_SOURCE_DIR")
            if source and Path(source).is_dir():
                backend_args.append("--cmake-arg=-DFETCHCONTENT_SOURCE_DIR_" + dependency + "=" + source)
        subprocess.run([*verify, "--prefix", str(prefix), "--output", str(output / "consumer-sources"),
                        "--cmake-arg=-DCMAKE_PREFIX_PATH=" + str(prefix) + ";" + str(output / "AdapterSources"),
                        *backend_args, *extra], env=env, check=True)
    print(f"{distribution} distribution and relocated consumers verified at {output}")


if __name__ == "__main__":
    main()
