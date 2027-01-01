import ast
import re
import sys
from pathlib import Path

SCREEN_W = 160
SCREEN_H = 160
TITLE_BAND_H = 16
BOTTOM_BAR_Y = 145
BOTTOM_MARGIN = 1

ALLOWED_OVERLAPS = {
    frozenset(("NoteBodyField", "NoteBodyScrollBar")),
}

# Dialog forms are exempt from the full-screen rule; each must match its
# guideline geometry exactly (About dialog: UI Guidelines Table 3.6).
DIALOG_FORM_RECTS = {"AboutForm": (2, 2, 156, 156)}

FORM_ATTRS = {"MODAL", "SAVEBEHIND"}
DIALOG_BORDER = 2

FORM_RE = re.compile(r"^FORM\s+ID\s+(\w+)\s+AT\s+\(([^)]*)\)(.*)$")
BITMAP_ID_RE = re.compile(r'^BITMAP\s+ID\s+(\w+)\s+"([^"]+)"\s*$')
STRING_ID_RE = re.compile(r'^STRING\s+ID\s+(\w+)\b')
HELPID_RE = re.compile(r'^HELPID\s+(\w+)\s*$')
FORMBITMAP_RE = re.compile(
    r"^FORMBITMAP\s+AT\s+\(([^)]*)\)\s+BITMAP\s+(\w+)\s*$")
OBJECT_RES = (
    ("BUTTON", re.compile(r'^BUTTON\s+"(?:[^"\\]|\\.)*"\s+ID\s+(\w+)\s+AT\s+\(([^)]*)\)')),
    ("POPUPTRIGGER", re.compile(r'^POPUPTRIGGER\s+"(?:[^"\\]|\\.)*"\s+ID\s+(\w+)\s+AT\s+\(([^)]*)\)')),
    ("SELECTORTRIGGER", re.compile(r'^SELECTORTRIGGER\s+"(?:[^"\\]|\\.)*"\s+ID\s+(\w+)\s+AT\s+\(([^)]*)\)')),
    ("LIST", re.compile(r"^LIST\s+ID\s+(\w+)\s+AT\s+\(([^)]*)\)")),
    ("SCROLLBAR", re.compile(r"^SCROLLBAR\s+ID\s+(\w+)\s+AT\s+\(([^)]*)\)")),
    ("FIELD", re.compile(r"^FIELD\s+ID\s+(\w+)\s+AT\s+\(([^)]*)\)")),
    ("GRAFFITI", re.compile(r"^GRAFFITISTATEINDICATOR\s+AT\s+\(([^)]*)\)")),
)
POPUPLIST_RE = re.compile(r"^POPUPLIST\s+ID\s+(\w+)\s+(\w+)\s*$")
MENUITEM_RE = re.compile(r'^MENUITEM\s+"(?:[^"\\]|\\.)*"\s+ID\s+(\w+)\s+"(.)"\s*$')
FORM_TITLE_RE = re.compile(r'^TITLE\s+"(?:[^"\\]|\\.)*"\s*$')
FORM_MENUID_RE = re.compile(r"^MENUID\s+\w+\s*$")


CONSTANT_NAMES = ("PS_TITLE_MAX", "PS_BODY_MAX", "PS_VISIBLE_ITEMS", "PS_SEPARATOR_X1", "PS_SEPARATOR_X2", "PS_SEPARATOR_Y")
DEFINE_RE = re.compile(r"^[ \t]*#[ \t]*define[ \t]+([A-Za-z_]\w*)[ \t]+(.+?)[ \t]*$", re.MULTILINE)
BINARY_OPS = {
    ast.Add: lambda left, right: left + right,
    ast.Sub: lambda left, right: left - right,
    ast.Mult: lambda left, right: left * right,
    ast.Div: lambda left, right: left // right,
    ast.FloorDiv: lambda left, right: left // right,
    ast.Mod: lambda left, right: left % right,
    ast.LShift: lambda left, right: left << right,
    ast.RShift: lambda left, right: left >> right,
    ast.BitOr: lambda left, right: left | right,
    ast.BitAnd: lambda left, right: left & right,
    ast.BitXor: lambda left, right: left ^ right,
}
UNARY_OPS = {
    ast.UAdd: lambda value: value,
    ast.USub: lambda value: -value,
    ast.Invert: lambda value: ~value,
}


