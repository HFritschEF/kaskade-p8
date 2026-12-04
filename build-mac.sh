#!/bin/bash
# Baut Kaskade P8 auf diesem Mac (VST3 + Standalone-App), testet und installiert es.
# Aufruf im Terminal:  bash build-mac.sh
set -e
cd "$(dirname "$0")"
echo "== Kaskade P8: Mac-Build =="

if ! xcode-select -p >/dev/null 2>&1; then
  echo "Die Apple Command Line Tools fehlen. Es öffnet sich gleich ein Installationsfenster."
  echo "Nach der Installation dieses Skript einfach erneut starten."
  xcode-select --install || true
  exit 1
fi

CMAKE=$(command -v cmake || true)
[ -z "$CMAKE" ] && [ -x "$HOME/.kaskade-tools/bin/cmake" ] && CMAKE="$HOME/.kaskade-tools/bin/cmake"
if [ -z "$CMAKE" ]; then
  echo "CMake fehlt – installiere es in eine eigene Umgebung (~/.kaskade-tools, ca. 30 MB) ..."
  python3 -m venv "$HOME/.kaskade-tools"
  "$HOME/.kaskade-tools/bin/python" -m pip install --quiet --upgrade pip cmake
  CMAKE="$HOME/.kaskade-tools/bin/cmake"
fi
"$CMAKE" --version | head -1

JOBS=$(sysctl -n hw.ncpu)
"$CMAKE" -S . -B build-mac -DCMAKE_BUILD_TYPE=Release -DCMAKE_OSX_ARCHITECTURES="arm64;x86_64" -DCMAKE_OSX_DEPLOYMENT_TARGET=11.0 -DKASKADE_TESTS=ON
"$CMAKE" --build build-mac --config Release -j "$JOBS" --target KaskadeP8_VST3 KaskadeP8_Standalone KaskadeTest KaskadeHostTest

ART="build-mac/KaskadeP8_artefacts/Release"
for p in "$ART/VST3/Kaskade P8.vst3" "$ART/Standalone/Kaskade P8.app"; do
  codesign --force --deep --sign - "$p"
done

echo "== Tests =="
"$(find build-mac -name KaskadeTest -type f -perm -u+x | head -1)" "$PWD/build-mac"
"$(find build-mac -name KaskadeHostTest -type f -perm -u+x | head -1)" "$ART/VST3/Kaskade P8.vst3"

echo "== Architekturen / minos =="
BIN="$ART/VST3/Kaskade P8.vst3/Contents/MacOS/Kaskade P8"
lipo -info "$BIN"
vtool -arch arm64 -show-build "$BIN" | grep -E "minos|sdk"

echo "== Installieren =="
DEST="$HOME/Library/Audio/Plug-Ins/VST3"
mkdir -p "$DEST" "$HOME/Applications"
rm -rf "$DEST/Kaskade P8.vst3" "$HOME/Applications/Kaskade P8.app"
ditto "$ART/VST3/Kaskade P8.vst3" "$DEST/Kaskade P8.vst3"
ditto "$ART/Standalone/Kaskade P8.app" "$HOME/Applications/Kaskade P8.app"
codesign --force --deep --sign - "$DEST/Kaskade P8.vst3"
rm -rf "$HOME/Library/Application Support/Cycling '74/Max 9/Database" "$HOME/Library/Application Support/Cycling '74/Max 8/Database"
echo
echo "Fertig. Installiert:"
echo "  $DEST/Kaskade P8.vst3"
echo "  $HOME/Applications/Kaskade P8.app"
echo "Ableton: Einstellungen > Plug-Ins > Alt gedrückt halten + Rescan."
echo "Vorschau der Oberfläche: $PWD/build-mac/editor_1.0.png"
