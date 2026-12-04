#!/bin/bash
# Baut Kaskade P8 auf diesem Mac (VST3 + Audio Unit + App), installiert es und prüft es mit auval.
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
"$CMAKE" -S . -B build-mac -DCMAKE_BUILD_TYPE=Release -DCMAKE_OSX_DEPLOYMENT_TARGET=11.0 -DKASKADE_TESTS=ON
"$CMAKE" --build build-mac --config Release -j "$JOBS" --target KaskadeP8_VST3 KaskadeP8_AU KaskadeP8_Standalone KaskadeTest KaskadeHostTest

ART="build-mac/KaskadeP8_artefacts/Release"
for p in "$ART/VST3/Kaskade P8.vst3" "$ART/AU/Kaskade P8.component" "$ART/Standalone/Kaskade P8.app"; do
  codesign --force --deep --sign - "$p"
done

echo "== Tests =="
"$(find build-mac -name KaskadeTest -type f -perm -u+x | head -1)" "$PWD/build-mac"
"$(find build-mac -name KaskadeHostTest -type f -perm -u+x | head -1)" "$ART/VST3/Kaskade P8.vst3"

echo "== Installieren =="
DEST="$HOME/Library/Audio/Plug-Ins"
mkdir -p "$DEST/VST3" "$DEST/Components" "$HOME/Applications"
rm -rf "$DEST/VST3/Kaskade P8.vst3" "$DEST/Components/Kaskade P8.component" "$HOME/Applications/Kaskade P8.app"
cp -R "$ART/VST3/Kaskade P8.vst3" "$DEST/VST3/"
cp -R "$ART/AU/Kaskade P8.component" "$DEST/Components/"
cp -R "$ART/Standalone/Kaskade P8.app" "$HOME/Applications/"
killall -9 AudioComponentRegistrar 2>/dev/null || true
sleep 3
echo "== auval =="
auval -v aumu Ksp8 Kskd | tail -5
echo
echo "Fertig. Installiert:"
echo "  $DEST/VST3/Kaskade P8.vst3"
echo "  $DEST/Components/Kaskade P8.component"
echo "  $HOME/Applications/Kaskade P8.app"
echo "Vorschau der Oberfläche: $PWD/build-mac/editor_1.0.png"
