"""Contract tests for the native in-app Help overview."""

import importlib.util
import re
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
RCP = ROOT / "src" / "app.rcp"
LIFECYCLE = ROOT / "src" / "lifecycle.c"
MODALLIST = ROOT / "src" / "modallist.c"


def load_guidelines_contract():
    spec = importlib.util.spec_from_file_location(
        "test_guidelines_contract",
        ROOT / "tools" / "test_guidelines_contract.py")
    module = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(module)
    return module


_guidelines = load_guidelines_contract()
strip_comments = _guidelines.strip_comments
function_body = _guidelines.function_body

OVERVIEW_TOKENS = (
    "PalmSid Help", "NOTE LIST", "5-WAY ON THE NOTE LIST", "NOTE SCREEN",
    "5-WAY ON THE NOTE SCREEN", "LINKS", "LINK AND INSERT LINK DIALOGS",
    "If a note is selected, press Left to leave the list selection.",
    "Tap a note", "category name", "Tap New", "Tap the title or body",
    "Press Center to enter link navigation mode (if the note has links).",
    "Up/Down choose a link; Center opens it.",
    "Press Left to leave link navigation and return to scrolling.",
    "From normal scrolling, Left goes back to the previous note.",
    "Left acts like Done: it saves the note and returns to the note list.",
    "Tap the body to edit.",
    "Done saves", "Back returns", "Link opens", "asks to create it",
    "[[Note Title]]", "[[Note Title|alternative text]]", "links to Note Title",
    "New Link [[]]", "Insert Link", "Up/Down",
    "Center", "Left", "Open or Insert", "i in the title bar",
    "this note's category",
)


def rcp_text():
    return strip_comments(RCP.read_text(encoding="utf-8"))


def form_body(name):
    match = re.search(
        r"(?ms)^FORM\s+ID\s+%s\s+AT\s+\([^)]*\)(.*?)^END\s*$" % re.escape(name),
        rcp_text())
    assert match is not None, "no FORM %s" % name
    return match.group(1)


def pulldown_body(name):
    match = re.search(
        r'PULLDOWN\s+"%s"\s*\n\s*BEGIN(.*?)\n\s*END' % re.escape(name),
        rcp_text(), re.S)
    assert match is not None, "no PULLDOWN %s" % name
    return match.group(1)


def case_section(body, label, next_labels):
    match = re.search(r"\bcase\s+" + re.escape(label) + r"\s*:", body)
    assert match is not None, "case %s not found" % label
    ends = [
        found.start()
        for found in (
            re.search(r"\bcase\s+" + re.escape(other) + r"\s*:", body[match.end() :])
            for other in next_labels
        )
        if found is not None
    ]
    end = match.end() + min(ends) if ends else len(body)
    return body[match.end() : end]


def decode_pilrc(text):
    result = []
    index = 0
    while index < len(text):
        char = text[index]
        if char != "\\":
            result.append(char)
            index += 1
            continue
        index += 1
        assert index < len(text), "dangling escape in PilRC string"
        escape = text[index]
        if escape == "n":
            result.append("\n")
            index += 1
        elif escape == "x":
            digits = text[index + 1 : index + 3]
            assert re.match(r"^[0-9A-Fa-f]{2}$", digits), \
                "bad hex escape in PilRC string: \\x%s" % digits
            result.append(chr(int(digits, 16)))
            index += 3
        elif escape in ("\\", '"'):
            result.append(escape)
            index += 1
        else:
            raise AssertionError("unknown PilRC escape: \\%s" % escape)
    return "".join(result)


def string_resources():
    strings = {}
    for match in re.finditer(
            r'(?m)^STRING\s+ID\s+(\w+)\s+"((?:[^"\\]|\\.)*)"\s*$',
            rcp_text()):
        strings[match.group(1)] = decode_pilrc(match.group(2))
    return strings


