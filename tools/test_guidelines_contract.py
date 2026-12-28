"""Contract tests pinning Palm OS guideline conformance rules.

Each test corresponds to a rule in docs/reviews/palmos-guidelines-checklist.md
and cites the governing PalmSource document. These are source-level guards:
they fail when a refactor would silently drop platform-convention behavior.

Rules pinned here (checklist refs):
  F1/F2  event loop chain + appStopEvent termination (API Reference: event
         handling; Programmers Companion ch. on events)
  B2     alerts are system alert resources (Talt) invoked via FrmAlert*
         (API Reference: "Alert dialog— Alert Resource (Talt)")
  B4     About dialog is the standard 156x156 form at (2,2) with a
         centered OK, no Cancel, reached from the Options menu
         (UI Guidelines ch. 3 "About Dialogs", Table 3.6)
  A5     application icon family: large 22x22 icon (tAIB ID 1000) and
         small 15x9 icon for Launcher list mode (tAIB ID 1001)
         (Programmer's Companion Vol 1, "Application Launcher"), plus
         optional double-density colour 44x44/30x18 members
         (UI Guidelines ch. 2 "Application Icons" and ch. 8 "Graphics")
  F8     resource handles from DmGetResource are released with
         DmReleaseResource (API Reference: "DmGetResource Function" —
         the application should call DmReleaseResource as soon as it
         finishes accessing the resource data)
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

import importlib.util
import re
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
ICON_DIR = ROOT / "resources" / "icons"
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



class CommandToolbarContractTests(unittest.TestCase):
    def cmd_bar_section(self):
        body = function_body(LIFECYCLE, "PSAppHandleEvent")
        match = re.search(
            r"menuCmdBarOpenEvent.*?(?=\n\s*if\s*\(\s*eventP->eType\s*==\s*menuEvent)",
            body,
            re.S,
        )
        self.assertIsNotNone(
            match,
            "PSAppHandleEvent must handle menuCmdBarOpenEvent before menuEvent",
        )
        return body, match.group(0)

    def test_delete_button_added_to_command_toolbar_on_main_and_note_forms(self):
        body, section = self.cmd_bar_section()
        self.assertIn("FrmGetActiveFormID()", section)
        self.assertIn("MainForm", section)
        self.assertIn("NoteForm", section)
        self.assertRegex(
            section,
            r"MenuCmdBarAddButton\s*\(\s*menuCmdBarOnRight\s*,\s*"
            r"BarDeleteBitmap\s*,\s*menuCmdBarResultMenuItem\s*,\s*"
            r"MenuDeleteNote\s*,\s*NULL\s*\)\s*;",
            "Delete button must be added to the right of the other buttons "
            "with BarDeleteBitmap and the existing MenuDeleteNote action",
        )
        self.assertNotRegex(
            section,
            r"MenuCmdBarAddButton\s*\(\s*1\s*,",
            "adding Delete at position 1 before the field manager buttons "
            "left it leftmost on the Tungsten E",
        )
        self.assertIn("FldHandleEvent(", section)
        self.assertIn("FrmGetFocus(", section)
        self.assertIn("FrmGetObjectType(", section)
        self.assertIn("frmFieldObj", section)
        self.assertIn("FrmGetObjectPtr(", section)
        self.assertRegex(
            section,
            r"FldHandleEvent\s*\([^;]*\)\s*;[\s\S]*?"
            r"eventP->data\.menuCmdBarOpen\.preventFieldButtons\s*=\s*true"
            r"\s*;[\s\S]*?"
            r"MenuCmdBarAddButton\s*\(\s*menuCmdBarOnRight\s*,",
            "the focused field must add its native edit buttons before "
            "Delete is added to their right; suppress duplicate field "
            "button additions during form dispatch",
        )
        self.assertRegex(section, r"return\s+false\s*;")
        self.assertNotIn("return true", section)
        self.assertIn("case MenuDeleteNote:", body)
        self.assertIn("PSDeleteCurrent()", body)
        self.assertIn("PSDeleteListSelection()", body)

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

    def test_main_list_draw_clips_to_list_bounds_and_restores_clip(self):
        draw = function_body(MAINFORM, "PSDrawMainList")
        self.assertIn("FrmGetObjectBounds(", draw)
        self.assertIn("eraseBounds = listBounds;", draw)
        self.assertIn("WinGetDisplayExtent(", draw)
        self.assertIn("WinEraseRectangle(&eraseBounds, 0)", draw)
        self.assertNotIn("WinEraseRectangle(&listBounds, 0)", draw)
        self.assertRegex(draw, r"eraseBounds\.topLeft\.x\s*>\s*0")
        self.assertRegex(draw, r"eraseBounds\.topLeft\.x--")
        self.assertRegex(draw, r"eraseBounds\.topLeft\.y\s*>\s*0")
        self.assertRegex(draw, r"eraseBounds\.topLeft\.y--")
        self.assertGreaterEqual(
            len(re.findall(r"eraseBounds\.extent\.x\+\+", draw)), 2,
            "outer border must be erased one pixel past each visible side")
        self.assertGreaterEqual(
            len(re.findall(r"eraseBounds\.extent\.y\+\+", draw)), 2,
            "outer border must be erased one pixel past each visible side")
        self.assertIn("WinGetClip(&savedClip)", draw)
        self.assertIn("WinSetClip(&listBounds)", draw)
        self.assertIn("LstDrawList(listP)", draw)
        get_clip = draw.find("WinGetClip(&savedClip)")
        erase = draw.find("WinEraseRectangle(&eraseBounds, 0)")
        set_clip = draw.find("WinSetClip(&listBounds)")
        draw_list = draw.find("LstDrawList(listP)")
        restore_clip = draw.find("WinSetClip(&savedClip)", draw_list + 1)
        self.assertGreaterEqual(get_clip, 0)
        self.assertGreaterEqual(erase, get_clip)
        self.assertGreaterEqual(set_clip, erase)
        self.assertGreaterEqual(draw_list, set_clip)
        self.assertGreaterEqual(restore_clip, draw_list)
        self.assertEqual(draw.count("LstDrawList("), 1)

    def test_main_form_only_draws_lists_through_the_clipped_helper(self):
        text = strip_comments(MAINFORM.read_text(encoding="utf-8"))
        self.assertEqual(text.count("LstDrawList("), 1)


class AboutDialogContractTests(unittest.TestCase):
    def pulldown_body(self, name):
        text = rcp_text()
        match = re.search(r'PULLDOWN\s+"%s"\s*\n\s*BEGIN(.*?)\n\s*END' % name,
                          text, re.S)
        self.assertIsNotNone(match, "no PULLDOWN %r" % name)
        return match.group(1)

    def about_form(self):
        text = rcp_text()
        match = re.search(
            r"FORM\s+ID\s+AboutForm\s+AT\s+\(([^)]*)\)(.*?)\nEND", text, re.S)
        self.assertIsNotNone(match, "no AboutForm found")
        return [int(part) for part in match.group(1).split()], match.group(2)

    def test_about_dialog_follows_the_standard_geometry(self):
        geometry, body = self.about_form()
        self.assertEqual(geometry, [2, 2, 156, 156],
                         "About dialog must be 156x156 at (2,2) "
                         "(UI Guidelines Table 3.6)")
        self.assertRegex(body, r"(?m)^\s*MODAL\s*$",
                         "AboutForm must be MODAL so Palm OS draws the "
                         "native modal title bar and frame")
        self.assertIn('TITLE "About PalmSid"', body)
        self.assertRegex(
            body,
            r'BUTTON\s+"OK"\s+ID\s+AboutOkButton\s+AT\s+\(51 136 54 13\)',
            "About dialog must keep a single centered OK button at "
            "(51 136 54 13)")
        self.assertNotIn("Cancel", body,
                         "About dialog must not have a Cancel button "
                         "(UI Guidelines: About Dialogs)")

    def test_about_dialog_embeds_centered_monochrome_badge(self):
        _, body = self.about_form()
        badge = re.search(
            r"FORMBITMAP\s+AT\s+\((\d+)\s+(\d+)\)\s+BITMAP\s+(\w+)",
            body)
        self.assertIsNotNone(
            badge, "AboutForm must embed the product badge form bitmap")
        x, y, bitmap_id = (int(badge.group(1)), int(badge.group(2)),
                           badge.group(3))
        self.assertEqual(bitmap_id, "AboutBadgeBitmap")
        self.assertRegex(
            rcp_text(),
            r'BITMAP\s+ID\s+AboutBadgeBitmap\s+'
            r'"resources/icons/icon_lg_1bpp\.pbm"',
            "AboutBadgeBitmap must reuse the 1-bit gem-in-circle badge")
        width, height, _ = read_pbm(ICON_DIR / "icon_lg_1bpp.pbm")
        self.assertEqual((width, height), (22, 22))
        self.assertEqual((x, y), (67, 18),
                         "badge must be centered below the modal title bar")
        self.assertEqual(x + width // 2, 156 // 2)
        self.assertGreaterEqual(x, 2)
        self.assertGreaterEqual(y, 16)
        self.assertLessEqual(x + width, 154)
        self.assertLessEqual(y + height, 154)
        expected_fields = {
            "AboutVersionField": (8, 44, 140, 12),
            "AboutCopyrightField": (8, 60, 140, 24),
            "AboutSupportField": (8, 92, 140, 24),
        }
        for name, expected in expected_fields.items():
            match = re.search(
                r"FIELD\s+ID\s+%s\s+AT\s+\(([^)]*)\)" % name, body)
            self.assertIsNotNone(match, "missing field %s" % name)
            rect = tuple(int(part) for part in match.group(1).split())
            self.assertEqual(rect, expected)
            fx, fy, fw, fh = rect
            self.assertGreaterEqual(fx, 2)
            self.assertGreaterEqual(fy, 16,
                                    "%s must stay below the modal title bar" % name)
            self.assertLessEqual(fx + fw, 154)
            self.assertLessEqual(fy + fh, 154)

    def test_about_command_lives_in_the_options_menu(self):
        options = self.pulldown_body("Options")
        self.assertRegex(options,
                         r'MENUITEM\s+"About[^"]*"\s+ID\s+MenuAbout\b',
                         "Options pulldown must carry the About command "
                         "(UI Guidelines: About is reached from the Options "
                         "menu on the main form)")
        note = self.pulldown_body("Note")
        self.assertNotIn("About", note,
                         "About belongs in Options, not the Note pulldown")

    def test_about_dialog_is_shown_modally_not_as_an_alert(self):
        body = function_body(LIFECYCLE, "PSShowAboutDialog")
        for token in ("FrmInitForm(AboutForm)", "FrmDoDialog(",
                      "FrmDeleteForm("):
            self.assertIn(token, body,
                          "PSShowAboutDialog must use %s" % token)
        lifecycle = strip_comments(LIFECYCLE.read_text(encoding="utf-8"))
        self.assertNotRegex(lifecycle, r"FrmAlert\(\s*AlertAbout\s*\)",
                            "About must be a dialog form, not a Talt alert")

    def test_about_dialog_restores_previous_active_form(self):
        body = function_body(LIFECYCLE, "PSShowAboutDialog")
        save = re.search(r"\b(\w+)\s*=\s*FrmGetActiveForm\s*\(\s*\)\s*;", body)
        self.assertIsNotNone(
            save,
            "PSShowAboutDialog must save the active form before showing "
            "the About dialog")
        previous = save.group(1)
        self.assertLess(
            save.start(), body.find("FrmInitForm(AboutForm)"),
            "PSShowAboutDialog must capture the active form before "
            "opening AboutForm")
        self.assertRegex(
            body,
            r"if\s*\(\s*%s\s*!=\s*NULL\s*\)\s*\{\s*"
            r"FrmSetActiveForm\s*\(\s*%s\s*\)\s*;"
            % (re.escape(previous), re.escape(previous)),
            "PSShowAboutDialog must restore the previously active form "
            "when it exists")
        self.assertNotIn(
            "MainForm", body,
            "PSShowAboutDialog must not hardcode returning to MainForm; "
            "Options -> About is reachable from NoteForm too")

    def test_about_dialog_redraws_previous_form_after_closing(self):
        body = function_body(LIFECYCLE, "PSShowAboutDialog")
        save = re.search(r"\b(\w+)\s*=\s*FrmGetActiveForm\s*\(\s*\)\s*;", body)
        self.assertIsNotNone(save)
        previous = save.group(1)
        restore = re.search(
            r"if\s*\(\s*%s\s*!=\s*NULL\s*\)\s*\{\s*"
            r"FrmSetActiveForm\s*\(\s*%s\s*\)\s*;\s*"
            r"FrmUpdateForm\s*\(\s*FrmGetFormId\s*\(\s*%s\s*\)\s*,\s*"
            r"frmRedrawUpdateCode\s*\)\s*;\s*\}"
            % ((re.escape(previous),) * 3),
            body,
        )
        self.assertIsNotNone(
            restore,
            "PSShowAboutDialog must request a full redraw of the restored "
            "previous form with FrmUpdateForm(FrmGetFormId(previous), "
            "frmRedrawUpdateCode) so dialog pixels do not remain")
        delete = body.find("FrmDeleteForm(")
        self.assertGreaterEqual(delete, 0)
        self.assertGreater(
            restore.start(), delete,
            "redraw must be requested after the About dialog is deleted")

    def test_version_resource_id_constant_matches_the_launcher_id(self):
        app_h = (ROOT / "src" / "app.h").read_text(encoding="utf-8")
        self.assertRegex(app_h, r"#\s*define\s+PS_TVER_ID\s+1000\b",
                         "PS_TVER_ID must stay 1000: the Makefile writes "
                         "the tver resource with ID 1000 and the About "
                         "dialog reads it back at runtime")


def read_pbm(path):
    """Decode an ASCII netpbm P1 bitmap. Returns (width, height, rows)
    where rows[y][x] is True for a black (foreground) pixel."""
    tokens = path.read_text(encoding="ascii").split()
    assert tokens[0] == "P1", "%s is not an ASCII PBM" % path.name
    width, height = int(tokens[1]), int(tokens[2])
    bits = tokens[3:]
    assert len(bits) == width * height, "%s pixel count mismatch" % path.name
    rows = []
    for y in range(height):
        row = bits[y * width : (y + 1) * width]
        rows.append([bit == "1" for bit in row])
    return width, height, rows


def read_1bpp_bmp(path):
    """Decode a 1bpp Windows BMP. Returns (width, height, rows) where
    rows[y][x] is True for a black (foreground) pixel."""
    data = path.read_bytes()
    assert data[:2] == b"BM", "%s is not a BMP" % path.name
    offset = int.from_bytes(data[10:14], "little")
    width = int.from_bytes(data[18:22], "little", signed=True)
    height = int.from_bytes(data[22:26], "little", signed=True)
    assert int.from_bytes(data[28:30], "little") == 1, \
        "%s is not a 1bpp BMP" % path.name
    row_bytes = ((width + 31) // 32) * 4
    rows = []
    for y in range(height):
        # BMP rows are stored bottom-up; bit 1 is white, bit 0 is black.
        start = offset + (height - 1 - y) * row_bytes
        word = int.from_bytes(data[start : start + row_bytes].ljust(4, b"\0"),
                              "big")
        rows.append([not (word >> (31 - x) & 1) for x in range(width)])
    return width, height, rows


def read_ppm(path):
    """Decode a binary netpbm P6 colour image. Returns (width, height, rows)
    where rows[y][x] is an (r, g, b) tuple."""
    data = path.read_bytes()
    assert data[:2] == b"P6", "%s is not a binary PPM (P6)" % path.name
    index = 2
    values = []
    while len(values) < 3:
        while data[index:index + 1].isspace():
            index += 1
        if data[index:index + 1] == b"#":
            while data[index:index + 1] not in (b"\n", b"\r"):
                index += 1
            continue
        start = index
        while not data[index:index + 1].isspace():
            index += 1
        values.append(int(data[start:index]))
    index += 1  # single whitespace byte after maxval
    width, height, maxval = values
    assert maxval == 255, "%s has non-8-bit samples" % path.name
    pixels = data[index:]
    assert len(pixels) == width * height * 3, \
        "%s pixel payload size mismatch" % path.name
    rows = []
    for y in range(height):
        row = []
        for x in range(width):
            offset = (y * width + x) * 3
            row.append(tuple(pixels[offset:offset + 3]))
        rows.append(row)
    return width, height, rows


def load_icon_generator():
    spec = importlib.util.spec_from_file_location(
        "generate_palmsid_icons",
        ROOT / "tools" / "generate_palmsid_icons.py")
    gen = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(gen)
    return gen


class LauncherIconContractTests(unittest.TestCase):
    def icon_block(self, keyword):
        text = rcp_text()
        match = re.search(r"\b%s\b\s*\n\s*BEGIN(.*?)\n\s*END" % keyword,
                          text, re.S)
        self.assertIsNotNone(match, "missing %s block in app.rcp" % keyword)
        return match.group(1)

    def test_icon_family_and_small_icon_family_are_declared(self):
        large = self.icon_block("ICONFAMILYEX")
        self.assertIn("icon_lg_1bpp", large,
                      "ICONFAMILYEX must embed the large icon bitmap")
        self.assertRegex(large, r"BPP\s+1\b",
                         "the large icon must be a 1-bit bitmap")
        small = self.icon_block("SMALLICONFAMILYEX")
        self.assertIn("icon_sm_1bpp", small,
                      "SMALLICONFAMILYEX must embed the small icon bitmap")
        self.assertRegex(small, r"BPP\s+1\b",
                         "the small icon must be a 1-bit bitmap")

    def icon_bitmap_entries(self, keyword):
        block = self.icon_block(keyword)
        return [
            (match.group(1), int(match.group(2)), int(match.group(3)))
            for match in re.finditer(
                r'BITMAP\s+"([^"]+)"\s+BPP\s+(\d+)\s+DENSITY\s+(\d+)',
                block)
        ]

    def test_icon_families_keep_low_density_1bpp_and_add_color_d144(self):
        self.assertEqual(
            self.icon_bitmap_entries("ICONFAMILYEX"),
            [("resources/icons/icon_lg_1bpp.pbm", 1, 72),
             ("resources/icons/icon_lg_8bpp_d144.ppm", 8, 144)],
            "ICONFAMILYEX must keep the low-density 1bpp entry and add the "
            "8bpp 144dpi colour entry")
        self.assertEqual(
            self.icon_bitmap_entries("SMALLICONFAMILYEX"),
            [("resources/icons/icon_sm_1bpp.pbm", 1, 72),
             ("resources/icons/icon_sm_8bpp_d144.ppm", 8, 144)],
            "SMALLICONFAMILYEX must keep the low-density 1bpp entry and add "
            "the 8bpp 144dpi colour entry")

    def test_icon_bitmaps_referenced_by_the_resource_file_exist(self):
        text = rcp_text()
        for match in re.finditer(r'BITMAP\s+"([^"]+)"', text):
            path = ROOT / match.group(1)
            self.assertTrue(path.is_file(),
                            "app.rcp references missing bitmap %s" % path)

    def test_icon_sizes_match_the_launcher_requirements(self):
        # Programmer's Companion Vol 1: large icon 22x22 (ID 1000),
        # small icon 15x9 for Launcher list mode (ID 1001).
        width, height, _ = read_pbm(ICON_DIR / "icon_lg_1bpp.pbm")
        self.assertEqual((width, height), (22, 22),
                         "large icon must be 22x22")
        width, height, _ = read_pbm(ICON_DIR / "icon_sm_1bpp.pbm")
        self.assertEqual((width, height), (15, 9),
                         "small icon must be 15x9")

    def test_bmp_and_pbm_carry_the_same_pixels(self):
        # The .pbm is what PilRC reads (its BMP loader is broken on 64-bit
        # hosts); the .bmp is the artwork. Both must describe one image.
        for stem in ("icon_lg_1bpp", "icon_sm_1bpp"):
            self.assertEqual(read_1bpp_bmp(ICON_DIR / (stem + ".bmp")),
                             read_pbm(ICON_DIR / (stem + ".pbm")),
                             "%s.bmp and %s.pbm disagree" % (stem, stem))

    def test_committed_icons_match_the_generator_grids(self):
        # The bitmaps are files, the artwork is the ASCII grid in
        # tools/generate_palmsid_icons.py; the two must not drift apart.
        gen = load_icon_generator()
        for grid, stem in ((gen.large_icon, "icon_lg_1bpp"),
                           (gen.small_icon, "icon_sm_1bpp")):
            expected = [[ch != "." for ch in row] for row in grid]
            _, _, rows = read_pbm(ICON_DIR / (stem + ".pbm"))
            self.assertEqual(rows, expected,
                             "%s does not match its generator grid" % stem)

    def test_large_icon_is_a_circular_badge(self):
        width, height, rows = read_pbm(ICON_DIR / "icon_lg_1bpp.pbm")
        self.assertEqual((width, height), (22, 22))
        for y in (0, height - 1):
            for x in (0, width - 1):
                self.assertFalse(rows[y][x],
                                 "circular badge must leave corner (%d,%d) "
                                 "as background" % (x, y))
        middle_row = rows[11]
        self.assertTrue(any(middle_row[:3]),
                        "ring must touch the left mid-edge")
        self.assertTrue(any(middle_row[-3:]),
                        "ring must touch the right mid-edge")
        for band in (10, 11):
            self.assertTrue(any(rows[y][band] for y in range(3)),
                            "ring must touch the top mid-edge")
            self.assertTrue(any(rows[y][band] for y in range(height - 3,
                                                              height)),
                            "ring must touch the bottom mid-edge")
        # A straight-edged diamond can also touch all four mid-edges and be
        # symmetric; the ring must also pass through the diagonal directions.
        for x, y in ((3, 3), (18, 3), (3, 18), (18, 18)):
            self.assertTrue(rows[y][x],
                            "ring must pass through the diagonal (%d,%d)"
                            % (x, y))
        for y, row in enumerate(rows):
            self.assertEqual(row, list(reversed(row)),
                             "row %d is not horizontally symmetric" % y)
        self.assertEqual(rows, list(reversed(rows)),
                         "badge is not vertically symmetric")
        inner = [pixel for row in rows[4:18] for pixel in row[4:18]]
        self.assertTrue(any(inner),
                        "interior glyph must contain black pixels")
        self.assertFalse(all(inner),
                         "interior must leave white space around the glyph")

    def test_one_bit_icons_place_the_gem_glyph_inside_the_badge(self):
        _, _, large = read_pbm(ICON_DIR / "icon_lg_1bpp.pbm")
        # The gem diamond starts just inside the top of the ring and is
        # centered; the old two-ring link left this area white.
        self.assertEqual(large[4][9:13], [False, True, True, False],
                         "large badge must carry the gem diamond tip at top")
        self.assertEqual(large[5][8:14],
                         [False, True, True, True, True, False],
                         "gem must widen below its centered tip")
        self.assertEqual(large[10][7:15],
                         [True, True, False, False, False, False, True, True],
                         "gem must keep its symmetric chevron facets")
        self.assertEqual(large[16][8:14],
                         [False, True, True, True, True, False],
                         "gem must narrow toward its bottom tip")
        self.assertEqual(large[17][9:13], [False, True, True, False],
                         "large badge must carry the gem diamond tip at bottom")

        _, _, small = read_pbm(ICON_DIR / "icon_sm_1bpp.pbm")
        self.assertEqual(small[2][6:9], [False, True, False],
                         "small badge must carry the gem tip at top")
        self.assertEqual(small[3][4:11],
                         [False, True, True, True, True, True, False],
                         "small gem must widen below its tip")
        self.assertEqual(
            small[4][2:13],
            [False, True, True, True, False, False, False,
             True, True, True, False],
            "small gem must keep its symmetric chevron facets")
        self.assertEqual(small[6][6:9], [False, True, False],
                         "small badge must carry the gem tip at bottom")

    def test_hi_res_color_icons_match_double_density_dimensions(self):
        width, height, _ = read_ppm(ICON_DIR / "icon_lg_8bpp_d144.ppm")
        self.assertEqual((width, height), (44, 44),
                         "colour large icon must be double-density 44x44")
        width, height, _ = read_ppm(ICON_DIR / "icon_sm_8bpp_d144.ppm")
        self.assertEqual((width, height), (30, 18),
                         "colour small icon must be double-density 30x18")

    def test_committed_color_icons_match_the_generator_grids(self):
        gen = load_icon_generator()
        for grid, stem in (
                (gen.large_icon_color, "icon_lg_8bpp_d144"),
                (gen.small_icon_color, "icon_sm_8bpp_d144")):
            expected = [[gen.COLOR_PALETTE[ch] for ch in row]
                        for row in grid]
            _, _, rows = read_ppm(ICON_DIR / (stem + ".ppm"))
            self.assertEqual(rows, expected,
                             "%s does not match its generator grid" % stem)

    def test_hi_res_color_icons_use_palm_system_palette_colors(self):
        # PilRC maps PPM pixels to the Palm OS 256-colour system palette
        # without a colour table; the 6-level channel cube is exact there.
        levels = {255, 204, 153, 102, 51, 0}
        for stem in ("icon_lg_8bpp_d144", "icon_sm_8bpp_d144"):
            _, _, rows = read_ppm(ICON_DIR / (stem + ".ppm"))
            for row in rows:
                for red, green, blue in row:
                    self.assertIn(red, levels)
                    self.assertIn(green, levels)
                    self.assertIn(blue, levels)

    def test_hi_res_color_icons_are_circular_badges(self):
        white = (255, 255, 255)
        blue = (0, 0, 204)
        width, height, rows = read_ppm(ICON_DIR / "icon_lg_8bpp_d144.ppm")
        self.assertEqual((width, height), (44, 44))
        for y in (0, height - 1):
            for x in (0, width - 1):
                self.assertEqual(rows[y][x], white,
                                 "colour badge must leave corner (%d,%d) "
                                 "white" % (x, y))
        for y in (21, 22):
            self.assertTrue(any(pixel != white for pixel in rows[y][:2]),
                            "colour ring must touch the left mid-edge")
            self.assertTrue(any(pixel != white for pixel in rows[y][-2:]),
                            "colour ring must touch the right mid-edge")
        for x in (21, 22):
            self.assertTrue(any(rows[y][x] != white for y in range(2)),
                            "colour ring must touch the top mid-edge")
            self.assertTrue(any(rows[y][x] != white
                                for y in range(height - 2, height)),
                            "colour ring must touch the bottom mid-edge")
        for x, y in ((6, 6), (37, 6), (6, 37), (37, 37)):
            self.assertNotEqual(rows[y][x], white,
                                "colour ring must pass through the diagonal "
                                "(%d,%d)" % (x, y))
        for y, row in enumerate(rows):
            self.assertEqual(row, list(reversed(row)),
                             "row %d is not horizontally symmetric" % y)
        self.assertEqual(rows, list(reversed(rows)),
                         "colour badge is not vertically symmetric")
        inner = [pixel for row in rows[8:36] for pixel in row[8:36]]
        self.assertIn(blue, inner,
                      "colour badge must have a solid blue centre")
        self.assertIn(white, inner,
                      "blue centre must contain the white gem glyph")

        width, height, small = read_ppm(
            ICON_DIR / "icon_sm_8bpp_d144.ppm")
        self.assertEqual((width, height), (30, 18))
        for y, row in enumerate(small):
            self.assertEqual(row, list(reversed(row)),
                             "small colour row %d is not symmetric" % y)
        self.assertEqual(small, list(reversed(small)),
                         "small colour badge is not vertically symmetric")
        flat = [pixel for row in small for pixel in row]
        self.assertIn(blue, flat)
        self.assertIn(white, flat)
        self.assertNotEqual(flat[0], blue, "background must be visible")

    def test_hi_res_color_icons_place_the_gem_glyph_inside_the_badge(self):
        white = (255, 255, 255)
        blue = (0, 0, 204)
        _, _, large = read_ppm(ICON_DIR / "icon_lg_8bpp_d144.ppm")
        self.assertEqual(
            large[9][19:25],
            [blue, blue, white, white, blue, blue],
            "colour large badge must carry the white gem tip on blue")
        self.assertEqual(
            large[11][17:27],
            [blue, blue] + [white] * 6 + [blue, blue],
            "colour large gem must widen below its centered tip")

        _, _, small = read_ppm(ICON_DIR / "icon_sm_8bpp_d144.ppm")
        self.assertEqual(
            small[4][12:18],
            [blue, blue, white, white, blue, blue],
            "colour small badge must carry the white gem tip on blue")
        self.assertEqual(
            small[6][8:22],
            [blue, blue] + [white] * 10 + [blue, blue],
            "colour small gem must widen below its centered tip")
        self.assertEqual(
            small[8][4:26],
            [blue, blue] + [white] * 6 + [blue] * 6 + [white] * 6
            + [blue, blue],
            "colour small gem must keep its symmetric chevron facets")

    def test_icons_are_not_blank(self):
        for stem in ("icon_lg_1bpp", "icon_sm_1bpp"):
            _, _, rows = read_pbm(ICON_DIR / (stem + ".pbm"))
            black = sum(1 for row in rows for pixel in row if pixel)
            self.assertGreater(black, 0, "%s icon is blank" % stem)
            self.assertLess(black, sum(len(row) for row in rows),
                            "%s icon has no background" % stem)


def top_level_functions(text):
    """Yield (header, body) for every top-level C function in text."""
    index = 0
    while True:
        start = text.find("\n{\n", index)
        if start < 0:
            return
        end = text.find("\n}\n", start)
        if end < 0:
            return
        header_start = text.rfind("\n", 0, start)
        yield text[header_start + 1 : start + 1], text[start : end + 3]
        index = end + 3


class ResourceHandleContractTests(unittest.TestCase):
    def test_dm_get_resource_handles_are_released_not_freed(self):
        checked = 0
        for source in sorted((ROOT / "src").glob("*.c")):
            text = strip_comments(source.read_text(encoding="utf-8"))
            for header, body in top_level_functions(text):
                if "DmGetResource(" not in body:
                    continue
                checked += 1
                where = "%s: %s" % (source.name, header.strip().splitlines()[0])
                self.assertIn("DmReleaseResource(", body,
                              "%s acquires a resource handle but never calls "
                              "DmReleaseResource" % where)
                self.assertNotIn("MemHandleFree(", body,
                                 "%s frees a DmGetResource handle with "
                                 "MemHandleFree instead of DmReleaseResource "
                                 "(API Reference: DmGetResource)" % where)
        self.assertGreater(checked, 0,
                           "expected at least one DmGetResource user")


if __name__ == "__main__":
    unittest.main()