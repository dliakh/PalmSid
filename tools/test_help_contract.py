"""Contract tests for the native in-app Help overview."""

import re
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
RCP = ROOT / "src" / "app.rcp"
LIFECYCLE = ROOT / "src" / "lifecycle.c"
MODALLIST = ROOT / "src" / "modallist.c"

OVERVIEW_TOKENS = (
    "PalmSid Help", "MAIN LIST", "5-WAY ON THE MAIN LIST", "NOTE SCREEN",
    "5-WAY ON A NOTE", "LINKS", "LINK AND INSERT LINK DIALOGS",
    "Press Left to leave the list selection.", "If none is selected",
    "Tap a note", "category name", "Tap New",
    "Note menu: New Link, Insert Link, Delete Note.",
    "Edit menu: Undo, Cut, Copy, Paste, Select All.",
    "Options menu: Help, About PalmSid.", "Tap the title or body",
    "Done saves", "Back returns", "Link opens", "asks to create it",
    "[[Note Title]]", "New Link [[]]", "Insert Link", "Up/Down",
    "Center", "Left", "Open or Insert", "i in the title bar",
)


def strip_comments(text):
    return re.sub(r"/\*.*?\*/", "", text, flags=re.S)


def function_body(path, name):
    text = strip_comments(path.read_text(encoding="utf-8"))
    pattern = (
        r"(?:^|\n)\s*(?:static\s+)?[A-Za-z_][A-Za-z0-9_ \t*]*\b"
        + re.escape(name)
        + r"\s*\([^;{]*\)\s*\{"
    )
    match = re.search(pattern, text)
    if match is None:
        raise AssertionError("function %s not found in %s" % (name, path.name))
    start = match.end() - 1
    depth = 0
    for index in range(start, len(text)):
        if text[index] == "{":
            depth += 1
        elif text[index] == "}":
            depth -= 1
            if depth == 0:
                return text[start : index + 1]
    raise AssertionError("unterminated function %s in %s" % (name, path.name))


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


if __name__ == "__main__":
    unittest.main()