def _strip_line_continuations(text):
    return text.replace("\\\r\n", " ").replace("\\\n", " ")


def _strip_c_comments(text):
    result = []
    index = 0
    length = len(text)
    while index < length:
        char = text[index]
        next_char = text[index + 1] if index + 1 < length else ""
        if char == "/" and next_char == "*":
            index += 2
            while index < length:
                if text[index] == "*" and index + 1 < length and text[index + 1] == "/":
                    index += 2
                    break
                if text[index] == "\n":
                    result.append("\n")
                index += 1
            result.append(" ")
            continue
        if char == "/" and next_char == "/":
            while index < length and text[index] != "\n":
                index += 1
            continue
        if char in ('"', "'"):
            quote = char
            result.append(char)
            index += 1
            while index < length:
                result.append(text[index])
                if text[index] == "\\" and index + 1 < length:
                    result.append(text[index + 1])
                    index += 2
                    continue
                if text[index] == quote:
                    index += 1
                    break
                index += 1
            continue
        result.append(char)
        index += 1
    return "".join(result)


def _parse_integer_expression(expression, name):
    expression = re.sub(r"\b0([0-7]+)\b", r"0o\1", expression)
    expression = re.sub(r"(?<=\d)[uUlL]+\b", "", expression)
    try:
        tree = ast.parse(expression.strip(), mode="eval")
    except SyntaxError:
        raise SystemExit("non-integer constant " + name + " in src headers")

    def evaluate(node):
        if isinstance(node, ast.Expression):
            return evaluate(node.body)
        if hasattr(ast, "Constant") and isinstance(node, ast.Constant) and isinstance(node.value, int) and not isinstance(node.value, bool):
            return node.value
        if hasattr(ast, "Num") and isinstance(node, ast.Num) and isinstance(node.n, int) and not isinstance(node.n, bool):
            return node.n
        if isinstance(node, ast.UnaryOp) and type(node.op) in UNARY_OPS:
            return UNARY_OPS[type(node.op)](evaluate(node.operand))
        if isinstance(node, ast.BinOp) and type(node.op) in BINARY_OPS:
            return BINARY_OPS[type(node.op)](evaluate(node.left), evaluate(node.right))
        raise SystemExit("non-integer constant " + name + " in src headers")

    return evaluate(tree)


def parse_constants(header_text):
    cleaned = _strip_c_comments(_strip_line_continuations(header_text))
    values = {}
    for match in DEFINE_RE.finditer(cleaned):
        name = match.group(1)
        if name not in CONSTANT_NAMES:
            continue
        value = _parse_integer_expression(match.group(2), name)
        if name in values and values[name] != value:
            raise SystemExit("conflicting definition for " + name + " in src headers")
        values[name] = value
    for name in CONSTANT_NAMES:
        if name not in values:
            raise SystemExit("missing constant " + name + " in src headers")
    return values


def parse_bitmaps(rcp_text):
    bitmaps = {}
    for raw_line in rcp_text.splitlines():
        line = raw_line.strip()
        match = BITMAP_ID_RE.match(line)
        if not match:
            continue
        name, relative = match.groups()
        if name in bitmaps:
            raise SystemExit("duplicate BITMAP ID " + name)
        bitmaps[name] = relative
    return bitmaps


def read_bitmap_size(path):
    try:
        text = Path(path).read_text(encoding="ascii")
    except (OSError, UnicodeDecodeError) as error:
        raise SystemExit("cannot read bitmap " + str(path) + ": " + str(error))
    tokens = []
    for raw_line in text.splitlines():
        tokens.extend(raw_line.split("#", 1)[0].split())
    if len(tokens) < 3 or tokens[0] != "P1":
        raise SystemExit("unsupported bitmap format in " + str(path))
    try:
        width, height = int(tokens[1]), int(tokens[2])
    except ValueError:
        raise SystemExit("bad bitmap dimensions in " + str(path))
    bits = tokens[3:]
    if width <= 0 or height <= 0:
        raise SystemExit("bad bitmap dimensions in " + str(path))
    if len(bits) != width * height:
        raise SystemExit("bitmap pixel count mismatch in " + str(path))
    if any(bit not in ("0", "1") for bit in bits):
        raise SystemExit("bad bitmap data in " + str(path))
    return width, height


