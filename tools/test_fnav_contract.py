"""Contract tests for explicit PilRC fnav navigation resources."""

import re
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
NAV_IDS_H = ROOT / "src" / "nav_ids.h"
RCP = ROOT / "src" / "app.rcp"

EXPECTED_IDS = {
    "MainForm": 1100,
    "MainNoteList": 1101,
    "MainCategoryTrigger": 1102,
    "MainNewButton": 1103,
    "NoteForm": 1104,
    "NoteCategoryTrigger": 1105,
    "NoteTitleField": 1106,
    "NoteBodyField": 1107,
    "NoteDoneCommand": 1108,
    "NoteLinkButton": 1109,
    "NoteBackButton": 1110,
    "LinkForm": 1111,
    "LinkList": 1112,
    "LinkOpenButton": 1113,
    "LinkCancelButton": 1114,
    "InsertLinkForm": 1115,
    "InsertLinkList": 1116,
    "InsertLinkSelectButton": 1117,
    "InsertLinkCancelButton": 1118,
    "kFrmNavHeaderFlagsObjectFocusStartState": 0x00000001,
    "kFrmNavHeaderFlagsAppFocusStartState": 0x00000002,
}

EXPECTED_FORMS = {
    "MainForm": {
        "initial_state": "kFrmNavHeaderFlagsAppFocusStartState",
        "initial_object": "MainNoteList",
        "order": [
            "MainCategoryTrigger",
            "MainNoteList",
            "MainNewButton",
        ],
    },
    "NoteForm": {
        "initial_state": "kFrmNavHeaderFlagsAppFocusStartState",
        "initial_object": "NoteBodyField",
        "order": [
            "NoteCategoryTrigger",
            "NoteTitleField",
            "NoteBodyField",
            "NoteDoneCommand",
            "NoteLinkButton",
            "NoteBackButton",
        ],
    },
    "LinkForm": {
        "initial_state": "kFrmNavHeaderFlagsObjectFocusStartState",
        "initial_object": "LinkList",
        "order": [
            "LinkList",
            "LinkOpenButton",
            "LinkCancelButton",
        ],
    },
    "InsertLinkForm": {
        "initial_state": "kFrmNavHeaderFlagsObjectFocusStartState",
        "initial_object": "InsertLinkList",
        "order": [
            "InsertLinkList",
            "InsertLinkSelectButton",
            "InsertLinkCancelButton",
        ],
    },
}

DEFINE_RE = re.compile(r"^\s*#\s*define\s+(\w+)\s+(.+?)\s*$")
FORM_RE = re.compile(r"^\s*FORM\s+ID\s+(\w+)\b")
NAVIGATION_RE = re.compile(r"^\s*NAVIGATION\s+ID\s+(\w+)\s*$")


def strip_comments(text):
    return re.sub(r"/\*.*?\*/", "", text, flags=re.S)


def parse_nav_ids(path):
    values = {}
    for line in strip_comments(path.read_text(encoding="utf-8")).splitlines():
        match = DEFINE_RE.match(line)
        if not match:
            continue
        name, value = match.groups()
        if name == "PS_NAV_IDS_H":
            continue
        values[name] = value.strip()
    return values


def resolve(value, defines):
    token = value.strip()
    if token in defines:
        token = defines[token]
    try:
        return int(token, 0)
    except ValueError:
        raise AssertionError("unresolved resource symbol %r" % value)


def parse_forms(rcp_text):
    forms = {}
    for line in rcp_text.splitlines():
        match = FORM_RE.match(line)
        if match:
            forms[match.group(1)] = match.group(1)
    return forms


def parse_navigation(rcp_text):
    resources = {}
    lines = rcp_text.splitlines()
    index = 0
    while index < len(lines):
        match = NAVIGATION_RE.match(lines[index])
        index += 1
        if not match:
            continue
        name = match.group(1)
        resource = {
            "initial_state": None,
            "initial_object": None,
            "rows": [],
        }
        while index < len(lines):
            line = lines[index].strip()
            index += 1
            if line == "END":
                break
            if not line or line == "NAVIGATIONMAP":
                continue
            parts = line.split()
            if parts[0] == "INITIALSTATE":
                resource["initial_state"] = parts[1]
            elif parts[0] == "INITIALOBJECTID":
                resource["initial_object"] = parts[1]
            elif parts[0] == "ROW":
                resource["rows"].append(parts[1:])
            else:
                raise AssertionError("unexpected NAVIGATION line: %s" % line)
        resources.setdefault(name, []).append(resource)
    return resources


class FnavContractTests(unittest.TestCase):
    def setUp(self):
        self.raw_defines = parse_nav_ids(NAV_IDS_H)
        self.defines = {}
        for name, value in self.raw_defines.items():
            self.defines[name] = str(resolve(value, self.raw_defines))
        self.rcp_text = strip_comments(RCP.read_text(encoding="utf-8"))
        self.navigation = parse_navigation(self.rcp_text)
        self.forms = parse_forms(self.rcp_text)

    def test_nav_ids_defines_expected_values(self):
        self.assertEqual(
            {name: resolve(value, self.raw_defines)
             for name, value in self.raw_defines.items()},
            EXPECTED_IDS,
        )

    def test_each_form_has_one_navigation_resource_matching_form_id(self):
        self.assertEqual(set(self.navigation), set(EXPECTED_FORMS))
        for form_name in EXPECTED_FORMS:
            resources = self.navigation.get(form_name, [])
            self.assertEqual(len(resources), 1,
                             "%s must have exactly one NAVIGATION resource"
                             % form_name)
            self.assertIn(form_name, self.forms,
                          "%s must have a FORM resource" % form_name)
            form_id = resolve(self.forms[form_name], self.raw_defines)
            nav_id = resolve(form_name, self.raw_defines)
            self.assertEqual(nav_id, form_id)

    def test_navigation_initial_state_initial_object_and_order(self):
        for form_name, expected in EXPECTED_FORMS.items():
            resource = self.navigation[form_name][0]
            self.assertEqual(resource["initial_state"], expected["initial_state"])
            self.assertEqual(resource["initial_object"], expected["initial_object"])
            flattened = [item for row in resource["rows"] for item in row]
            self.assertEqual(flattened, expected["order"])

    def test_nav_ids_are_unique_and_disjoint_from_form_ids(self):
        nav_values = [
            resolve(value, self.raw_defines)
            for name, value in self.raw_defines.items()
            if not name.startswith("kFrmNav")
        ]
        self.assertEqual(len(nav_values), len(set(nav_values)))

        form_ids = {
            resolve(value, self.raw_defines)
            for value in self.forms.values()
        }
        for resource in self.navigation.values():
            for block in resource:
                names = [block["initial_object"]]
                names.extend(item for row in block["rows"] for item in row)
                for name in names:
                    self.assertIn(name, self.raw_defines)
                    object_id = resolve(name, self.raw_defines)
                    self.assertNotIn(object_id, form_ids)


if __name__ == "__main__":
    unittest.main()
