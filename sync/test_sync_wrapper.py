import json
import os
import subprocess
import sys
import tempfile
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
WRAPPER = ROOT / "sync" / "palmsid_wrapper.py"
SYNC_SHIM = ROOT / "sync" / "sync.sh"

# Stand-in for palmsid_sync.py. Records its arguments and marks the PDB
# it was asked to process, so the wrapper's file plumbing is visible.
FAKE_SYNC = """#!/bin/sh
printf '%s\\n' "$@" > "$PALMSID_FAKE_LOG"
pdb=
while [ $# -gt 0 ]; do
    case "$1" in
        --pdb)
            pdb=$2
            shift 2
            ;;
        *)
            shift
            ;;
    esac
done
if [ -n "$pdb" ]; then
    printf 'SYNCED' >> "$pdb"
fi
exit 0
"""

# Stand-in for pilot-xfer. A backup request creates the database name the
# wrapper will look for; an install request records the pushed path.
FAKE_PILOT = """#!/bin/sh
printf '%s\\n' "$@" >> "$PALMSID_PILOT_LOG"
mode=
dir=
while [ $# -gt 0 ]; do
    case "$1" in
        -b)
            mode=backup
            dir=$2
            shift 2
            ;;
        -f)
            mode=fetch
            shift 2
            ;;
        -i)
            mode=install
            shift 2
            ;;
        -p)
            shift 2
            ;;
        *)
            shift
            ;;
    esac
done
if [ "$mode" = backup ]; then
    : > "$dir/$PALMSID_FAKE_DB"
elif [ "$mode" = fetch ]; then
    : > "$PALMSID_FAKE_DB"
fi
exit 0
"""


FAKE_FAILING_SYNC = """#!/bin/sh
printf '%s\\n' "$@" > "$PALMSID_FAKE_LOG"
echo "sync failed" >&2
exit 1
"""


