import os
import shutil
import subprocess
import sys

DEFAULT_CC = "m68k-palmos-gcc"
SDK_HEADER = os.path.join("include", "PalmOS.h")
SDK_LIBDIR = os.path.join("lib", "m68k-palmos-coff")


def is_sdk(path):
    return (
        bool(path)
        and os.path.isfile(os.path.join(path, SDK_HEADER))
        and os.path.isdir(os.path.join(path, SDK_LIBDIR))
    )


def known_roots():
    home = os.path.expanduser("~")
    return (
        "/opt/palmdev",
        os.path.join(home, "palmdev"),
        "/usr/local/opt/prc-tools/palmdev",
        "/opt/homebrew/opt/prc-tools/palmdev",
        "/usr/local/palmdev",
        "/usr/local/share/palmdev",
        "/usr/share/palmdev",
    )


def run(command):
    try:
        return subprocess.run(
            command,
            input="",
            stdout=subprocess.PIPE,
            stderr=subprocess.STDOUT,
            universal_newlines=True,
        )
    except OSError:
        return None


def roots_from_compiler(cc):
    result = run([cc, "-E", "-v", "-x", "c", "-"])
    if result is None or result.returncode != 0:
        return []

    roots = []
    in_search_list = False
    for line in result.stdout.splitlines():
        text = line.strip()
        if text.startswith("#include <...> search starts here:"):
            in_search_list = True
            continue
        if not in_search_list:
            continue
        if text.startswith("End of search list"):
            break
        if text.endswith("/include"):
            roots.append(os.path.dirname(text))
    return roots


def _which(cmd):
    finder = getattr(shutil, "which", None)
    if finder is not None:
        return finder(cmd)
    for d in os.environ.get("PATH", "").split(os.pathsep):
        p = os.path.join(d, cmd)
        if os.path.isfile(p) and os.access(p, os.X_OK):
            return p
    return None


def roots_from_palmdev_prep():
    if _which("palmdev-prep") is None:
        return []

    result = run(["palmdev-prep", "-q", "--dump-specs", "m68k-palmos-coff"])
    if result is None or result.returncode != 0:
        return []

    roots = []
    for token in result.stdout.split():
        if token.endswith("/include"):
            roots.append(token[: -len("/include")])
    return roots


def roots_from_known_dirs(roots):
    found = []
    for root in roots:
        try:
            names = sorted(os.listdir(root))
        except OSError:
            continue
        for name in names:
            if not name.startswith("sdk-"):
                continue
            candidate = os.path.join(root, name)
            if is_sdk(candidate):
                found.append(candidate)
    return found


def find_sdk(cc):
    roots = known_roots()

    for candidate in roots_from_palmdev_prep():
        if is_sdk(candidate):
            return candidate

    for candidate in roots_from_compiler(cc):
        if is_sdk(candidate):
            return candidate

    for candidate in roots_from_known_dirs(roots):
        if is_sdk(candidate):
            return candidate

    return None


def main(argv):
    cc = DEFAULT_CC
    if argv:
        if len(argv) == 2 and argv[0] == "--cc":
            cc = argv[1]
        else:
            raise SystemExit("usage: find_palmos_sdk.py [--cc PATH]")

    sdk = find_sdk(cc)
    if sdk is None:
        return 1

    print(os.path.abspath(sdk))
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
