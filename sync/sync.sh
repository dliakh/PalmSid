#!/bin/sh
set -eu

usage() {
    cat >&2 <<'EOF'
Usage: sync.sh --vault DIR --pdb PATH [--state PATH] [--port PORT] [--backup-dir DIR]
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

PDB_NAME=$(basename -- "$PDB")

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
    "$PILOT_XFER" -q -p "$PORT" -b "$TEMP_DIR"
    SOURCE_PDB="$TEMP_DIR/$PDB_NAME"
    if [ ! -f "$SOURCE_PDB" ]; then
        echo "sync.sh: $PDB_NAME was not found in the HotSync backup" >&2
        exit 1
    fi
fi

mkdir -p "$(dirname "$PDB")"
cp "$SOURCE_PDB" "$PDB"

set -- --vault "$VAULT" --pdb "$PDB"
if [ -n "$STATE" ]; then
    set -- "$@" --state "$STATE"
fi
"$PYTHON" "$SCRIPT_DIR/palmsid_sync.py" "$@"

if [ -n "$BACKUP_DIR" ]; then
    mkdir -p "$BACKUP_DIR"
    cp "$PDB" "$BACKUP_DIR/$PDB_NAME"
else
    "$PILOT_XFER" -q -p "$PORT" -i "$PDB"
fi
