#!/usr/bin/env bash
set -euo pipefail

ROOT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")/../.." && pwd)"
DASH_DIR="$ROOT_DIR/dashboard"
ORVEX_BIN="${ORVEX_BIN:-$HOME/orvex-build/orvex}"
DB_PATH="${ORVEX_DB:-$ROOT_DIR/orvex.db}"

if [[ ! -x "$ORVEX_BIN" ]]; then
  echo "Error: orvex binary not found at $ORVEX_BIN"
  echo "Build it first or set ORVEX_BIN=/path/to/orvex"
  exit 1
fi

cleanup() {
  echo ""
  echo "Stopping ORVEX demo..."
  kill "${FRONT_PID:-}" "${BACK_PID:-}" "${ORVEX_PID:-}" 2>/dev/null || true
  wait "${FRONT_PID:-}" "${BACK_PID:-}" "${ORVEX_PID:-}" 2>/dev/null || true
}
trap cleanup EXIT INT TERM

echo "1) Starting ORVEX C++ engine (--simulate 6 --headless --fault M-3:overheat)..."
"$ORVEX_BIN" --simulate 6 --headless --fault M-3:overheat --db "$DB_PATH" &
ORVEX_PID=$!

sleep 1

echo "2) Starting FastAPI bridge on :8000 (ORVEX_DB=$DB_PATH)..."
UVICORN_BIN="uvicorn"
if [[ -x "$DASH_DIR/backend/.venv/bin/uvicorn" ]]; then
  UVICORN_BIN="$DASH_DIR/backend/.venv/bin/uvicorn"
fi
(
  cd "$DASH_DIR/backend"
  ORVEX_DB="$DB_PATH" "$UVICORN_BIN" app.main:app --host 0.0.0.0 --port 8000
) &
BACK_PID=$!

echo "3) Starting Vite frontend on :5173..."
(
  cd "$DASH_DIR/frontend"
  npm run dev -- --host 0.0.0.0 --port 5173
) &
FRONT_PID=$!

echo "Demo running! Open http://localhost:5173 in your browser. Press Ctrl+C to stop."
wait
