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
            "image: tomari/prc-tools-remix@sha256:"
            "64cbe91d0418ca87cb9c249decd08b29bd6f73af6440ce4442671ebb0611cfda",
            text,
        )
        self.assertIn(
            "uses: actions/checkout@d23441a48e516b6c34aea4fa41551a30e30af803 # v6.1.0",
            text,
        )
        self.assertIn(
            "uses: softprops/action-gh-release@"
            "ceb6a26d4ab1ac6773a072d0c1d6130913baae18 # v3.0.6",
            text,
        )

    def test_workflow_guards_tag_version_and_publishes_prc_with_checksum(self):
        text = WORKFLOW.read_text(encoding="utf-8")

        self.assertIn("PALMOS_SDK: /opt/palmdev/sdk-3.5", text)
        self.assertIn("make clean && make build", text)
        self.assertIn("sha256sum out/PalmSid.prc > out/PalmSid.prc.sha256", text)
        self.assertIn("out/PalmSid.prc", text)
        self.assertIn("out/PalmSid.prc.sha256", text)
        self.assertIn("generate_release_notes: true", text)


if __name__ == "__main__":
    unittest.main()
