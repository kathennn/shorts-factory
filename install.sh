#!/usr/bin/env bash
set -euo pipefail

ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
PYTHON_BIN="${PYTHON_BIN:-python3}"

if ! command -v "$PYTHON_BIN" >/dev/null 2>&1; then
  echo "No se encontró $PYTHON_BIN. Instala Python 3.10 o posterior." >&2
  exit 1
fi
if ! command -v ffmpeg >/dev/null 2>&1 || ! command -v ffprobe >/dev/null 2>&1; then
  echo "Falta FFmpeg/ffprobe. Instálalos con el gestor de paquetes del sistema (por ejemplo: sudo apt install ffmpeg)." >&2
  exit 1
fi

"$PYTHON_BIN" -m venv "$ROOT/.venv"
"$ROOT/.venv/bin/python" -m pip install --upgrade pip
"$ROOT/.venv/bin/python" -m pip install "$ROOT"
"$ROOT/.venv/bin/shorts-factory" --help

echo
echo "Instalación terminada. Activa el entorno con: source .venv/bin/activate"
echo "Comprueba voces: shorts-factory voices"
