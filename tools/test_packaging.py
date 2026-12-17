import unittest
from pathlib import Path

try:
    import tomllib
except ImportError:
    try:
        from pip._vendor import tomli as tomllib
    except ImportError:
        import tomli as tomllib

ROOT = Path(__file__).resolve().parent.parent
PYPROJECT = ROOT / "pyproject.toml"


def load_pyproject():
    return tomllib.loads(PYPROJECT.read_text(encoding="utf-8"))


class PackagingTests(unittest.TestCase):
    def test_project_metadata_is_dependency_free_and_uses_root_version(self):
        data = load_pyproject()
        project = data["project"]
        self.assertEqual(project["name"], "palmsid-sync")
        self.assertEqual(project["requires-python"], ">=3.7")
        self.assertEqual(project.get("dependencies", []), [])
        self.assertIn("version", project["dynamic"])
        self.assertNotIn("version", project)
        self.assertEqual(
            data["tool"]["setuptools"]["dynamic"]["version"],
            {"file": ["VERSION"]},
        )

    def test_project_uses_pep_639_license_and_modern_setuptools(self):
        data = load_pyproject()
        self.assertEqual(data["project"]["license"], "CC0-1.0")
        self.assertIn("setuptools>=77", data["build-system"]["requires"])

    def test_sync_console_script_is_declared(self):
        data = load_pyproject()
        self.assertEqual(
            data["project"]["scripts"]["palmsid-sync"],
            "palmsid_sync:main",
        )
        self.assertEqual(
            data["project"]["scripts"]["palmsid-sync-device"],
            "palmsid_wrapper:main",
        )

    def test_existing_sync_modules_are_mapped_from_sync_directory(self):
        data = load_pyproject()
        setuptools = data["tool"]["setuptools"]
        self.assertEqual(setuptools["package-dir"], {"": "sync"})
        expected = {"palmsid_pdb", "palmsid_state", "palmsid_sync", "palmsid_vault", "palmsid_wrapper"}
        self.assertEqual(set(setuptools["py-modules"]), expected)
        for module in expected:
            self.assertTrue((ROOT / "sync" / (module + ".py")).is_file())

    def test_readme_documents_installed_commands_and_pilot_xfer_prerequisite(self):
        text = (ROOT / "README.md").read_text(encoding="utf-8")
        self.assertIn("uv tool install", text)
        self.assertIn("pipx install", text)
        self.assertIn("palmsid-sync --vault", text)
        self.assertIn("palmsid-sync-device --vault", text)
        self.assertIn("pilot-xfer", text)
        self.assertIn("--backup-dir", text)


if __name__ == "__main__":
    unittest.main()
