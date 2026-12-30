#!/usr/bin/env bash
set -euo pipefail

ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
PREFIX="${PREFIX:-$HOME/.local}"
BUILD_DIR="${BUILD_DIR:-$ROOT/build}"

for tool in cmake c++ ffmpeg ffprobe; do
  if ! command -v "$tool" >/dev/null 2>&1; then
    echo "Falta la herramienta requerida: $tool" >&2
    exit 1
  fi
done
if [[ -z "${DISPLAY:-}" ]] && ! command -v xvfb-run >/dev/null 2>&1; then
  echo "En entornos sin pantalla, instala xvfb y xauth para ejecutar la prueba OpenGL." >&2
  exit 1
fi

cmake -S "$ROOT" -B "$BUILD_DIR" -DCMAKE_BUILD_TYPE=Release -DBUILD_TESTING=ON -DCMAKE_INSTALL_PREFIX="$PREFIX"
cmake --build "$BUILD_DIR" --parallel
ctest --test-dir "$BUILD_DIR" --output-on-failure
cmake --install "$BUILD_DIR"

if ! command -v edge-tts >/dev/null 2>&1; then
  echo "Aviso: falta edge-tts. Instala el ejecutable gratuito para habilitar narración en español." >&2
fi

echo
echo "Instalación terminada: $PREFIX/bin/shorts-factory"
if [[ ":$PATH:" != *":$PREFIX/bin:"* ]]; then
  echo "Añade al PATH: export PATH=\"$PREFIX/bin:\$PATH\""
fi
