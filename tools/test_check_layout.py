import ast
import sys
import tempfile
import unittest
from pathlib import Path
from unittest import mock

sys.path.insert(0, str(Path(__file__).resolve().parent))

import check_layout


class CheckLayoutSafetyNetTests(unittest.TestCase):
    def write_repo(self, root, rcp_text=None, header_text=None):
        src = root / "src"
        src.mkdir(parents=True, exist_ok=True)
        if header_text is None:
            header_text = "\n".join([
                "#define PS_TITLE_MAX 80",
                "#define PS_BODY_MAX 4096",
                "#define PS_VISIBLE_ITEMS 11",
                "#define PS_SEPARATOR_X1 2",
                "#define PS_SEPARATOR_X2 158",
                "#define PS_SEPARATOR_Y 30",
                "",
            ])
        if rcp_text is None:
            rcp_text = (Path(__file__).resolve().parent.parent / "src" / "app.rcp").read_text()
        (src / "app.h").write_text(header_text, encoding="utf-8")
        (src / "app.rcp").write_text(rcp_text, encoding="utf-8")
        return root

    def test_parse_constants_reads_required_values(self):
        header = """
#define PS_TITLE_MAX 80
#define PS_BODY_MAX 4096
#define PS_VISIBLE_ITEMS 11
#define PS_SEPARATOR_X1 2
#define PS_SEPARATOR_X2 158
#define PS_SEPARATOR_Y 30
"""
        values = check_layout.parse_constants(header)
        self.assertEqual(values["PS_TITLE_MAX"], 80)
        self.assertEqual(values["PS_BODY_MAX"], 4096)
        self.assertEqual(values["PS_VISIBLE_ITEMS"], 11)
        self.assertEqual(values["PS_SEPARATOR_X1"], 2)
        self.assertEqual(values["PS_SEPARATOR_X2"], 158)
        self.assertEqual(values["PS_SEPARATOR_Y"], 30)

    def test_parse_forms_reads_main_and_note_objects(self):
        rcp = (Path(__file__).resolve().parent.parent / "src" / "app.rcp").read_text()
        forms = check_layout.parse_forms(rcp)
        self.assertIn("MainForm", forms)
        self.assertIn("NoteForm", forms)
        main = forms["MainForm"]
        self.assertEqual(main["visible"].get("MainNoteList"), 11)
        note = forms["NoteForm"]
        self.assertEqual(note["maxchars"].get("NoteTitleField"), 80)
        self.assertEqual(note["maxchars"].get("NoteBodyField"), 4096)

    def test_parse_forms_rejects_unrecognized_object_line(self):
        rcp = "\n".join([
            "FORM ID Sample AT (0 0 160 160)",
            "BEGIN",
            "  LIST ID GoodList AT (0 16 150 121) VISIBLEITEMS 11",
            "  LISTX ID TypoList AT (0 16 150 121)",
            "END",
            "",
        ])
        with self.assertRaises(SystemExit):
            check_layout.parse_forms(rcp)

    def test_main_accepts_current_repo_layout(self):
        with tempfile.TemporaryDirectory() as name:
            root = self.write_repo(Path(name))
            with mock.patch.object(check_layout, "__file__", str(root / "tools" / "check_layout.py")):
                check_layout.main()

    def test_main_rejects_missing_constant(self):
        bad_header = """
#define PS_TITLE_MAX 80
#define PS_BODY_MAX 4096
#define PS_VISIBLE_ITEMS 11
#define PS_SEPARATOR_X1 2
#define PS_SEPARATOR_X2 158
"""
        with tempfile.TemporaryDirectory() as name:
            root = self.write_repo(Path(name), header_text=bad_header)
            with mock.patch.object(check_layout, "__file__", str(root / "tools" / "check_layout.py")):
                with self.assertRaises(SystemExit):
                    check_layout.main()


    def test_parse_constants_rejects_commented_out_definition(self):
        header = "\n".join([
            "/* #define PS_TITLE_MAX 80 */",
            "#define PS_BODY_MAX 4096",
            "#define PS_VISIBLE_ITEMS 11",
            "#define PS_SEPARATOR_X1 2",
            "#define PS_SEPARATOR_X2 158",
            "#define PS_SEPARATOR_Y 30",
            "",
        ])
        with self.assertRaises(SystemExit):
            check_layout.parse_constants(header)

    def test_parse_constants_ignores_commented_duplicate(self):
        header = "\n".join([
            "/* #define PS_TITLE_MAX 999 */",
            "// #define PS_BODY_MAX 1",
            "#define PS_TITLE_MAX 80",
            "#define PS_BODY_MAX 4096",
            "#define PS_VISIBLE_ITEMS 11",
            "#define PS_SEPARATOR_X1 2",
            "#define PS_SEPARATOR_X2 158",
            "#define PS_SEPARATOR_Y 30",
            "",
        ])
        values = check_layout.parse_constants(header)
        self.assertEqual(values["PS_TITLE_MAX"], 80)
        self.assertEqual(values["PS_BODY_MAX"], 4096)

    def test_parse_constants_tolerates_whitespace_variants(self):
        header = "\n".join([
            "  #  define PS_TITLE_MAX\t80  ",
            "\t#define\tPS_BODY_MAX\t4096",
            "#define PS_VISIBLE_ITEMS  11",
            "#define PS_SEPARATOR_X1   2",
            "#define PS_SEPARATOR_X2   158",
            "#define PS_SEPARATOR_Y    30",
            "",
        ])
        values = check_layout.parse_constants(header)
        self.assertEqual(values["PS_TITLE_MAX"], 80)
        self.assertEqual(values["PS_BODY_MAX"], 4096)

    def test_parse_constants_evaluates_integer_expressions(self):
        header = "\n".join([
            "#define PS_TITLE_MAX (40 * 2)",
            "#define PS_BODY_MAX (0x1000)",
            "#define PS_VISIBLE_ITEMS (10 + 1)",
            "#define PS_SEPARATOR_X1 2",
            "#define PS_SEPARATOR_X2 158",
            "#define PS_SEPARATOR_Y 30",
            "",
        ])
        values = check_layout.parse_constants(header)
        self.assertEqual(values["PS_TITLE_MAX"], 80)
        self.assertEqual(values["PS_BODY_MAX"], 4096)
        self.assertEqual(values["PS_VISIBLE_ITEMS"], 11)

    def test_parse_constants_without_ast_num(self):
        header = "\n".join([
            "#define PS_TITLE_MAX (40 * 2)",
            "#define PS_BODY_MAX (0x1000)",
            "#define PS_VISIBLE_ITEMS (10 + 1)",
            "#define PS_SEPARATOR_X1 2",
            "#define PS_SEPARATOR_X2 158",
            "#define PS_SEPARATOR_Y 30",
            "",
        ])
        had_num = hasattr(ast, "Num")
        old_num = getattr(ast, "Num", None)
        if had_num:
            delattr(ast, "Num")
        try:
            values = check_layout.parse_constants(header)
        finally:
            if had_num:
                ast.Num = old_num
        self.assertEqual(values["PS_TITLE_MAX"], 80)
        self.assertEqual(values["PS_BODY_MAX"], 4096)
        self.assertEqual(values["PS_VISIBLE_ITEMS"], 11)

    def test_parse_constants_handles_line_continuation(self):
        header = "\n".join([
            "#define PS_TITLE_MAX \\",
            "    80",
            "#define PS_BODY_MAX 4096",
            "#define PS_VISIBLE_ITEMS 11",
            "#define PS_SEPARATOR_X1 2",
            "#define PS_SEPARATOR_X2 158",
            "#define PS_SEPARATOR_Y 30",
            "",
        ])
        values = check_layout.parse_constants(header)
        self.assertEqual(values["PS_TITLE_MAX"], 80)

    def test_parse_constants_rejects_conflicting_duplicates(self):
        header = "\n".join([
            "#define PS_TITLE_MAX 80",
            "#define PS_TITLE_MAX 81",
            "#define PS_BODY_MAX 4096",
            "#define PS_VISIBLE_ITEMS 11",
            "#define PS_SEPARATOR_X1 2",
            "#define PS_SEPARATOR_X2 158",
            "#define PS_SEPARATOR_Y 30",
            "",
        ])
        with self.assertRaises(SystemExit):
            check_layout.parse_constants(header)


if __name__ == "__main__":
    unittest.main()