def parse_string_ids(rcp_text):
    strings = set()
    depth = 0
    for raw_line in rcp_text.splitlines():
        line = raw_line.strip()
        if line == "BEGIN":
            depth += 1
            continue
        if line == "END":
            if depth > 0:
                depth -= 1
            continue
        if depth != 0:
            continue
        match = STRING_ID_RE.match(line)
        if not match:
            continue
        name = match.group(1)
        if name in strings:
            raise SystemExit("duplicate STRING ID " + name)
        strings.add(name)
    return strings


def parse_forms(rcp_text, bitmap_sizes=None, string_ids=None):
    if bitmap_sizes is None:
        bitmap_sizes = {}
    forms = {}
    current = None
    in_body = False
    for raw_line in rcp_text.splitlines():
        line = raw_line.strip()
        form_match = FORM_RE.match(line)
        if form_match:
            name = form_match.group(1)
            values = [int(part) for part in form_match.group(2).split()]
            if len(values) != 4:
                raise SystemExit("bad FORM geometry for " + name)
            attrs = set(form_match.group(3).split())
            unknown = attrs - FORM_ATTRS
            if unknown:
                raise SystemExit(
                    "unknown form attribute in " + name + ": " + ", ".join(sorted(unknown)))
            current = name
            in_body = False
            forms[name] = {"rect": tuple(values), "objects": [], "maxchars": {},
                           "visible": {}, "nonusable": set(), "poplists": [],
                           "rightanchored": set(), "attributes": attrs,
                           "help_id": None}
            continue
        if line == "END":
            current = None
            in_body = False
            continue
        if line.startswith("HELPID"):
            helpid_match = HELPID_RE.match(line)
            if not helpid_match:
                raise SystemExit("malformed HELPID line: " + line)
            if current is None:
                raise SystemExit("HELPID outside form: " + line)
            if in_body:
                raise SystemExit(
                    "HELPID after BEGIN in " + current + ": " + line)
            if forms[current]["help_id"] is not None:
                raise SystemExit("duplicate HELPID in " + current + ": " + line)
            help_id = helpid_match.group(1)
            if string_ids is not None and help_id not in string_ids:
                raise SystemExit(
                    "unknown HELPID string in " + current + ": " + help_id)
            forms[current]["help_id"] = help_id
            continue
        if current is None:
            continue
        if line in FORM_ATTRS:
            if in_body:
                raise SystemExit(
                    "form attribute after BEGIN in " + current + ": " + line)
            forms[current]["attributes"].add(line)
            continue
        if line == "" or line == "BEGIN" or FORM_MENUID_RE.match(line) \
                or FORM_TITLE_RE.match(line):
            if line == "BEGIN":
                in_body = True
            continue
        poplist_match = POPUPLIST_RE.match(line)
        if poplist_match:
            forms[current]["poplists"].append(poplist_match.groups())
            continue
        bitmap_match = FORMBITMAP_RE.match(line)
        if bitmap_match:
            parts = [int(part) for part in bitmap_match.group(1).split()]
            if len(parts) != 2:
                raise SystemExit(
                    "bad FORMBITMAP geometry in " + current + ": " + line)
            bitmap_id = bitmap_match.group(2)
            if bitmap_id not in bitmap_sizes:
                raise SystemExit(
                    "unknown FORMBITMAP id " + bitmap_id + " in " + current)
            width, height = bitmap_sizes[bitmap_id]
            forms[current]["objects"].append({
                "name": bitmap_id, "kind": "FORMBITMAP",
                "rect": (parts[0], parts[1], width, height)})
            continue
        recognized = False
        for kind, regex in OBJECT_RES:
            match = regex.match(line)
            if not match:
                continue
            recognized = True
            if kind == "GRAFFITI":
                x, y = (int(part) for part in match.group(1).split())
                name = "GraffitiIndicator@" + current
                rect = (x, y, 11, 11)
            else:
                name = match.group(1)
                rect = tuple(int(part) for part in match.group(2).split())
                if kind in ("POPUPTRIGGER", "SELECTORTRIGGER") and re.search(r"\bRIGHTANCHOR\b", line):
                    forms[current]["rightanchored"].add(name)
            if kind == "FIELD":
                max_match = re.search(r"\bMAXCHARS\s+(\d+)", line)
                if max_match:
                    forms[current]["maxchars"][name] = int(max_match.group(1))
            if kind == "LIST":
                visible_match = re.search(r"\bVISIBLEITEMS\s+(\d+)", line)
                if visible_match:
                    forms[current]["visible"][name] = int(visible_match.group(1))
                if re.search(r"\bNONUSABLE\b", line):
                    forms[current]["nonusable"].add(name)
            forms[current]["objects"].append({"name": name, "kind": kind, "rect": rect})
            break
        if not recognized:
            raise SystemExit(
                "unrecognized line in form " + current + ": " + line)
    return forms


