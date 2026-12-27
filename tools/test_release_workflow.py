import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
WORKFLOW = ROOT / ".github" / "workflows" / "release.yml"


class ReleaseWorkflowTests(unittest.TestCase):
    def test_workflow_pins_toolchain_and_actions(self):
        text = WORKFLOW.read_text(encoding="utf-8")

        self.assertIn("tags:\n      - 'v*'", text)
        self.assertIn("contents: write", text)
        self.assertIn(
            "tomari/prc-tools-remix@sha256:"
            "64cbe91d0418ca87cb9c249decd08b29bd6f73af6440ce4442671ebb0611cfda",
            text,
        )
        self.assertIn(
            "uses: actions/checkout@11bd71901bbe5b1630ceea73d27597364c9af683 # v4.2.2",
            text,
        )
        self.assertIn(
            "uses: softprops/action-gh-release@"
            "76df9a0d4636bcedaa4271df5a97749b18adabf5 # v3.0.6",
            text,
        )
        self.assertNotIn("\n    container:\n", text)

    def test_workflow_guards_tag_version_and_publishes_prc_with_checksum(self):
        text = WORKFLOW.read_text(encoding="utf-8")

        self.assertIn("docker run --rm \\", text)
        self.assertIn(
            "tomari/prc-tools-remix@sha256:"
            "64cbe91d0418ca87cb9c249decd08b29bd6f73af6440ce4442671ebb0611cfda",
            text,
        )
        self.assertIn("-e PALMOS_SDK=/opt/palmdev/sdk-3.5 \\", text)
        self.assertIn("-e PYTHON=python3 \\", text)
        self.assertIn('-v "$GITHUB_WORKSPACE:/workspace" \\', text)
        self.assertIn("if ! command -v python3 >/dev/null 2>&1; then", text)
        self.assertIn(
            "DEBIAN_FRONTEND=noninteractive apt-get install -y "
            "--no-install-recommends python3",
            text,
        )
        self.assertIn("python3 --version", text)
        self.assertIn("make clean && make build", text)
        self.assertIn(
            'grep -F "VERSION ID 1000 \\"$(cat VERSION)\\"" out/version.rcp',
            text,
            "release workflow must verify the tver resource at ID 1000",
        )
        self.assertNotIn('VERSION ID 1 \\"', text)
        self.assertIn("sha256sum out/PalmSid.prc > out/PalmSid.prc.sha256", text)
        self.assertIn("out/PalmSid.prc", text)
        self.assertIn("out/PalmSid.prc.sha256", text)
        self.assertIn("body_path: docs/releasing/RELEASE_NOTES.md", text)
        self.assertIn("generate_release_notes: true", text)

    def test_workflow_builds_smoke_tests_and_publishes_python_package(self):
        text = WORKFLOW.read_text(encoding="utf-8")

        self.assertIn("python3 -m venv .package-venv", text)
        self.assertIn(".package-venv/bin/python -m pip install --upgrade build", text)
        self.assertIn(".package-venv/bin/python -m build --outdir dist", text)
        self.assertIn("python3 -m venv .smoke-venv", text)
        self.assertIn(".smoke-venv/bin/python -m pip install --no-deps dist/*.whl", text)
        self.assertIn(".smoke-venv/bin/palmsid-sync --help", text)
        self.assertIn(".smoke-venv/bin/palmsid-sync-device --help", text)
        self.assertIn(
            'importlib.metadata.version("palmsid-sync")',
            text,
        )
        self.assertIn('test -n "$(ls dist/*.whl)"', text)
        self.assertIn('test -n "$(ls dist/*.tar.gz)"', text)
        self.assertIn("            dist/*\n", text)


if __name__ == "__main__":
    unittest.main()
