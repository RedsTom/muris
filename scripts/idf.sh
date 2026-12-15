#!/usr/bin/env bash
# Runs idf.py inside firmware/ after loading the ESP-IDF environment.
# Reads IDF_PATH and IDF_PORT (e.g. /dev/ttyUSB0) from the root .env (or the process environment).
# Usage: scripts/idf.sh <idf.py args...>
set -euo pipefail

ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"

# On Windows (Git Bash / MSYS2 / Cygwin), delegate to the PowerShell wrapper.
# ESP-IDF no longer supports MSYS and EIM toolchains are not found by export.sh.
if [[ "${OS:-}" == "Windows_NT" || "$(uname -s 2>/dev/null || true)" == MINGW* || "$(uname -s 2>/dev/null || true)" == MSYS* || "$(uname -s 2>/dev/null || true)" == CYGWIN* ]]; then
  unset MSYSTEM MSYS MINGW_PREFIX MINGW_CHOST MSYSTEM_PREFIX MSYSTEM_CHOST
  if command -v pwsh >/dev/null 2>&1; then
    exec pwsh -NoProfile -ExecutionPolicy Bypass -File "$ROOT/scripts/idf.ps1" "$@"
  fi
  exec powershell.exe -NoProfile -ExecutionPolicy Bypass -File "$ROOT/scripts/idf.ps1" "$@"
fi

# Minimal .env loader: only IDF_PATH / IDF_PORT, real env vars win.
if [[ -f "$ROOT/.env" ]]; then
  while IFS= read -r line || [[ -n "$line" ]]; do
    if [[ "$line" =~ ^[[:space:]]*(IDF_PATH|IDF_PORT)[[:space:]]*=[[:space:]]*(.*)$ ]]; then
      name="${BASH_REMATCH[1]}"; val="${BASH_REMATCH[2]%\"${BASH_REMATCH[2]##*[![:space:]]}\"}"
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