def assert_plain_help_text(case, text):
    for char in text:
        case.assertTrue(
            char == "\n" or char == "\x95" or 32 <= ord(char) <= 126,
            "unsupported help character %r" % char)
    for term in ("app focus", "object focus", "fnav", "link cursor", "modal"):
        case.assertNotIn(term, text.lower())


class HelpOverviewContractTests(unittest.TestCase):
    def test_main_and_note_forms_share_app_menu(self):
        for name in ("MainForm", "NoteForm"):
            self.assertRegex(form_body(name), r"\bMENUID\s+AppMenu\b")

    def test_options_menu_has_help_before_separator_and_about(self):
        body = pulldown_body("Options")
        self.assertRegex(body, r'MENUITEM\s+"Help"\s+ID\s+MenuHelp\s+"H"')
        help_pos = body.index("ID MenuHelp")
        sep_pos = body.index("MENUITEM SEPARATOR")
        about_pos = body.index("MenuAbout")
        self.assertLess(help_pos, sep_pos)
        self.assertLess(sep_pos, about_pos)

    def test_menu_help_calls_frmhelp_with_defined_overview_string(self):
        body = function_body(LIFECYCLE, "PSAppHandleEvent")
        section = case_section(body, "MenuHelp", ["MenuAbout"])
        self.assertIn("FrmHelp(HelpOverviewText)", section)
        self.assertRegex(section, r"return\s+true\s*;")
        self.assertNotIn("FrmInitForm", section)
        self.assertIn("HelpOverviewText", string_resources())

    def test_help_overview_text_is_plain_and_covers_required_topics(self):
        text = string_resources()["HelpOverviewText"]
        self.assertTrue(text.strip())
        for token in OVERVIEW_TOKENS:
            self.assertIn(token, text)
        assert_plain_help_text(self, text)
        self.assertLessEqual(len(text.encode("latin-1")), 4096)


class ModalTipsContractTests(unittest.TestCase):
    def test_picker_forms_are_modal_with_native_tips(self):
        link = form_body("LinkForm")
        insert = form_body("InsertLinkForm")
        self.assertRegex(link, r"(?m)^\s*MODAL\s*$")
        self.assertRegex(link, r"(?m)^\s*HELPID\s+HelpLinkTips\s*$")
        self.assertRegex(insert, r"(?m)^\s*MODAL\s*$")
        self.assertRegex(insert, r"(?m)^\s*HELPID\s+HelpInsertLinkTips\s*$")

    def test_insert_graffiti_removed_and_note_graffiti_kept(self):
        self.assertNotIn("GRAFFITISTATEINDICATOR", form_body("InsertLinkForm"))
        self.assertNotIn("GRAFFITISTATEINDICATOR", form_body("LinkForm"))
        self.assertIn("GRAFFITISTATEINDICATOR", form_body("NoteForm"))

    def test_modeless_and_about_forms_have_no_help_id(self):
        for name in ("MainForm", "NoteForm", "AboutForm"):
            self.assertNotRegex(form_body(name), r"(?m)^\s*HELPID\b")

    def test_tip_strings_cover_actions_and_total_budget(self):
        strings = string_resources()
        for name, action in (
                ("HelpLinkTips", "tap Open"),
                ("HelpInsertLinkTips", "tap Insert")):
            self.assertIn(name, strings)
            text = strings[name]
            for token in (action, "With 5-way:", "Up/Down", "Center", "Left"):
                self.assertIn(token, text)
            assert_plain_help_text(self, text)
        self.assertIn("category below the list", strings["HelpInsertLinkTips"])
        self.assertIn("this note's category", strings["HelpInsertLinkTips"])
        total = sum(len(text.encode("latin-1")) for text in strings.values())
        self.assertLessEqual(total, 4096)

    def test_modal_list_handler_has_no_custom_help_code(self):
        text = strip_comments(MODALLIST.read_text(encoding="utf-8"))
        self.assertNotIn("FrmHelp", text)
        self.assertNotIn("HELPID", text)


if __name__ == "__main__":
    unittest.main()
