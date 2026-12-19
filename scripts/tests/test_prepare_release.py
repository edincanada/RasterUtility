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

"""Publication must reject partial, mixed-revision, and wrong-configuration releases."""
import importlib.util
import json
from pathlib import Path
import tempfile
import unittest
import zipfile

spec = importlib.util.spec_from_file_location("prepare_release", Path(__file__).resolve().parents[1] / "prepare_release.py")
release = importlib.util.module_from_spec(spec)
spec.loader.exec_module(release)
COMMIT = "a" * 40


class ReleaseValidationTests(unittest.TestCase):
    def packages(self, root):
        result = []
        for system, arch in sorted(release.PLATFORMS):
            for kind in ("STATIC", "SHARED"):
                result.append(self.package(root, system, arch, kind))
        result.append(self.package(root, "Any", "Any", "AdapterSources"))
        return result

    def package(self, root, system, arch, kind, commit=COMMIT, configuration=None):
        path = root / f"{system}-{arch}-{kind}.zip"
        with zipfile.ZipFile(path, "w") as archive:
            archive.writestr("share/RasterUtility/distribution.json", json.dumps({
                "version": "0.1.0", "source_commit": commit, "system": system, "architecture": arch,
                "distribution": kind, "configuration": configuration or ("Source" if kind == "AdapterSources" else "Release"),
            }))
        return path

    def test_complete_matrix_passes(self):
        with tempfile.TemporaryDirectory() as directory:
            self.assertEqual(len(release.validate(self.packages(Path(directory)), "v0.1.0", COMMIT)), 15)

    def test_missing_variant_fails(self):
        with tempfile.TemporaryDirectory() as directory:
            with self.assertRaisesRegex(ValueError, "Incomplete release matrix"):
                release.validate(self.packages(Path(directory))[1:], "v0.1.0", COMMIT)

    def test_mixed_commit_fails(self):
        with tempfile.TemporaryDirectory() as directory:
            root = Path(directory)
            packages = self.packages(root)
            self.package(root, "Linux", "x64", "SHARED", commit="b" * 40)
            with self.assertRaisesRegex(ValueError, "source commit mismatch"):
                release.validate(packages, "v0.1.0", COMMIT)

    def test_debug_binary_fails(self):
        with tempfile.TemporaryDirectory() as directory:
            root = Path(directory)
            packages = self.packages(root)
            self.package(root, "Windows", "x64", "STATIC", configuration="Debug")
            with self.assertRaisesRegex(ValueError, "non-Release binaries"):
                release.validate(packages, "v0.1.0", COMMIT)

    def test_identical_sources_with_different_zip_timestamps_pass(self):
        with tempfile.TemporaryDirectory() as directory:
            root = Path(directory)
            packages = self.packages(root)
            duplicate = root / "other-source-job.zip"
            with zipfile.ZipFile(packages[-1]) as original, zipfile.ZipFile(duplicate, "w") as archive:
                for name in original.namelist():
                    entry = zipfile.ZipInfo(name, date_time=(2026, 1, 2, 3, 4, 6))
                    archive.writestr(entry, original.read(name))
            self.assertEqual(len(release.validate([*packages, duplicate], "v0.1.0", COMMIT)), 15)

    def test_differing_adapter_sources_fail(self):
        with tempfile.TemporaryDirectory() as directory:
            root = Path(directory)
            packages = self.packages(root)
            duplicate = root / "other-source-job.zip"
            with zipfile.ZipFile(packages[-1]) as original, zipfile.ZipFile(duplicate, "w") as archive:
                for name in original.namelist():
                    archive.writestr(name, original.read(name))
                archive.writestr("share/RasterUtility/default-adapters/codec.cpp", "different sources")
            with self.assertRaisesRegex(ValueError, "inconsistent distribution"):
                release.validate([*packages, duplicate], "v0.1.0", COMMIT)


if __name__ == "__main__":
    unittest.main()
