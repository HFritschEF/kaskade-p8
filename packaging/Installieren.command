#!/bin/bash
# Installiert Kaskade P8 für den aktuellen Benutzer (VST3, Audio Unit, Standalone-App).
cd "$(dirname "$0")" || exit 1
DEST="$HOME/Library/Audio/Plug-Ins"
mkdir -p "$DEST/VST3" "$DEST/Components" "$HOME/Applications"
for item in "VST3/Kaskade P8.vst3" "Components/Kaskade P8.component"; do
  rm -rf "$DEST/$item"
done
cp -R "Kaskade P8.vst3" "$DEST/VST3/"
cp -R "Kaskade P8.component" "$DEST/Components/"
rm -rf "$HOME/Applications/Kaskade P8.app"
cp -R "Kaskade P8.app" "$HOME/Applications/"
xattr -dr com.apple.quarantine "$DEST/VST3/Kaskade P8.vst3" "$DEST/Components/Kaskade P8.component" "$HOME/Applications/Kaskade P8.app" 2>/dev/null
killall -9 AudioComponentRegistrar 2>/dev/null
echo
echo "Kaskade P8 ist installiert:"
echo "  VST3:        $DEST/VST3/Kaskade P8.vst3"
echo "  Audio Unit:  $DEST/Components/Kaskade P8.component"
echo "  App:         $HOME/Applications/Kaskade P8.app"
echo
echo "Starte deine DAW neu und lass sie nach neuen Plugins suchen."
