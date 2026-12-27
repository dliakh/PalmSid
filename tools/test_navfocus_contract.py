"""Contract tests for runtime-gated 5-way object focus handoff."""

import re
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
SRC = ROOT / "src"
NAVFOCUS = SRC / "navfocus.c"
NAVFOCUS_H = SRC / "navfocus.h"
MAINFORM = SRC / "mainform.c"
NOTEFORM = SRC / "noteform.c"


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


def all_function_bodies(path):
    text = strip_comments(path.read_text(encoding="utf-8"))
    pattern = (
        r"(?:^|\n)\s*(?:static\s+)?[A-Za-z_][A-Za-z0-9_ \t*]*\b"
        r"([A-Za-z_][A-Za-z0-9_]*)\s*\([^;{]*\)\s*\{"
    )
    bodies = {}
    for match in re.finditer(pattern, text):
        start = match.end() - 1
        depth = 0
        for index in range(start, len(text)):
            if text[index] == "{":
                depth += 1
            elif text[index] == "}":
                depth -= 1
                if depth == 0:
                    bodies.setdefault(match.group(1), []).append(
                        text[start : index + 1]
                    )
                    break
    return bodies


class NavFocusContractTests(unittest.TestCase):
    def test_navfocus_header_declares_supported_and_take_focus(self):
        text = NAVFOCUS_H.read_text(encoding="utf-8")
        self.assertRegex(text, r"\bBoolean\s+PSNavFocusSupported\s*\(\s*void\s*\)\s*;")
        self.assertRegex(
            text,
            r"\bBoolean\s+PSNavFocusObject\s*\(\s*FormType\s*\*\s*formP\s*,"
            r"\s*UInt16\s+objectID\s*\)\s*;",
        )

    def test_navfocus_uses_selector_traps_and_feature_gating(self):
        text = strip_comments(NAVFOCUS.read_text(encoding="utf-8"))
        for token in ("0xA46F", "0xA", "0xA349", "0xB7",
                      "'fway'", "'hsEx'", "14", "32", "FtrGet("):
            self.assertIn(token, text)
        detect = function_body(NAVFOCUS, "PSNavDetectApi")
        self.assertGreaterEqual(detect.count("FtrGet("), 3)
        self.assertIn("errNone", detect)
        self.assertIn("version >= 2", detect)
        self.assertIn("version == 1", detect)

    def test_take_focus_calls_trap_only_when_supported(self):
        body = function_body(NAVFOCUS, "PSNavFocusObject")
        self.assertIn("formP == NULL", body)
        self.assertIn("objectID == 0", body)
        detect = body.find("PSNavDetectApi()")
        hs = body.find("PSNavHsObjectTakeFocusRaw(")
        frm = body.find("PSNavFrmObjectTakeFocusRaw(")
        event = body.find("PSNavSendFocusTakeEvent(")
        self.assertGreaterEqual(detect, 0)
        self.assertGreater(hs, detect)
        self.assertGreater(frm, detect)
        self.assertGreater(event, detect)

    def test_old_navigator_uses_synthetic_focus_take_event(self):
        text = strip_comments(NAVFOCUS.read_text(encoding="utf-8"))
        self.assertRegex(
            text,
            r"PS_NAV_FTR_OLD_CREATOR[\s\S]*?return\s+PS_NAV_API_EVENT\s*;",
        )
        helper = function_body(NAVFOCUS, "PSNavSendFocusTakeEvent")
        for token in ("frmObjectFocusTakeEvent", "FrmGetFormId",
                      "FrmDispatchEvent", "objectID", "FrmGetFocus",
                      "FrmSetFocus", "noFocus"):
            self.assertIn(token, helper)
        self.assertLess(helper.find("FrmSetFocus"),
                        helper.find("FrmDispatchEvent"))

    def test_release_focus_header_declares_helper(self):
        text = NAVFOCUS_H.read_text(encoding="utf-8")
        self.assertRegex(
            text,
            r"\bBoolean\s+PSNavReleaseFocus\s*\(\s*FormType\s*\*\s*formP\s*,"
            r"\s*UInt16\s+objectID\s*\)\s*;",
        )

    def test_release_focus_uses_selector_traps_and_is_best_effort(self):
        text = strip_comments(NAVFOCUS.read_text(encoding="utf-8"))
        for selector, value in (
            ("PS_NAV_SEL_FRM_GET_NAV_STATE", "0x5"),
            ("PS_NAV_SEL_FRM_SET_NAV_STATE", "0x6"),
            ("PS_NAV_SEL_FRM_REMOVE_FOCUS_RING", "0x8"),
        ):
            self.assertRegex(
                text,
                r"#\s*define\s+" + selector + r"\s+" + value + r"\b",
            )
        for raw_name, selector in (
            ("PSNavFrmGetNavStateRaw", "PS_NAV_SEL_FRM_GET_NAV_STATE"),
            ("PSNavFrmSetNavStateRaw", "PS_NAV_SEL_FRM_SET_NAV_STATE"),
            ("PSNavFrmRemoveFocusRingRaw", "PS_NAV_SEL_FRM_REMOVE_FOCUS_RING"),
        ):
            self.assertRegex(
                text,
                raw_name + r"[\s\S]{0,200}?PS_NAV_TRAP\(\s*"
                + selector + r"\s*,\s*PS_NAV_TRAP_FRM_VECTOR\s*\)",
            )
        for token in (
            "PS_NAV_STATE_OBJECT_FOCUS",
            "0x00000002UL",
            "frmObjectFocusLostEvent",
            "errNone",
            "PS_NAV_API_FRM",
        ):
            self.assertIn(token, text)

        body = function_body(NAVFOCUS, "PSNavReleaseFocus")
        self.assertIn("formP == NULL", body)
        self.assertIn("objectID == 0", body)
        self.assertIn("PS_NAV_API_NONE", body)
        frm = body.find("if (api == PS_NAV_API_FRM)")
        get = body.find("PSNavFrmGetNavStateRaw(")
        remove = body.find("PSNavFrmRemoveFocusRingRaw(")
        state_clear = body.find("PS_NAV_STATE_OBJECT_FOCUS")
        err = body.find("== errNone")
        set_call = body.find("PSNavFrmSetNavStateRaw(")
        send = body.find("PSNavSendFocusLostEvent(")
        ret_true = body.rfind("return true")
        self.assertGreaterEqual(frm, 0)
        self.assertGreater(get, frm)
        self.assertGreater(remove, get)
        self.assertLess(
            remove,
            state_clear,
            "remove the focus ring while object-focus mode is still active",
        )
        self.assertLess(
            remove,
            set_call,
            "FrmNavRemoveFocusRing requires object-focus mode to be on",
        )
        self.assertLess(state_clear, set_call)
        self.assertLess(err, set_call)
        self.assertGreater(send, set_call)
        self.assertGreater(ret_true, send)

    def test_release_focus_never_uses_frm_traps_outside_frm_backend(self):
        body = function_body(NAVFOCUS, "PSNavReleaseFocus")
        frm = body.find("if (api == PS_NAV_API_FRM)")
        send = body.find("PSNavSendFocusLostEvent(")
        self.assertGreaterEqual(frm, 0)
        self.assertGreater(send, frm)
        for raw_call in (
            "PSNavFrmGetNavStateRaw(",
            "PSNavFrmSetNavStateRaw(",
            "PSNavFrmRemoveFocusRingRaw(",
        ):
            positions = [
                match.start()
                for match in re.finditer(re.escape(raw_call), body)
            ]
            self.assertTrue(positions, raw_call)
            for position in positions:
                self.assertGreater(position, frm, raw_call)
                self.assertLess(position, send, raw_call)
        for name, bodies in all_function_bodies(NAVFOCUS).items():
            if name == "PSNavReleaseFocus":
                continue
            for other_body in bodies:
                for raw_call in (
                    "PSNavFrmGetNavStateRaw(",
                    "PSNavFrmSetNavStateRaw(",
                    "PSNavFrmRemoveFocusRingRaw(",
                ):
                    self.assertNotIn(raw_call, other_body, name)

    def test_synthetic_focus_lost_event_mirrors_take_event(self):
        helper = function_body(NAVFOCUS, "PSNavSendFocusLostEvent")
        for token in (
            "frmObjectFocusLostEvent",
            "FrmGetFormId",
            "FrmDispatchEvent",
            "objectID",
            "FrmGetFocus",
            "FrmSetFocus",
            "noFocus",
        ):
            self.assertIn(token, helper)
        self.assertLess(
            helper.find("FrmSetFocus"),
            helper.find("FrmDispatchEvent"),
        )

    def test_forms_hand_off_object_focus_on_center_in_app_focus(self):
        for path, object_id in (
            (MAINFORM, "MainNoteList"),
            (NOTEFORM, "NoteBodyField"),
        ):
            text = strip_comments(path.read_text(encoding="utf-8"))
            self.assertRegex(text, r'#\s*include\s*["<]navfocus\.h[">]')
            body = function_body(
                path,
                "PSMainFormHandleEvent" if path == MAINFORM else "PSNoteFormHandleEvent",
            )
            self.assertRegex(
                body,
                r"!\s*sObjectFocus[^;]*PS_NAV_KEY_CENTER|"
                r"PS_NAV_KEY_CENTER[^;]*!\s*sObjectFocus",
            )
            self.assertIn("PSNavFocusObject(", body)
            self.assertIn(object_id, body)


if __name__ == "__main__":
    unittest.main()
