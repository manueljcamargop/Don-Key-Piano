#!/usr/bin/env bash
set -euo pipefail

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
ROOT_DIR="$(cd "$SCRIPT_DIR/.." && pwd)"
SAMPLES_DIR="${1:-$ROOT_DIR/assets/samples}"

mkdir -p "$SAMPLES_DIR"

echo "Downloading FreePats Upright Piano KW (CC0 1.0)..."
curl -fL -A "DonKeyPiano/1.0" \
  -o "$SAMPLES_DIR/UprightPianoKW.7z" \
  "https://freepats.zenvoid.org/Piano/UprightPianoKW/UprightPianoKW-SFZ+FLAC-20220221.7z"

if command -v 7z >/dev/null 2>&1; then
  7z x -y -o"$SAMPLES_DIR" "$SAMPLES_DIR/UprightPianoKW.7z"
elif command -v 7zz >/dev/null 2>&1; then
  7zz x -y -o"$SAMPLES_DIR" "$SAMPLES_DIR/UprightPianoKW.7z"
elif [ -x "/c/Program Files/7-Zip/7z.exe" ]; then
  "/c/Program Files/7-Zip/7z.exe" x -y -o"$SAMPLES_DIR" "$SAMPLES_DIR/UprightPianoKW.7z"
else
  echo "Error: 7z/7zz is required to extract UprightPianoKW.7z" >&2
  exit 1
fi
rm -f "$SAMPLES_DIR/UprightPianoKW.7z"

echo "Downloading Salamander Grand Piano V3 SFZ+FLAC (CC-BY 3.0)..."
curl -fL -A "DonKeyPiano/1.0" \
  -o "$SAMPLES_DIR/SalamanderGrandPiano.tar.gz" \
  "https://freepats.zenvoid.org/Piano/SalamanderGrandPiano/SalamanderGrandPiano-SFZ+FLAC-V3+20200602.tar.gz"

tar -xzf "$SAMPLES_DIR/SalamanderGrandPiano.tar.gz" -C "$SAMPLES_DIR"
rm -f "$SAMPLES_DIR/SalamanderGrandPiano.tar.gz"

echo "Done! Samples installed in: $SAMPLES_DIR"