def parse_menus(rcp_text):
    menus = {}
    current = None
    for raw_line in rcp_text.splitlines():
        line = raw_line.strip()
        if line.startswith("PULLDOWN "):
            current = line[len("PULLDOWN "):].strip().strip('"')
            menus[current] = []
            continue
        if line == "END":
            current = None
            continue
        if current is None:
            continue
        match = MENUITEM_RE.match(line)
        if match:
            menus[current].append(match.groups())
    return menus


def check_menus(menus):
    note_items = menus.get("Note", [])
    require(("MenuNewLinkPlaceholder", "P") in note_items,
            "Note menu must have MenuNewLinkPlaceholder with shortcut P")
    shortcuts = [shortcut.casefold() for items in menus.values()
                 for _, shortcut in items]
    require(len(shortcuts) == len(set(shortcuts)),
            "menu command shortcuts must be unique, ignoring case")


def overlaps(first, second):
    x1, y1, w1, h1 = first
    x2, y2, w2, h2 = second
    return x1 < x2 + w2 and x2 < x1 + w1 and y1 < y2 + h2 and y2 < y1 + h1


def paired_popup_overlap(form, first, second):
    if first["kind"] == "POPUPTRIGGER" and second["kind"] == "LIST":
        trigger, list_name = first["name"], second["name"]
    elif second["kind"] == "POPUPTRIGGER" and first["kind"] == "LIST":
        trigger, list_name = second["name"], first["name"]
    else:
        return False
    return (trigger, list_name) in form.get("poplists", [])


def find_object(form, name):
    for obj in form["objects"]:
        if obj["name"] == name:
            return obj
    raise SystemExit("missing object " + name + " in " + form["name"])


def require(condition, message):
    if not condition:
        raise SystemExit(message)


def check_form(name, form):
    x, y, width, height = form["rect"]
    expected = DIALOG_FORM_RECTS.get(name, (0, 0, SCREEN_W, SCREEN_H))
    require((x, y, width, height) == expected,
            name + " must be exactly " + ",".join(str(part) for part in expected))
    dialog = name in DIALOG_FORM_RECTS
    modal = "MODAL" in form.get("attributes", set())
    if form.get("help_id") and not modal:
        raise SystemExit(name + " HELPID requires MODAL")
    for obj in form["objects"]:
        ox, oy, ow, oh = obj["rect"]
        require(ox >= 0 and oy >= 0 and ox + ow <= SCREEN_W and oy + oh <= SCREEN_H,
                name + " object " + obj["name"] + " is outside the screen")
        if dialog:
            require(ox >= DIALOG_BORDER and oy >= DIALOG_BORDER
                    and ox + ow <= width - DIALOG_BORDER
                    and oy + oh <= height - DIALOG_BORDER,
                    name + " object " + obj["name"]
                    + " must stay inside the 2px dialog border")
        if modal:
            require(oy >= TITLE_BAND_H,
                    name + " object " + obj["name"]
                    + " must stay below the modal title bar")
        require(oh > 0 and (ow > 0 or obj["name"] in
                ("MainCategoryTrigger", "NoteCategoryTrigger",
                 "InsertLinkCategoryTrigger")),
                name + " object " + obj["name"] + " has an empty rectangle")
        if oy >= BOTTOM_BAR_Y:
            require(oy + oh <= SCREEN_H - BOTTOM_MARGIN,
                    name + " object " + obj["name"] + " must leave a 1px bottom margin")
        for other in form["objects"]:
            if obj is other or frozenset((obj["name"], other["name"])) in ALLOWED_OVERLAPS:
                continue
            if paired_popup_overlap(form, obj, other):
                continue
            require(not overlaps(obj["rect"], other["rect"]),
                    name + " overlap: " + obj["name"] + " with " + other["name"])


