"""Contract tests pinning Palm OS guideline conformance rules.

Each test corresponds to a rule in docs/reviews/palmos-guidelines-checklist.md
and cites the governing PalmSource document. These are source-level guards:
they fail when a refactor would silently drop platform-convention behavior.

Rules pinned here (checklist refs):
  F1/F2  event loop chain + appStopEvent termination (API Reference: event
         handling; Programmers Companion ch. on events)
  B2     alerts are system alert resources (Talt) invoked via FrmAlert*
         (API Reference: "Alert dialog— Alert Resource (Talt)")
  C1     Edit menu with the standard command set (UI Guidelines ch. 4)
  A2     no Exit command (UI Guidelines ch. 2 "Fitting In")
  A3     version string resource uses ID 1000 (Developing Palm OS 3.0
         Applications Pt 2, "Application Launcher": the Launcher displays
         the version from each application's tver resource, ID 1000)
  C2     editable fields enable Graffiti auto-shift (UI Guidelines ch. 6,
         "Enable Auto-Shifting for Most Text Fields"; PilRC v3.x AUTOSHIFT
         keyword sets the field's autoShift attribute bit)
  E3     list scrolling clamps so the last screenful is always full
         (UI Guidelines ch. 7, "Always Show a Screenful of Information")
  F7     application creator is a valid 4-character code (API Reference:
         appInfoType/appInfoCreator)
"""

import re
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
LIFECYCLE = ROOT / "src" / "lifecycle.c"
MAINFORM = ROOT / "src" / "mainform.c"
RCP = ROOT / "src" / "app.rcp"
MAKEFILE = ROOT / "Makefile"

ALERT_STYLES = ("CONFIRMATION", "INFORMATION", "ERROR", "QUESTION", "WARNING")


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


class EventLoopContractTests(unittest.TestCase):
    def test_event_loop_follows_palm_os_chain_and_stops_on_app_stop(self):
        body = function_body(LIFECYCLE, "PSEventLoop")
        order = ("EvtGetEvent(", "SysHandleEvent(", "MenuHandleEvent(",
                 "PSAppHandleEvent(", "FrmDispatchEvent(")
        positions = []
        for token in order:
            index = body.find(token)
            self.assertGreaterEqual(index, 0, "missing %s in PSEventLoop" % token)
            positions.append(index)
        self.assertEqual(positions, sorted(positions),
                         "PSEventLoop must dispatch in the order "
                         "EvtGetEvent -> SysHandleEvent -> MenuHandleEvent "
                         "-> app handler -> FrmDispatchEvent")
        self.assertIn("appStopEvent", body)
        self.assertRegex(body, r"while\s*\([^;]*appStopEvent[^;]*\)\s*;")


class AlertContractTests(unittest.TestCase):
    def alert_ids(self):
        text = rcp_text()
        ids = {}
        for match in re.finditer(r"ALERT\s+ID\s+(\w+)\s*\n\s*(\w+)", text):
            ids[match.group(1)] = match.group(2)
        return ids

    def test_every_alert_is_a_system_alert_style(self):
        ids = self.alert_ids()
        self.assertGreater(len(ids), 0, "no ALERT resources found")
        for alert_id, style in ids.items():
            self.assertIn(style, ALERT_STYLES,
                          "alert %s uses non-system style %s" % (alert_id, style))

    def test_code_only_raises_alerts_defined_in_the_resource_file(self):
        ids = set(self.alert_ids())
        for source in sorted((ROOT / "src").glob("*.c")):
            text = strip_comments(source.read_text(encoding="utf-8"))
            for match in re.finditer(r"Frm(?:Custom)?Alert\(\s*(\w+)\s*[,)]", text):
                self.assertIn(match.group(1), ids,
                              "%s raises undefined alert %s"
                              % (source.name, match.group(1)))


class MenuContractTests(unittest.TestCase):
    def pulldown_body(self, name):
        text = rcp_text()
        match = re.search(r'PULLDOWN\s+"%s"\s*\n\s*BEGIN(.*?)\n\s*END' % name,
                          text, re.S)
        self.assertIsNotNone(match, "no PULLDOWN %r" % name)
        return match.group(1)

    def test_edit_menu_has_the_standard_command_set(self):
        body = self.pulldown_body("Edit")
        for item in ("Undo", "Cut", "Copy", "Paste", "Select All"):
            self.assertIn('MENUITEM "%s"' % item, body,
                          "Edit menu is missing %r" % item)

    def test_no_exit_command_anywhere(self):
        text = rcp_text()
        self.assertNotRegex(text, r'MENUITEM\s+"Exit\b',
                            "UI Guidelines: no Exit command; users exit via "
                            "the Home icon")


class ResourceAttributeContractTests(unittest.TestCase):
    def test_version_resource_uses_launcher_id_1000(self):
        makefile = MAKEFILE.read_text(encoding="utf-8")
        self.assertRegex(
            makefile,
            r"VERSION\s+ID\s+1000\b",
            "the Launcher reads the version string from the tver resource "
            "with ID 1000 (Developing Palm OS 3.0 Pt 2, Application Launcher)")

    def test_editable_fields_enable_autoshift(self):
        text = rcp_text()
        fields = re.findall(r"^\s*FIELD\s+ID\s+(\w+)\b.*$", text, re.MULTILINE)
        self.assertGreater(len(fields), 0)
        for line in re.finditer(r"^\s*FIELD\s+ID\s+(\w+)\b.*$", text,
                                re.MULTILINE):
            field_id, declaration = line.group(1), line.group(0)
            if "NONEDITABLE" in declaration:
                continue
            self.assertIn("AUTOSHIFT", declaration,
                          "editable field %s must enable Graffiti auto-shift "
                          "(UI Guidelines: Enable Auto-Shifting for Most "
                          "Text Fields)" % field_id)

    def test_application_creator_is_a_valid_four_character_code(self):
        makefile = MAKEFILE.read_text(encoding="utf-8")
        match = re.search(r"APP_CREATOR\s*:=\s*(\S+)", makefile)
        self.assertIsNotNone(match)
        self.assertEqual(len(match.group(1)), 4,
                         "appInfo creator must be exactly 4 characters")


class ScrollingContractTests(unittest.TestCase):
    def test_main_list_scroll_clamps_to_a_full_screenful(self):
        max_top = function_body(MAINFORM, "PSMainMaxTop")
        self.assertRegex(max_top, r"gListCount\s*-\s*\(UInt16\)\s*visible",
                         "max top item must be count - visible so the last "
                         "screenful is always full (UI Guidelines ch. 7)")
        scroll = function_body(MAINFORM, "PSScrollMainList")
        self.assertIn("PSMainMaxTop(", scroll)
        self.assertIn("SclSetScrollBar(", scroll)


if __name__ == "__main__":
    unittest.main()