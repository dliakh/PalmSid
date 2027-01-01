import ast
import shutil
import sys
import tempfile
import unittest
from pathlib import Path
from unittest import mock

sys.path.insert(0, str(Path(__file__).resolve().parent))

import check_layout

REPO_ROOT = Path(__file__).resolve().parent.parent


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
        shutil.copytree(REPO_ROOT / "resources" / "icons",
                        root / "resources" / "icons")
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
        bitmaps = check_layout.parse_bitmaps(rcp)
        sizes = {
            name: check_layout.read_bitmap_size(REPO_ROOT / relative)
            for name, relative in bitmaps.items()
        }
        forms = check_layout.parse_forms(rcp, sizes)
        self.assertIn("MainForm", forms)
        self.assertIn("NoteForm", forms)
        main = forms["MainForm"]
        self.assertEqual(main["visible"].get("MainNoteList"), 11)
        note = forms["NoteForm"]
        self.assertEqual(note["maxchars"].get("NoteTitleField"), 80)
        self.assertEqual(note["maxchars"].get("NoteBodyField"), 4096)

    def about_with(self, bitmap_at="(67 18)", version_at="(8 44 140 12)"):
        rcp = "\n".join([
            "FORM ID AboutForm AT (2 2 156 156)",
            "MODAL",
            "BEGIN",
            '  TITLE "About PalmSid"',
            "  FORMBITMAP AT %s BITMAP Badge" % bitmap_at,
            "  FIELD ID AboutVersionField AT %s MAXCHARS 32 NONEDITABLE"
            % version_at,
            '  BUTTON "OK" ID AboutOkButton AT (51 136 54 13)',
            "END",
            "",
        ])
        form = check_layout.parse_forms(rcp, {"Badge": (22, 22)})["AboutForm"]
        form["name"] = "AboutForm"
        return form

    def test_parse_forms_accepts_modal_and_savebehind_attributes(self):
        standalone = "\n".join([
            "FORM ID Sample AT (2 2 156 156)",
            "MODAL",
            "SAVEBEHIND",
            "BEGIN",
            '  BUTTON "OK" ID SampleOk AT (51 136 54 13)',
            "END", "",
        ])
        header = "FORM ID HeaderModal AT (2 2 156 156) MODAL SAVEBEHIND\nBEGIN\nEND\n"
        self.assertEqual(check_layout.parse_forms(standalone)["Sample"]["attributes"],
                         {"MODAL", "SAVEBEHIND"})
        self.assertEqual(check_layout.parse_forms(header)["HeaderModal"]["attributes"],
                         {"MODAL", "SAVEBEHIND"})

    def test_parse_forms_rejects_unknown_form_attribute(self):
        rcp = "FORM ID Sample AT (0 0 160 160)\nBOGUS\nBEGIN\nEND\n"
        with self.assertRaises(SystemExit):
            check_layout.parse_forms(rcp)

    def test_parse_bitmaps_resolves_top_level_sources_and_rejects_duplicates(self):
        rcp = 'ICONFAMILYEX\nBEGIN\n  BITMAP "launcher.pbm" BPP 1 DENSITY 72\nEND\n' \
              'BITMAP ID Badge "resources/icons/icon_lg_1bpp.pbm"\n'
        self.assertEqual(check_layout.parse_bitmaps(rcp),
                         {"Badge": "resources/icons/icon_lg_1bpp.pbm"})
        duplicate = 'BITMAP ID Badge "a.pbm"\nBITMAP ID Badge "b.pbm"\n'
        with self.assertRaises(SystemExit):
            check_layout.parse_bitmaps(duplicate)

    def test_read_bitmap_size_reads_p1_and_rejects_bad_sources(self):
        with tempfile.TemporaryDirectory() as name:
            good = Path(name) / "good.pbm"
            good.write_text("P1\n22 22\n" + "0 " * 484 + "\n", encoding="ascii")
            self.assertEqual(check_layout.read_bitmap_size(good), (22, 22))
            with self.assertRaises(SystemExit):
                check_layout.read_bitmap_size(Path(name) / "missing.pbm")
            bad = Path(name) / "bad.pbm"
            bad.write_text("P3\n1 1\n255\n0 0 0\n", encoding="ascii")
            with self.assertRaises(SystemExit):
                check_layout.read_bitmap_size(bad)

    def test_parse_forms_reads_formbitmap_with_resolved_dimensions(self):
        forms = check_layout.parse_forms(
            'FORM ID AboutForm AT (2 2 156 156)\nMODAL\nBEGIN\n'
            '  FORMBITMAP AT (67 18) BITMAP Badge\nEND\n',
            {"Badge": (22, 22)})
        obj = check_layout.find_object(forms["AboutForm"], "Badge")
        self.assertEqual(obj["kind"], "FORMBITMAP")
        self.assertEqual(obj["rect"], (67, 18, 22, 22))

    def test_parse_forms_rejects_formbitmap_with_unknown_bitmap_id(self):
        rcp = ("FORM ID AboutForm AT (2 2 156 156)\nBEGIN\n"
               "  FORMBITMAP AT (67 18) BITMAP Missing\nEND\n")
        with self.assertRaises(SystemExit):
            check_layout.parse_forms(rcp, {})

    def test_parse_forms_rejects_malformed_formbitmap(self):
        rcp = ("FORM ID AboutForm AT (2 2 156 156)\nBEGIN\n"
               "  FORMBITMAP AT (67 18) Badge\nEND\n")
        with self.assertRaises(SystemExit):
            check_layout.parse_forms(rcp, {"Badge": (22, 22)})

    def test_check_form_accepts_about_modal_badge_layout(self):
        check_layout.check_form("AboutForm", self.about_with())

    def test_check_form_rejects_badge_inside_title_bar(self):
        with self.assertRaises(SystemExit):
            check_layout.check_form("AboutForm", self.about_with("(67 15)"))

    def test_check_form_rejects_object_outside_dialog_border(self):
        with self.assertRaises(SystemExit):
            check_layout.check_form("AboutForm", self.about_with("(1 18)"))
        with self.assertRaises(SystemExit):
            check_layout.check_form(
                "AboutForm", self.about_with(version_at="(10 44 145 12)"))

    def test_check_form_rejects_formbitmap_overlap(self):
        with self.assertRaises(SystemExit):
            check_layout.check_form(
                "AboutForm", self.about_with(version_at="(50 20 70 12)"))

    def test_check_form_allows_popup_trigger_overlap_with_paired_list(self):
        rcp = "\n".join([
            "FORM ID Sample AT (0 0 160 160)",
            "BEGIN",
            '  POPUPTRIGGER "Unfiled" ID SampleTrigger AT (86 128 72 13)',
            "  LIST ID SampleList AT (86 128 72 1) VISIBLEITEMS 1 NONUSABLE",
            "  POPUPLIST ID SampleTrigger SampleList",
            '  BUTTON "OK" ID SampleOk AT (18 146 54 13)',
            "END", "",
        ])
        form = check_layout.parse_forms(rcp)["Sample"]
        form["name"] = "Sample"
        check_layout.check_form("Sample", form)

    def test_check_form_rejects_unpaired_popup_trigger_overlap(self):
        rcp = "\n".join([
            "FORM ID Sample AT (0 0 160 160)",
            "BEGIN",
            '  POPUPTRIGGER "Unfiled" ID SampleTrigger AT (86 128 72 13)',
            "  LIST ID SampleList AT (86 128 72 1) VISIBLEITEMS 1 NONUSABLE",
            '  BUTTON "OK" ID SampleOk AT (18 146 54 13)',
            "END", "",
        ])
        form = check_layout.parse_forms(rcp)["Sample"]
        form["name"] = "Sample"
        with self.assertRaises(SystemExit):
            check_layout.check_form("Sample", form)

    def test_check_form_rejects_popup_trigger_overlapping_unpaired_named_list(self):
        rcp = "\n".join([
            "FORM ID Sample AT (0 0 160 160)",
            "BEGIN",
            '  POPUPTRIGGER "Unfiled" ID SampleTrigger AT (86 128 72 13)',
            "  LIST ID SampleList AT (86 128 72 1) VISIBLEITEMS 1 NONUSABLE",
            "  LIST ID OtherList AT (4 16 152 108) VISIBLEITEMS 9 NONUSABLE",
            "  POPUPLIST ID SampleTrigger OtherList",
            '  BUTTON "OK" ID SampleOk AT (18 146 54 13)',
            "END", "",
        ])
        form = check_layout.parse_forms(rcp)["Sample"]
        form["name"] = "Sample"
        with self.assertRaises(SystemExit):
            check_layout.check_form("Sample", form)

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

    def test_parse_string_ids_reads_top_level_strings_and_rejects_duplicates(self):
        self.assertEqual(
            check_layout.parse_string_ids(
                'STRING ID HelpOne "one"\nSTRING ID HelpTwo "two"\n'),
            {"HelpOne", "HelpTwo"})
        with self.assertRaises(SystemExit):
            check_layout.parse_string_ids(
                'STRING ID HelpOne "one"\nSTRING ID HelpOne "two"\n')

    def test_parse_forms_reads_helpid_before_begin_for_modal_form(self):
        rcp = ('FORM ID Sample AT (2 2 156 156)\nMODAL\nHELPID HelpTip\nBEGIN\n'
               '  BUTTON "OK" ID SampleOk AT (51 136 54 13)\nEND\n')
        form = check_layout.parse_forms(rcp, string_ids={"HelpTip"})["Sample"]
        self.assertEqual(form["attributes"], {"MODAL"})
        self.assertEqual(form["help_id"], "HelpTip")

    def test_parse_forms_rejects_helpid_after_begin(self):
        rcp = ('FORM ID Sample AT (2 2 156 156)\nMODAL\nBEGIN\nHELPID HelpTip\nEND\n')
        with self.assertRaises(SystemExit):
            check_layout.parse_forms(rcp, string_ids={"HelpTip"})

    def test_parse_forms_rejects_unknown_help_string_id(self):
        rcp = ('FORM ID Sample AT (2 2 156 156)\nMODAL\nHELPID Missing\nBEGIN\nEND\n')
        with self.assertRaises(SystemExit):
            check_layout.parse_forms(rcp, string_ids={"HelpTip"})

    def test_check_form_rejects_helpid_on_non_modal_form(self):
        rcp = 'FORM ID Sample AT (0 0 160 160)\nHELPID HelpTip\nBEGIN\nEND\n'
        form = check_layout.parse_forms(rcp, string_ids={"HelpTip"})["Sample"]
        form["name"] = "Sample"
        with self.assertRaises(SystemExit):
            check_layout.check_form("Sample", form)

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
