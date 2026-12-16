#!/bin/sh
set -eu

usage() {
    cat >&2 <<'EOF'
Usage: sync.sh --vault DIR --pdb PATH [--state PATH] [--port PORT] [--backup-dir DIR] [--log PATH]
EOF
}

need_value() {
    # $1 is the remaining argument count, $2 the option that needs a value.
    if [ "$1" -lt 2 ]; then
        echo "sync.sh: missing value for $2" >&2
        usage
        exit 2
    fi
}

SCRIPT_DIR=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)
PYTHON=${PYTHON:-python3}
PILOT_XFER=${PILOT_XFER:-pilot-xfer}
PILOT_PORT=${PILOT_PORT:-usb:}
VAULT=
PDB=
STATE=
PORT=$PILOT_PORT
BACKUP_DIR=
LOG=
RUN_ID=${PALMSID_RUN_ID:-}
TEMP_DIR=

cleanup() {
    if [ -n "$TEMP_DIR" ] && [ -d "$TEMP_DIR" ]; then
        rm -rf "$TEMP_DIR"
    fi
}
trap cleanup EXIT INT TERM

while [ $# -gt 0 ]; do
    case "$1" in
        --vault)
            need_value "$#" "--vault"
            VAULT=$2
            shift 2
            ;;
        --pdb)
            need_value "$#" "--pdb"
            PDB=$2
            shift 2
            ;;
        --state)
            need_value "$#" "--state"
            STATE=$2
            shift 2
            ;;
        --port)
            need_value "$#" "--port"
            PORT=$2
            shift 2
            ;;
        --backup-dir)
            need_value "$#" "--backup-dir"
            BACKUP_DIR=$2
            shift 2
            ;;
        --log)
            need_value "$#" "--log"
            LOG=$2
            shift 2
            ;;
        -h|--help)
            usage
            exit 0
            ;;
        *)
            echo "sync.sh: unknown argument: $1" >&2
            usage
            exit 2
            ;;
    esac
done

if [ -z "$VAULT" ] || [ -z "$PDB" ]; then
    usage
    exit 2
fi

if [ -z "$RUN_ID" ]; then
    RUN_ID=$(python3 -c 'import uuid; print(uuid.uuid4().hex)')
fi

log_event() {
    outcome=$1
    message=$2
    if [ -z "$LOG" ]; then
        return 0
    fi
    PALMSID_LOG_OUTCOME=$outcome PALMSID_LOG_MESSAGE=$message PALMSID_LOG_RUN_ID=$RUN_ID PALMSID_LOG_COMPONENT=wrapper \
    PALMSID_LOG_VAULT=$VAULT PALMSID_LOG_PDB=$PDB PALMSID_LOG_PATH=$LOG \
    python3 - <<'PYLOG'
import json, os
from datetime import datetime, timezone
from pathlib import Path
path = Path(os.environ['PALMSID_LOG_PATH'])
path.parent.mkdir(parents=True, exist_ok=True)
event = {
    'ts': datetime.now(timezone.utc).isoformat().replace('+00:00', 'Z'),
    'run_id': os.environ['PALMSID_LOG_RUN_ID'],
    'component': os.environ['PALMSID_LOG_COMPONENT'],
    'outcome': os.environ['PALMSID_LOG_OUTCOME'],
    'vault': os.environ['PALMSID_LOG_VAULT'],
    'pdb': os.environ['PALMSID_LOG_PDB'],
    'message': os.environ['PALMSID_LOG_MESSAGE'],
}
with path.open('a', encoding='utf-8') as handle:
    handle.write(json.dumps(event, sort_keys=True) + '\n')
PYLOG
}

PDB_NAME=$(basename -- "$PDB")
DB_STEM=${PDB_NAME%.pdb}

if [ -n "$BACKUP_DIR" ]; then
    SOURCE_PDB="$BACKUP_DIR/$PDB_NAME"
    if [ ! -f "$SOURCE_PDB" ]; then
        echo "sync.sh: missing $SOURCE_PDB" >&2
        exit 1
    fi
else
    command -v "$PILOT_XFER" >/dev/null 2>&1 || {
        echo "sync.sh: missing pilot-xfer: $PILOT_XFER" >&2
        exit 1
    }
    TEMP_DIR=$(mktemp -d)
    echo "sync.sh: waiting for HotSync to fetch $PDB_NAME from the Palm (press the HotSync button now)..." >&2
    if ! (cd "$TEMP_DIR" && "$PILOT_XFER" -p "$PORT" -f "$DB_STEM"); then
        log_event error "pilot-xfer fetch failed"
        exit 1
    fi
    SOURCE_PDB="$TEMP_DIR/$PDB_NAME"
    if [ ! -f "$SOURCE_PDB" ]; then
        echo "sync.sh: $PDB_NAME was not found on the Palm" >&2
        exit 1
    fi
fi

mkdir -p "$(dirname "$PDB")"
WORK_PDB="$TEMP_DIR/$PDB_NAME"
if [ -z "$TEMP_DIR" ]; then
    TEMP_DIR=$(mktemp -d)
    trap cleanup EXIT INT TERM
    WORK_PDB="$TEMP_DIR/$PDB_NAME"
fi
if [ "$SOURCE_PDB" != "$WORK_PDB" ]; then
    cp "$SOURCE_PDB" "$WORK_PDB"
fi

STATE_PATH=$STATE
if [ -z "$STATE_PATH" ]; then
    STATE_PATH=$(dirname "$PDB")/.palmsid_state.json
fi

set -- --vault "$VAULT" --pdb "$WORK_PDB" --state "$STATE_PATH" --run-id "$RUN_ID"
if [ -n "$LOG" ]; then
    set -- "$@" --log "$LOG"
fi
if ! "$PYTHON" "$SCRIPT_DIR/palmsid_sync.py" "$@"; then
    log_event error "sync failed"
    exit 1
fi
if [ "$WORK_PDB" != "$PDB" ]; then
    cp "$WORK_PDB" "$PDB"
fi

if [ -n "$BACKUP_DIR" ]; then
    mkdir -p "$BACKUP_DIR"
    cp "$PDB" "$BACKUP_DIR/$PDB_NAME"
else
    SETTLE_SECONDS=${PALMSID_SETTLE_SECONDS:-2}
    if [ "$SETTLE_SECONDS" -gt 0 ] 2>/dev/null; then
        sleep "$SETTLE_SECONDS"
    fi
    echo "sync.sh: waiting for HotSync to install $PDB_NAME to the Palm (press the HotSync button now)..." >&2
    if ! "$PILOT_XFER" -p "$PORT" -i "$PDB"; then
        log_event error "pilot-xfer install failed"
        exit 1
    fi
fi
log_event ok "sync completed"
