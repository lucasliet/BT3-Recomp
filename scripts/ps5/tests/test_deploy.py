import os
import subprocess
import tempfile
import unittest
from pathlib import Path


DEPLOY = Path(__file__).resolve().parents[1] / "deploy.sh"
FAKE_CURL = """#!/usr/bin/env bash
set -eu
printf '%s\\n' "$*" >> "$CURL_LOG"
case "$*" in
    *eboot.bin.upload*) exit "$FTP_STATUS" ;;
    *api/v1/scan*) printf '%s\\n' "$SCAN_RESULT" ;;
esac
"""


class DeployTest(unittest.TestCase):
    def setUp(self):
        directory = tempfile.TemporaryDirectory()
        self.addCleanup(directory.cleanup)
        root = Path(directory.name)
        self.dist = root / "PPSA91678"
        self.dist.mkdir()
        (self.dist / "eboot.bin").write_bytes(b"test payload")
        (self.dist / "asset.bin").write_bytes(b"test asset")
        fake_curl = root / "curl"
        fake_curl.write_text(FAKE_CURL)
        fake_curl.chmod(0o700)
        self.log = root / "curl.log"
        self.environ = {
            **os.environ,
            "PATH": f"{root}:{os.environ['PATH']}",
            "CURL_LOG": str(self.log),
            "FTP_STATUS": "0",
            "SCAN_RESULT": '{"status":0,"scan_queued":true}',
        }

    def deploy(self, *options):
        return subprocess.run(
            ["bash", DEPLOY, *options, "localhost", self.dist],
            env=self.environ,
            capture_output=True,
            text=True,
        )

    def test_should_stage_executable_before_requesting_rescan(self):
        result = self.deploy("--eboot-only")

        self.assertEqual(result.returncode, 0, result.stderr)
        upload, scan = self.log.read_text().splitlines()
        self.assertIn("eboot.bin.upload.", upload)
        self.assertIn("--quote -RNTO /data/homebrew/PPSA91678/eboot.bin", upload)
        self.assertNotIn("DELE", upload)
        self.assertIn("/api/v1/scan", scan)

    def test_should_skip_rescan_when_executable_upload_fails(self):
        self.environ["FTP_STATUS"] = "25"

        result = self.deploy("--eboot-only")

        self.assertNotEqual(result.returncode, 0)
        self.assertNotIn("/api/v1/scan", self.log.read_text())

    def test_should_fail_when_rescan_is_not_queued(self):
        self.environ["SCAN_RESULT"] = '{"status":1,"scan_queued":false}'

        result = self.deploy()

        self.assertNotEqual(result.returncode, 0)
        asset, executable, scan = self.log.read_text().splitlines()
        self.assertIn("asset.bin", asset)
        self.assertIn("eboot.bin.upload.", executable)
        self.assertIn("/api/v1/scan", scan)
        self.assertIn("did not queue", result.stderr)
