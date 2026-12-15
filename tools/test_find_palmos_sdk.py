import sys
import tempfile
import unittest
from pathlib import Path
from unittest import mock

sys.path.insert(0, str(Path(__file__).resolve().parent))

import find_palmos_sdk as sdk


class FindSdkTests(unittest.TestCase):
    def test_is_sdk_requires_header_and_library_directory(self):
        with tempfile.TemporaryDirectory() as name:
            root = Path(name)
            (root / "include").mkdir()
            (root / "include" / "PalmOS.h").write_text("", encoding="utf-8")
            self.assertFalse(sdk.is_sdk(str(root)))

            (root / "lib" / "m68k-palmos-coff").mkdir(parents=True)
            self.assertTrue(sdk.is_sdk(str(root)))

            self.assertFalse(sdk.is_sdk(""))
            self.assertFalse(sdk.is_sdk(None))

    def test_find_sdk_uses_compiler_root_when_no_known_sdk_exists(self):
        with mock.patch.object(sdk, "known_roots", return_value=[]), \
                mock.patch.object(sdk, "roots_from_compiler",
                                  return_value=["/compiler/sdk"]), \
                mock.patch.object(sdk, "is_sdk",
                                  side_effect=lambda path: path == "/compiler/sdk"), \
                mock.patch.object(sdk, "roots_from_palmdev_prep", return_value=[]), \
                mock.patch.object(sdk, "roots_from_known_dirs", return_value=[]):
            self.assertEqual(sdk.find_sdk("cc"), "/compiler/sdk")

    def test_find_sdk_falls_back_to_known_sdk_directories(self):
        with mock.patch.object(sdk, "known_roots", return_value=["/known"]), \
                mock.patch.object(sdk, "roots_from_compiler", return_value=[]), \
                mock.patch.object(sdk, "roots_from_palmdev_prep", return_value=[]), \
                mock.patch.object(sdk, "roots_from_known_dirs",
                                  return_value=["/known/sdk-4.0"]), \
                mock.patch.object(sdk, "is_sdk",
                                  side_effect=lambda path: path == "/known/sdk-4.0"):
            self.assertEqual(sdk.find_sdk("cc"), "/known/sdk-4.0")

    def test_find_sdk_returns_none_when_nothing_is_installed(self):
        with mock.patch.object(sdk, "known_roots", return_value=[]), \
                mock.patch.object(sdk, "roots_from_compiler", return_value=[]), \
                mock.patch.object(sdk, "roots_from_palmdev_prep", return_value=[]), \
                mock.patch.object(sdk, "roots_from_known_dirs", return_value=[]):
            self.assertIsNone(sdk.find_sdk("cc"))

    def test_palmdev_prep_wins_over_hardcoded_sdk_directory(self):
        with mock.patch.object(sdk, "known_roots", return_value=["/known"]), \
                mock.patch.object(sdk, "roots_from_compiler", return_value=[]), \
                mock.patch.object(sdk, "roots_from_palmdev_prep",
                                  return_value=["/configured/sdk"]), \
                mock.patch.object(sdk, "roots_from_known_dirs",
                                  return_value=["/known/sdk-3.5"]), \
                mock.patch.object(sdk, "is_sdk", return_value=True):
            self.assertEqual(sdk.find_sdk("cc"), "/configured/sdk")

    def test_known_dirs_only_accepts_sdk_prefixed_installations(self):
        with tempfile.TemporaryDirectory() as name:
            root = Path(name)
            good = root / "sdk-3.5"
            (good / "include").mkdir(parents=True)
            (good / "include" / "PalmOS.h").write_text("", encoding="utf-8")
            (good / "lib" / "m68k-palmos-coff").mkdir(parents=True)
            (root / "not-an-sdk").mkdir()

            self.assertEqual(sdk.roots_from_known_dirs([str(root)]), [str(good)])

    def test_compiler_search_list_is_parsed(self):
        output = (
            "ignored\n"
            "#include <...> search starts here:\n"
            " /opt/sdk/include\n"
            " /usr/include\n"
            "End of search list.\n"
        )
        result = mock.Mock(returncode=0, stdout=output)
        with mock.patch.object(sdk, "run", return_value=result):
            self.assertEqual(sdk.roots_from_compiler("cc"), ["/opt/sdk", "/usr"])

    def test_palmdev_prep_specs_are_parsed(self):
        result = mock.Mock(returncode=0, stdout="/opt/sdk/include /work/include")
        with mock.patch.object(sdk.shutil, "which",
                               return_value="/usr/bin/palmdev-prep"), \
                mock.patch.object(sdk, "run", return_value=result):
            self.assertEqual(sdk.roots_from_palmdev_prep(), ["/opt/sdk", "/work"])


if __name__ == "__main__":
    unittest.main()
