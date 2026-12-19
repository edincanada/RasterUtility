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

"""Exercise hosted-asset checks without publishing or contacting GitHub."""
import importlib.util
import json
from pathlib import Path
import sys
import tempfile
import unittest
from unittest.mock import patch

spec = importlib.util.spec_from_file_location("verify_release", Path(__file__).resolve().parents[1] / "verify_release.py")
release = importlib.util.module_from_spec(spec)
spec.loader.exec_module(release)


class HostedReleaseTests(unittest.TestCase):
    def invoke(self, root, *, draft=True, contents=b"good", extra_asset=False, metadata_only=False):
        (root / "asset.zip").write_bytes(b"good")
        assets = [{"name": "asset.zip", "size": 4}]
        if extra_asset:
            assets.append({"name": "unexpected.zip", "size": 1})
        hosted = json.dumps({"url": "https://example.test/releases/v0.1.0", "isDraft": draft, "assets": assets})
        arguments = ["verify_release.py", "--repository", "owner/releases", "--tag", "v0.1.0", "--assets-dir", str(root)]
        arguments += ["--draft"] if draft else []
        arguments += ["--metadata-only"] if metadata_only else []

        def download(command, **kwargs):
            destination = Path(command[command.index("--dir") + 1])
            (destination / "asset.zip").write_bytes(contents)

        with patch.object(sys, "argv", arguments), patch.object(release.subprocess, "check_output", return_value=hosted), \
                patch.object(release.subprocess, "run", side_effect=download) as run:
            release.main()
            return run.call_count

    def test_draft_download_matches(self):
        with tempfile.TemporaryDirectory() as directory:
            self.assertEqual(self.invoke(Path(directory)), 1)

    def test_same_size_different_content_fails(self):
        with tempfile.TemporaryDirectory() as directory:
            with self.assertRaisesRegex(SystemExit, "checksum mismatch"):
                self.invoke(Path(directory), contents=b"evil")

    def test_unexpected_asset_fails(self):
        with tempfile.TemporaryDirectory() as directory:
            with self.assertRaisesRegex(SystemExit, "asset inventory"):
                self.invoke(Path(directory), extra_asset=True)

    def test_published_inventory_needs_no_second_download(self):
        with tempfile.TemporaryDirectory() as directory:
            self.assertEqual(self.invoke(Path(directory), draft=False, metadata_only=True), 0)


if __name__ == "__main__":
    unittest.main()
