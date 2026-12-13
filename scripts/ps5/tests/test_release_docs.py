import re
import subprocess
import unittest
from pathlib import Path


ROOT = Path(__file__).resolve().parents[3]
DOCUMENTS = [
    ROOT / "README.md",
    ROOT / "docs/ps5/README.md",
    ROOT / "docs/ps5/development.md",
    ROOT / ".github/release-notes.md",
]


class ReleaseDocsTest(unittest.TestCase):
    def test_should_resolve_documentation_links_and_shell_commands(self):
        for document in DOCUMENTS:
            with self.subTest(document=document.name):
                # Given
                text = document.read_text()

                # When
                for reference in re.findall(r"\]\(([^)]+)\)", text):
                    if "/blob/main/" in reference:
                        target = ROOT / reference.split("/blob/main/")[1].split("#")[0]
                    elif reference.startswith("https:"):
                        continue
                    else:
                        target = document.parent / reference.split("#")[0]

                    # Then
                    self.assertTrue(target.is_file(), f"{document}: {reference}")
                    if "#" in reference:
                        anchors = {
                            heading.lower().replace(" ", "-")
                            for heading in re.findall(r"^#+ (.+)$", target.read_text(), re.M)
                        }
                        self.assertIn(reference.split("#")[1], anchors, reference)
                for block in re.findall(r"```sh\n(.*?)```", text, re.S):
                    subprocess.run(["bash", "-n"], input=block, text=True, check=True)
                    for command in re.findall(r"(?:scripts|games)/[\w./-]+\.(?:py|sh)", block):
                        self.assertTrue((ROOT / command).is_file(), command)


if __name__ == "__main__":
    unittest.main()