def check_main(form, constants):
    trigger = find_object(form, "MainCategoryTrigger")
    require(trigger["kind"] == "POPUPTRIGGER"
            and trigger["rect"] == (160, 0, 0, 12)
            and "MainCategoryTrigger" in form["rightanchored"],
            "MainCategoryTrigger must be a 0-width right-anchored title-bar POPUPTRIGGER")
    category_list = find_object(form, "MainCategoryList")
    require(category_list["rect"][1] < TITLE_BAND_H,
            "MainCategoryList must be in the title band")
    require("MainCategoryList" in form["nonusable"],
            "MainCategoryList must be NONUSABLE")
    require(("MainCategoryTrigger", "MainCategoryList") in form["poplists"],
            "MainCategoryTrigger must use MainCategoryList")
    main_list = find_object(form, "MainNoteList")
    list_height = constants["PS_VISIBLE_ITEMS"] * 11
    require(main_list["rect"] == (0, 16, 150, list_height),
            "MainNoteList must be at 0,16,150," + str(list_height))
    require(form["visible"].get("MainNoteList") == constants["PS_VISIBLE_ITEMS"],
            "MainNoteList VISIBLEITEMS must match PS_VISIBLE_ITEMS")
    for name in ("MainNewButton", "MainCountField"):
        require(find_object(form, name)["rect"][1] >= BOTTOM_BAR_Y,
                name + " must be in the bottom bar")
    list_rect = find_object(form, "MainNoteList")["rect"]
    bar_rect = find_object(form, "MainListScrollBar")["rect"]
    require(bar_rect[1] == list_rect[1] and bar_rect[3] == list_rect[3],
            "MainListScrollBar must match MainNoteList top and height")
    require(bar_rect[0] == list_rect[0] + list_rect[2] + 2,
            "MainListScrollBar must sit 2px to the right of MainNoteList")
    require(bar_rect[2] == 7 and bar_rect[0] + bar_rect[2] <= SCREEN_W,
            "MainListScrollBar must be 7px wide and stay on screen")


def check_note(form, constants):
    title = find_object(form, "NoteTitleField")
    body = find_object(form, "NoteBodyField")
    category_trigger = find_object(form, "NoteCategoryTrigger")
    category_list = find_object(form, "NoteCategoryList")
    require(category_trigger["kind"] == "SELECTORTRIGGER"
            and category_trigger["rect"] == (159, 1, 0, 11)
            and "NoteCategoryTrigger" in form["rightanchored"],
            "NoteCategoryTrigger must be a 0-width right-anchored title-bar SELECTORTRIGGER")
    require(category_list["rect"] == (86, 1, 72, 1),
            "NoteCategoryList must be at 86,1,72,1")
    require("NoteCategoryList" in form["nonusable"],
            "NoteCategoryList must be NONUSABLE")
    require(not any(trigger == "NoteCategoryTrigger"
                    for trigger, _ in form["poplists"]),
            "NoteCategoryTrigger must not use a POPUPLIST")
    graffiti = find_object(form, "GraffitiIndicator@NoteForm")
    require(graffiti["rect"] == (147, 147, 11, 11),
            "NoteForm Graffiti indicator must be at 147,147,11,11")
    require(title["rect"][1] == 16 and title["rect"][3] == 14,
            "NoteTitleField must start at y=16 with height 14")
    require(body["rect"][1] == 32 and body["rect"][3] == 110,
            "NoteBodyField must start at y=32 with height 110")
    require(form["maxchars"].get("NoteTitleField") == constants["PS_TITLE_MAX"],
            "NoteTitleField MAXCHARS must match PS_TITLE_MAX")
    require(form["maxchars"].get("NoteBodyField") == constants["PS_BODY_MAX"],
            "NoteBodyField MAXCHARS must match PS_BODY_MAX")
    require(title["rect"][1] + title["rect"][3] <= constants["PS_SEPARATOR_Y"],
            "NoteTitleField must not cross the separator")
    require(body["rect"][1] > constants["PS_SEPARATOR_Y"],
            "NoteBodyField must start below the separator")
    require(constants["PS_SEPARATOR_X1"] == title["rect"][0]
            and constants["PS_SEPARATOR_X2"] == title["rect"][0] + title["rect"][2],
            "separator must span the note fields")
    expected_buttons = {
        "NoteDoneCommand": (2, 146, 42, 13),
        "NoteLinkButton": (52, 146, 42, 13),
        "NoteBackButton": (102, 146, 42, 13),
    }
    for name, rect in expected_buttons.items():
        require(find_object(form, name)["rect"] == rect,
                name + " must be at " + ",".join(str(part) for part in rect))
    bar_rect = find_object(form, "NoteBodyScrollBar")["rect"]
    require(bar_rect[1] == body["rect"][1] and bar_rect[3] == body["rect"][3],
            "NoteBodyScrollBar must match NoteBodyField vertically")
    require(bar_rect[0] + bar_rect[2] <= SCREEN_W,
            "NoteBodyScrollBar must stay inside the screen")
    require(bar_rect[2] == 7, "NoteBodyScrollBar width must be 7 for PilRC")