class SyncWrapperTests(unittest.TestCase):
    def setUp(self):
        self.temporary = tempfile.TemporaryDirectory()
        self.root = Path(self.temporary.name)
        self.vault = self.root / "vault"
        self.vault.mkdir()
        self.backup = self.root / "backup"
        self.backup.mkdir()
        self.fake_log = self.root / "sync_args.txt"
        self.pilot_log = self.root / "pilot_args.txt"
        self.fake_sync = self.root / "fake_sync"
        self.fake_sync.write_text(FAKE_SYNC, encoding="utf-8")
        self.fake_sync.chmod(0o755)
        self.fake_pilot = self.root / "fake_pilot_xfer"
        self.fake_pilot.write_text(FAKE_PILOT, encoding="utf-8")
        self.fake_pilot.chmod(0o755)

    def tearDown(self):
        self.temporary.cleanup()

    def run_wrapper(self, *args, fake_db="PalmSidDB.pdb", env_overrides=None):
        environment = os.environ.copy()
        environment.update({
            "PALMSID_SYNC": str(self.fake_sync),
            "PILOT_XFER": str(self.fake_pilot),
            "PALMSID_FAKE_LOG": str(self.fake_log),
            "PALMSID_PILOT_LOG": str(self.pilot_log),
            "PALMSID_FAKE_DB": fake_db,
            "PALMSID_SETTLE_SECONDS": "0",
        })
        if env_overrides:
            environment.update(env_overrides)
        return subprocess.run(
            [sys.executable, str(WRAPPER), *args],
            cwd=str(self.root),
            env=environment,
            capture_output=True,
            text=True,
        )

    def test_sync_shim_forwards_help(self):
        environment = os.environ.copy()
        environment["PYTHON"] = sys.executable
        result = subprocess.run(
            ["sh", str(SYNC_SHIM), "--help"],
            cwd=str(self.root),
            env=environment,
            capture_output=True,
            text=True,
        )
        self.assertEqual(0, result.returncode)
        self.assertIn("Usage:", result.stderr)

    def test_no_arguments_prints_usage_and_fails(self):
        result = self.run_wrapper()
        self.assertEqual(2, result.returncode)
        self.assertIn("Usage:", result.stderr)

    def test_unknown_argument_fails(self):
        result = self.run_wrapper("--bogus")
        self.assertEqual(2, result.returncode)
        self.assertIn("unknown argument", result.stderr)

    def test_help_succeeds(self):
        result = self.run_wrapper("--help")
        self.assertEqual(0, result.returncode)
        self.assertIn("Usage:", result.stderr)

    def test_missing_backup_database_fails(self):
        result = self.run_wrapper(
            "--vault", str(self.vault),
            "--pdb", str(self.root / "PalmSidDB.pdb"),
            "--backup-dir", str(self.backup),
        )
        self.assertEqual(1, result.returncode)
        self.assertIn("missing", result.stderr)

    def test_failed_sync_preserves_existing_pdb(self):
        pdb = self.root / "PalmSidDB.pdb"
        pdb.write_bytes(b"EXISTING")
        (self.backup / "PalmSidDB.pdb").write_bytes(b"FRESH BACKUP")
        self.fake_sync.write_text(FAKE_FAILING_SYNC, encoding="utf-8")
        result = self.run_wrapper(
            "--vault", str(self.vault),
            "--pdb", str(pdb),
            "--backup-dir", str(self.backup),
        )
        self.assertEqual(1, result.returncode)
        self.assertEqual(b"EXISTING", pdb.read_bytes())

    def test_backup_directory_round_trip(self):
        pdb = self.root / "PalmSidDB.pdb"
        (self.backup / "PalmSidDB.pdb").write_bytes(b"ORIGINAL")
        result = self.run_wrapper(
            "--vault", str(self.vault),
            "--pdb", str(pdb),
            "--backup-dir", str(self.backup),
        )
        self.assertEqual(0, result.returncode, result.stderr)
        self.assertEqual(b"ORIGINALSYNCED", pdb.read_bytes())
        self.assertEqual(b"ORIGINALSYNCED", (self.backup / "PalmSidDB.pdb").read_bytes())

    def test_state_argument_is_forwarded(self):
        pdb = self.root / "PalmSidDB.pdb"
        state = self.root / "state.json"
        (self.backup / "PalmSidDB.pdb").write_bytes(b"ORIGINAL")
        result = self.run_wrapper(
            "--vault", str(self.vault),
            "--pdb", str(pdb),
            "--state", str(state),
            "--backup-dir", str(self.backup),
        )
        self.assertEqual(0, result.returncode, result.stderr)
        forwarded = self.fake_log.read_text(encoding="utf-8").splitlines()
        self.assertIn("--state", forwarded)
        self.assertIn(str(state), forwarded)

    def test_custom_database_name_round_trip(self):
        pdb = self.root / "Work.pdb"
        (self.backup / "Work.pdb").write_bytes(b"ORIGINAL")
        result = self.run_wrapper(
            "--vault", str(self.vault),
            "--pdb", str(pdb),
            "--backup-dir", str(self.backup),
        )
        self.assertEqual(0, result.returncode, result.stderr)
        self.assertEqual(b"ORIGINALSYNCED", pdb.read_bytes())
        self.assertEqual(b"ORIGINALSYNCED", (self.backup / "Work.pdb").read_bytes())

    def test_custom_database_name_is_fetched_from_device_backup(self):
        pdb = self.root / "Work.pdb"
        result = self.run_wrapper(
            "--vault", str(self.vault),
            "--pdb", str(pdb),
            fake_db="Work.pdb",
        )
        self.assertEqual(0, result.returncode, result.stderr)
        self.assertEqual(b"SYNCED", pdb.read_bytes())
        installed = self.pilot_log.read_text(encoding="utf-8").splitlines()
        self.assertIn("-i", installed)
        self.assertIn(str(pdb), installed)

    def test_wrapper_prints_hotsync_prompts_and_preserves_pilot_output(self):
        pdb = self.root / "PalmSidDB.pdb"
        result = self.run_wrapper(
            "--vault", str(self.vault),
            "--pdb", str(pdb),
            fake_db="PalmSidDB.pdb",
        )
        self.assertEqual(0, result.returncode, result.stderr)
        output = result.stdout + result.stderr
        self.assertGreaterEqual(output.lower().count("hotsync"), 2)
        pilot_args = self.pilot_log.read_text(encoding="utf-8").splitlines()
        self.assertNotIn("-q", pilot_args)
        self.assertNotIn("-b", pilot_args)
        self.assertIn("-f", pilot_args)

    def test_run_log_records_shared_run_id(self):
        pdb = self.root / "PalmSidDB.pdb"
        (self.backup / "PalmSidDB.pdb").write_bytes(b"ORIGINAL")
        log = self.root / "events.jsonl"
        result = self.run_wrapper(
            "--vault", str(self.vault),
            "--pdb", str(pdb),
            "--backup-dir", str(self.backup),
            "--log", str(log),
            env_overrides={"PALMSID_RUN_ID": "run-123"},
        )
        self.assertEqual(0, result.returncode, result.stderr)
        forwarded = self.fake_log.read_text(encoding="utf-8").splitlines()
        self.assertIn("--run-id", forwarded)
        self.assertIn("run-123", forwarded)
        self.assertIn("--log", forwarded)
        self.assertIn(str(log), forwarded)
        events = [json.loads(line) for line in log.read_text(encoding="utf-8").splitlines()]
        self.assertTrue(any(event.get("component") == "wrapper" and event.get("run_id") == "run-123"
                            and event.get("outcome") == "ok" for event in events))

    def test_in_process_sync_runs_without_palmsid_sync_override(self):
        sys.path.insert(0, str(ROOT / "sync"))
        import palmsid_sync as sync

        pdb = self.root / "PalmSidDB.pdb"
        sync.write_pdb(self.backup / "PalmSidDB.pdb", sync.PdbDocument(), [])
        log = self.root / "events.jsonl"
        environment = os.environ.copy()
        environment.pop("PALMSID_SYNC", None)
        environment.update({
            "PILOT_XFER": str(self.fake_pilot),
            "PALMSID_PILOT_LOG": str(self.pilot_log),
            "PALMSID_SETTLE_SECONDS": "0",
            "PALMSID_RUN_ID": "inproc-123",
        })
        result = subprocess.run(
            [
                sys.executable, str(WRAPPER),
                "--vault", str(self.vault),
                "--pdb", str(pdb),
                "--backup-dir", str(self.backup),
                "--log", str(log),
            ],
            cwd=str(self.root),
            env=environment,
            capture_output=True,
            text=True,
        )
        self.assertEqual(0, result.returncode, result.stderr)
        self.assertTrue(pdb.is_file())
        events = [json.loads(line) for line in log.read_text(encoding="utf-8").splitlines()]
        self.assertTrue(any(
            event.get("component") == "sync"
            and event.get("run_id") == "inproc-123"
            and event.get("outcome") == "ok"
            for event in events
        ))
        self.assertTrue(any(
            event.get("component") == "wrapper"
            and event.get("run_id") == "inproc-123"
            and event.get("outcome") == "ok"
            for event in events
        ))

    def test_missing_option_value_fails(self):
        for option in ("--vault", "--pdb", "--state", "--port", "--backup-dir", "--log"):
            with self.subTest(option=option):
                result = self.run_wrapper(option)
                self.assertEqual(2, result.returncode)
                self.assertIn("missing value", result.stderr)


if __name__ == "__main__":
    unittest.main()
