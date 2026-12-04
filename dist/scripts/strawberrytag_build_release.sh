#!/bin/bash
# Builds a Strawberrytag release into a self-contained directory which can be started without installing,
# with its own settings and collection, so an installed Strawberry is not changed.
# Usage: dist/scripts/strawberrytag_build_release.sh [output directory, default: ../release]

set -euo pipefail

SRC="$(cd "$(dirname "$0")/../.." && pwd)"
OUT="$(realpath -m "${1:-$SRC/../release}")"
BUILD="$SRC/build/release"
PREFIX="$OUT/strawberrytag"

cmake -S "$SRC" -B "$BUILD" \
  -DCMAKE_BUILD_TYPE=Release \
  -DCMAKE_INSTALL_PREFIX="$PREFIX" \
  -DCMAKE_PREFIX_PATH="$HOME/.local" \
  -DCMAKE_INSTALL_RPATH='$ORIGIN/../lib' \
  -DENABLE_LAYERSHELLQT=OFF

cmake --build "$BUILD" --parallel "$(nproc)"
rm -rf "$PREFIX"
cmake --install "$BUILD"

# KDSingleApplication is not new enough in some distributions, it's copied when it's built locally.
mkdir -p "$PREFIX/lib"
if compgen -G "$HOME/.local/lib/libkdsingleapplication-qt6.so*" > /dev/null; then
  cp -a "$HOME"/.local/lib/libkdsingleapplication-qt6.so* "$PREFIX/lib/"
fi

cat > "$OUT/strawberrytag-starten.sh" << 'EOF'
#!/bin/bash
# Starts Strawberrytag with its own settings, collection and cache in the directory "profil" next to this script.
# An installed Strawberry must be closed first, otherwise this only brings the running Strawberry to the front.
DIR="$(cd "$(dirname "$(readlink -f "$0")")" && pwd)"
export XDG_CONFIG_HOME="$DIR/profil/config"
export XDG_DATA_HOME="$DIR/profil/data"
export XDG_CACHE_HOME="$DIR/profil/cache"
mkdir -p "$XDG_CONFIG_HOME" "$XDG_DATA_HOME" "$XDG_CACHE_HOME"
export LD_LIBRARY_PATH="$DIR/strawberrytag/lib${LD_LIBRARY_PATH:+:$LD_LIBRARY_PATH}"
exec "$DIR/strawberrytag/bin/strawberry" "$@"
EOF
chmod +x "$OUT/strawberrytag-starten.sh"

cat > "$OUT/LIESMICH.txt" << EOF
Strawberrytag $(git -C "$SRC" describe --always --dirty) – gebaut am $(date '+%d.%m.%Y %H:%M')

Starten:  ./strawberrytag-starten.sh

- Eigene Einstellungen und eigene Bibliothek im Ordner "profil",
  das installierte Strawberry und seine Datenbank bleiben unverändert.
- Ein laufendes installiertes Strawberry vorher beenden, sonst wird nur
  dieses in den Vordergrund geholt.
- Tag-Tabelle: Rechtsklick in Bibliothek oder Playlist -> "In Tag-Tabelle bearbeiten …".
EOF

echo "Release: $OUT"
