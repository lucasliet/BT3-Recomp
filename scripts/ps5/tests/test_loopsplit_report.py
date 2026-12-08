import importlib.util
import tempfile
import unittest
from pathlib import Path

REPORT_PATH = Path(__file__).parents[1] / "loopsplit-report.py"
SPEC = importlib.util.spec_from_file_location("loopsplit_report", REPORT_PATH)
loopsplit_report = importlib.util.module_from_spec(SPEC)
SPEC.loader.exec_module(loopsplit_report)


class FightReportsTest(unittest.TestCase):
    def test_should_discard_interleaved_report_and_keep_complete_report(self):
        # Given
        valid = (
            "[loopsplit] per s: geomRun 108.8/3.1/48933/1910 "
            "composite 26.5/0.3/39358/938\n"
        )
        interleaved = (
            "[loopsplit] per s: geomRun 999.0/9.0/99999/9999 "
            "composite 294.9/0.2/19964/875[halfstep-mod] "
            "f pc=0x1c4de4 addr=0x1883a94 frame=4525\n"
        )
        with tempfile.TemporaryDirectory() as directory:
            path = Path(directory) / "fight.log"
            path.write_text(valid + interleaved)

            # When
            reports = loopsplit_report.fight_reports(path, 40)
            totals, _ = loopsplit_report.aggregate(reports)

        # Then
        self.assertEqual(reports, [valid.rstrip("\n")])
        self.assertEqual(totals["geomRun"], [108.8, 3.1, 48933.0, 1910.0])
        self.assertEqual(totals["composite"], [26.5, 0.3, 39358.0, 938.0])


if __name__ == "__main__":
    unittest.main()
