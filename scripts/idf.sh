#!/usr/bin/env bash
# Runs idf.py inside firmware/ after loading the ESP-IDF environment.
# Reads IDF_PATH and IDF_PORT (e.g. /dev/ttyUSB0) from the root .env (or the process environment).
# Usage: scripts/idf.sh <idf.py args...>
set -euo pipefail

ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"

# Minimal .env loader: only IDF_PATH / IDF_PORT, real env vars win.
if [[ -f "$ROOT/.env" ]]; then
  while IFS= read -r line || [[ -n "$line" ]]; do
    if [[ "$line" =~ ^[[:space:]]*(IDF_PATH|IDF_PORT)[[:space:]]*=[[:space:]]*(.*)$ ]]; then
      name="${BASH_REMATCH[1]}"; val="${BASH_REMATCH[2]%"${BASH_REMATCH[2]##*[![:space:]]}"}"
      val="${val%\"}"; val="${val#\"}"; val="${val%\'}"; val="${val#\'}"
      if [[ -n "$val" && -z "${!name:-}" ]]; then export "$name=$val"; fi
    fi
  done < "$ROOT/.env"
fi

if ! command -v idf.py >/dev/null 2>&1; then
  if [[ -z "${IDF_PATH:-}" || ! -f "$IDF_PATH/export.sh" ]]; then
    echo "ESP-IDF not found. Set IDF_PATH in .env (e.g. IDF_PATH=\$HOME/esp/esp-idf)." >&2
    exit 1
  fi
  # shellcheck disable=SC1091
  . "$IDF_PATH/export.sh" >/dev/null
fi

args=("$@")
port_args=()
if [[ -n "${IDF_PORT:-}" ]]; then
  for a in "${args[@]}"; do
    if [[ "$a" == "flash" || "$a" == "monitor" ]]; then port_args=(-p "$IDF_PORT"); break; fi
  done
fi

cd "$ROOT/firmware"
exec idf.py "${port_args[@]}" "${args[@]}"
