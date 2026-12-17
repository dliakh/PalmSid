#!/usr/bin/env python3
"""Device and backup wrapper for PalmSid sync."""

import json
import os
import shutil
import subprocess
import sys
import tempfile
import time
import uuid
from datetime import datetime, timezone
from pathlib import Path

PROGRAM = "palmsid-sync-device"
USAGE = (
    "Usage: palmsid-sync-device --vault DIR --pdb PATH [--state PATH] "
    "[--port PORT] [--backup-dir DIR] [--log PATH]"
)
OPTIONS = ("--vault", "--pdb", "--state", "--port", "--backup-dir", "--log")


def print_usage():
    print(USAGE, file=sys.stderr)


def log_event(log_path, outcome, message, run_id, vault, pdb):
    if not log_path:
        return
    path = Path(log_path)
    path.parent.mkdir(parents=True, exist_ok=True)
    event = {
        "ts": datetime.now(timezone.utc).isoformat().replace("+00:00", "Z"),
        "run_id": run_id,
        "component": "wrapper",
        "outcome": outcome,
        "vault": vault,
        "pdb": pdb,
        "message": message,
    }
    with path.open("a", encoding="utf-8") as handle:
        handle.write(json.dumps(event, sort_keys=True) + "\n")


def parse_args(argv):
    values = {
        "--vault": "",
        "--pdb": "",
        "--state": "",
        "--port": os.environ.get("PILOT_PORT") or "usb:",
        "--backup-dir": "",
        "--log": "",
    }
    index = 0
    while index < len(argv):
        arg = argv[index]
        if arg in OPTIONS:
            if index + 1 >= len(argv):
                print("%s: missing value for %s" % (PROGRAM, arg), file=sys.stderr)
                print_usage()
                return None, 2
            values[arg] = argv[index + 1]
            index += 2
        elif arg in ("-h", "--help"):
            print_usage()
            return None, 0
        else:
            print("%s: unknown argument: %s" % (PROGRAM, arg), file=sys.stderr)
            print_usage()
            return None, 2
    if not values["--vault"] or not values["--pdb"]:
        print_usage()
        return None, 2
    return values, 0


def run(values):
    vault = values["--vault"]
    pdb = values["--pdb"]
    state = values["--state"]
    port = values["--port"]
    backup_dir = values["--backup-dir"]
    log_path = values["--log"]
    pilot_xfer = os.environ.get("PILOT_XFER") or "pilot-xfer"
    run_id = os.environ.get("PALMSID_RUN_ID") or uuid.uuid4().hex

    def log(outcome, message):
        log_event(log_path, outcome, message, run_id, vault, pdb)

    pdb_path = Path(pdb)
    pdb_name = pdb_path.name
    db_stem = pdb_name[:-4] if pdb_name.endswith(".pdb") else pdb_name
    temp_dir = None

    try:
        if backup_dir:
            source_pdb = Path(backup_dir) / pdb_name
            if not source_pdb.is_file():
                print("%s: missing %s" % (PROGRAM, source_pdb), file=sys.stderr)
                return 1
        else:
            if shutil.which(pilot_xfer) is None:
                print("%s: missing pilot-xfer: %s" % (PROGRAM, pilot_xfer), file=sys.stderr)
                return 1
            temp_dir = tempfile.mkdtemp()
            print(
                "%s: waiting for HotSync to fetch %s from the Palm "
                "(press the HotSync button now)..." % (PROGRAM, pdb_name),
                file=sys.stderr,
            )
            try:
                fetch = subprocess.run([pilot_xfer, "-p", port, "-f", db_stem], cwd=temp_dir)
                fetch_code = fetch.returncode
            except OSError:
                fetch_code = 1
            if fetch_code != 0:
                log("error", "pilot-xfer fetch failed")
                return 1
            source_pdb = Path(temp_dir) / pdb_name
            if not source_pdb.is_file():
                print(
                    "%s: %s was not found on the Palm" % (PROGRAM, pdb_name),
                    file=sys.stderr,
                )
                return 1

        pdb_path.parent.mkdir(parents=True, exist_ok=True)
        if temp_dir is None:
            temp_dir = tempfile.mkdtemp()
        work_pdb = Path(temp_dir) / pdb_name
        if source_pdb != work_pdb:
            shutil.copyfile(source_pdb, work_pdb)

        state_path = Path(state) if state else pdb_path.parent / ".palmsid_state.json"
        sync_args = [
            "--vault",
            vault,
            "--pdb",
            str(work_pdb),
            "--state",
            str(state_path),
            "--run-id",
            run_id,
        ]
        if log_path:
            sync_args += ["--log", log_path]

        sync_executable = os.environ.get("PALMSID_SYNC")
        if sync_executable:
            try:
                synced = subprocess.run([sync_executable] + sync_args)
                sync_code = synced.returncode
            except OSError:
                sync_code = 1
        else:
            import palmsid_sync

            sync_code = palmsid_sync.main(sync_args)
        if sync_code != 0:
            log("error", "sync failed")
            return 1

        if work_pdb != pdb_path:
            shutil.copyfile(work_pdb, pdb_path)

        if backup_dir:
            backup_path = Path(backup_dir)
            backup_path.mkdir(parents=True, exist_ok=True)
            shutil.copyfile(pdb_path, backup_path / pdb_name)
        else:
            settle_value = os.environ.get("PALMSID_SETTLE_SECONDS") or "2"
            try:
                settle_seconds = int(settle_value)
            except ValueError:
                settle_seconds = 0
            if settle_seconds > 0:
                time.sleep(settle_seconds)
            print(
                "%s: waiting for HotSync to install %s to the Palm "
                "(press the HotSync button now)..." % (PROGRAM, pdb_name),
                file=sys.stderr,
            )
            try:
                installed = subprocess.run([pilot_xfer, "-p", port, "-i", pdb])
                install_code = installed.returncode
            except OSError:
                install_code = 1
            if install_code != 0:
                log("error", "pilot-xfer install failed")
                return 1

        log("ok", "sync completed")
        return 0
    finally:
        if temp_dir is not None:
            shutil.rmtree(temp_dir, ignore_errors=True)


def main(argv=None):
    if argv is None:
        argv = sys.argv[1:]
    values, code = parse_args(list(argv))
    if values is None:
        return code
    return run(values)


if __name__ == "__main__":
    sys.exit(main())