def main():
    root = Path(__file__).resolve().parent.parent
    rcp_text = (root / "src" / "app.rcp").read_text()
    header_text = "\n".join(
        path.read_text() for path in sorted((root / "src").glob("*.h")))
    constants = parse_constants(header_text)
    bitmap_sizes = {
        name: read_bitmap_size(root / relative)
        for name, relative in parse_bitmaps(rcp_text).items()
    }
    string_ids = parse_string_ids(rcp_text)
    forms = parse_forms(rcp_text, bitmap_sizes, string_ids)
    menus = parse_menus(rcp_text)
    check_menus(menus)
    for name, form in forms.items():
        form["name"] = name
        check_form(name, form)
    for name in ("MainForm", "NoteForm", "LinkForm", "InsertLinkForm", "AboutForm"):
        require(name in forms, "missing required form " + name)
    check_main(forms["MainForm"], constants)
    check_note(forms["NoteForm"], constants)
    insert_form = forms["InsertLinkForm"]
    insert_list = find_object(insert_form, "InsertLinkList")
    require(insert_list["rect"] == (4, 16, 152, 110),
            "InsertLinkList must be at 4,16,152,110")
    require(insert_form["visible"].get("InsertLinkList") == 10,
            "InsertLinkList must show 10 rows")
    require(insert_list["rect"][1] >= TITLE_BAND_H,
            "InsertLinkList must start below the title band")
    trigger = find_object(insert_form, "InsertLinkCategoryTrigger")
    require(trigger["kind"] == "POPUPTRIGGER"
            and trigger["rect"] == (160, 128, 0, 13)
            and "InsertLinkCategoryTrigger" in insert_form["rightanchored"],
            "InsertLinkCategoryTrigger must be a 0-width right-anchored "
            "POPUPTRIGGER at 160,128,0,13")
    require(trigger["rect"][0] + trigger["rect"][2] == SCREEN_W,
            "InsertLinkCategoryTrigger must be flush right")
    require(trigger["rect"][1] >= insert_list["rect"][1] + insert_list["rect"][3],
            "InsertLinkCategoryTrigger must sit below InsertLinkList")
    require(trigger["rect"][1] + trigger["rect"][3] <= BOTTOM_BAR_Y,
            "InsertLinkCategoryTrigger must sit above the bottom bar")
    category_list = find_object(insert_form, "InsertLinkCategoryList")
    require(category_list["kind"] == "LIST"
            and category_list["rect"] == (88, 128, 72, 1),
            "InsertLinkCategoryList must be a LIST at 88,128,72,1")
    require(category_list["rect"][0] + category_list["rect"][2] == SCREEN_W,
            "InsertLinkCategoryList must be right-aligned")
    require("InsertLinkCategoryList" in insert_form["nonusable"],
            "InsertLinkCategoryList must be NONUSABLE")
    require(("InsertLinkCategoryTrigger", "InsertLinkCategoryList")
            in insert_form["poplists"],
            "InsertLinkCategoryTrigger must use InsertLinkCategoryList")
    for name in ("InsertLinkSelectButton", "InsertLinkCancelButton"):
        require(find_object(insert_form, name)["rect"][1] >= BOTTOM_BAR_Y,
                name + " must be in the bottom bar")
    print("layout: all forms within 160x160, no resource overlaps")


if __name__ == "__main__":
    main()
