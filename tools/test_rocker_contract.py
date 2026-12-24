"""Contract tests for 5-way rocker fallback constants and MainForm handling."""

import re
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
SRC = ROOT / "src"
NAVKEYS = SRC / "navkeys.h"
MAINFORM = SRC / "mainform.c"

ROCKER_CONSTANTS = {
    "vchrRockerUp": "0x0132",
    "vchrRockerDown": "0x0133",
    "vchrRockerLeft": "0x0134",
    "vchrRockerRight": "0x0135",
    "vchrRockerCenter": "0x0136",
}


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


def if_conditions(body):
    conditions = []
    for match in re.finditer(r"\bif\s*\(", body):
        start = match.end()
        depth = 1
        index = start
        while index < len(body) and depth > 0:
            if body[index] == "(":
                depth += 1
            elif body[index] == ")":
                depth -= 1
            index += 1
        if depth == 0:
            conditions.append(body[start : index - 1])
    return conditions


def source_files():
    files = list(SRC.glob("*.c")) + list(SRC.glob("*.h"))
    return sorted(files)


class RockerConstantContractTests(unittest.TestCase):
    def test_rocker_fallback_constants_are_guarded_ndefines(self):
        self.assertTrue(NAVKEYS.is_file(), "src/navkeys.h must exist")
        lines = strip_comments(
            NAVKEYS.read_text(encoding="utf-8")).splitlines()
        defined = {}
        pending = None
        for line in lines:
            stripped = line.strip()
            ndef = re.match(r"^#\s*ifndef\s+(\w+)\s*$", stripped)
            if ndef:
                pending = ndef.group(1)
                continue
            define = re.match(r"^#\s*define\s+(\w+)\s+(.+?)\s*$", stripped)
            if define:
                name, value = define.groups()
                if name in ROCKER_CONSTANTS:
                    self.assertEqual(pending, name,
                                     "%s must be defined under matching "
                                     "#ifndef" % name)
                    defined[name] = value
                pending = None
                continue
            if stripped.startswith("#") and not stripped.startswith("#endif"):
                pending = None
        self.assertEqual(defined, ROCKER_CONSTANTS)

    def test_src_never_uses_legacy_hardware_button_tokens(self):
        pattern = re.compile(r"\bvchrHard[1-4]\b")
        for path in source_files():
            text = strip_comments(path.read_text(encoding="utf-8"))
            match = pattern.search(text)
            self.assertIsNone(match,
                              "%s uses forbidden token %s"
                              % (path.name, match.group(0) if match else ""))

    def test_src_never_uses_high_level_nav_or_raw_traps(self):
        pattern = re.compile(r"\b(?:HsNav|FrmNav|SysTrapTable)\b")
        for path in source_files():
            text = strip_comments(path.read_text(encoding="utf-8"))
            match = pattern.search(text)
            self.assertIsNone(match,
                              "%s uses forbidden token %s"
                              % (path.name, match.group(0) if match else ""))


class MainFormRockerContractTests(unittest.TestCase):
    def test_mainform_includes_navkeys(self):
        text = strip_comments(MAINFORM.read_text(encoding="utf-8"))
        self.assertRegex(text,
                         r'#\s*include\s*["<]navkeys\.h[">]')

    def test_handler_observes_object_focus_events(self):
        body = function_body(MAINFORM, "PSMainFormHandleEvent")
        self.assertIn("frmObjectFocusTakeEvent", body)
        self.assertIn("frmObjectFocusLostEvent", body)

    def test_center_is_only_consumed_in_object_focus(self):
        body = function_body(MAINFORM, "PSMainFormHandleEvent")
        conditions = if_conditions(body)
        center_conditions = [c for c in conditions if "vchrRockerCenter" in c]
        self.assertTrue(center_conditions,
                        "handler must check vchrRockerCenter")
        for condition in center_conditions:
            self.assertIn("sObjectFocus", condition,
                          "vchrRockerCenter must be gated on object focus")
        updown_conditions = [
            c for c in conditions
            if "vchrRockerUp" in c or "vchrRockerDown" in c
        ]
        self.assertTrue(
            any("sFocusedObject" in c and "MainNoteList" in c
                for c in updown_conditions),
            "rocker Up/Down list stepping must require MainNoteList focus")

    def test_activate_list_row_synthesizes_list_select_event(self):
        body = function_body(MAINFORM, "PSActivateMainListRow")
        self.assertIn("lstSelectEvent", body)


if __name__ == "__main__":
    unittest.main()
