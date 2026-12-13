import subprocess
import tempfile
import unittest
from pathlib import Path


BUILD = Path(__file__).resolve().parents[1] / "build.sh"


class BuildTest(unittest.TestCase):
    def setUp(self):
        directory = tempfile.TemporaryDirectory()
        self.addCleanup(directory.cleanup)
        self.iso = Path(directory.name) / "BT3 USA.iso"
        self.iso.write_bytes(b"fixture")

    def build(self, *options, ps5_host=None):
        # Given
        arguments = [*options]
        arguments.append(str(self.iso))
        if ps5_host:
            arguments.append(ps5_host)

        # When
        result = subprocess.run(
            ["bash", BUILD, *arguments], capture_output=True, text=True, check=False
        )

        # Then
        return result

    def test_should_run_all_build_steps_in_order(self):
        # Given
        # When
        result = self.build("--dry-run", "--jobs", "4")

        # Then
        self.assertEqual(result.returncode, 0, result.stderr)
        expected = [
            "setup.py",
            "--gen-only",
            "setup-toolchain.sh",
            "build-gl-sdk.sh",
            "build-mpeg2-sdk.sh",
            "configure.sh",
            "--target ps2x_ps5_title -j 4",
            "stage-game-data.sh",
        ]
        positions = [result.stdout.index(part) for part in expected]
        self.assertEqual(positions, sorted(positions))
        self.assertIn("No files were changed", result.stdout)

    def test_should_install_dependencies_and_deploy_only_when_requested(self):
        # Given
        # When
        result = self.build("--dry-run", "--install-deps", ps5_host="192.0.2.10")

        # Then
        self.assertEqual(result.returncode, 0, result.stderr)
        self.assertIn("--deps-only --install-deps", result.stdout)
        self.assertIn("deploy.sh 192.0.2.10", result.stdout)
        self.assertNotIn(" --check ", result.stdout)

    def test_should_reject_invalid_job_count(self):
        # Given
        # When
        result = self.build("--jobs", "0")

        # Then
        self.assertEqual(result.returncode, 2)
        self.assertIn("positive integer", result.stderr)

    def test_should_reject_a_missing_iso(self):
        # Given
        missing_iso = self.iso.with_name("missing.iso")

        # When
        result = subprocess.run(
            ["bash", BUILD, str(missing_iso)], capture_output=True, text=True, check=False
        )

        # Then
        self.assertEqual(result.returncode, 2)
        self.assertIn(str(missing_iso), result.stderr)


if __name__ == "__main__":
    unittest.main()
