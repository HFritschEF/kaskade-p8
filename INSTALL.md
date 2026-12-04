# Kaskade P8 installieren (macOS, VST3)

Voraussetzung: `Kaskade-P8-VST3.zip` liegt in `~/Downloads` (aus GitHub → Actions → letzter Lauf → Artifact „Kaskade-P8-macOS“, dieses einmal entpacken).

Ableton Live und Max vorher beenden. Dann im Terminal nacheinander:

```bash
# 1. Alte Version entfernen und neue nach ~/Library/Audio/Plug-Ins/VST3/ entpacken
mkdir -p ~/Library/Audio/Plug-Ins/VST3
rm -rf ~/Library/Audio/Plug-Ins/VST3/"Kaskade P8.vst3"
ditto -x -k ~/Downloads/Kaskade-P8-VST3.zip ~/Library/Audio/Plug-Ins/VST3/

# 2. Quarantäne entfernen
xattr -dr com.apple.quarantine ~/Library/Audio/Plug-Ins/VST3/"Kaskade P8.vst3"

# 3. Lokal neu signieren (ad-hoc)
codesign --force --deep --sign - ~/Library/Audio/Plug-Ins/VST3/"Kaskade P8.vst3"
codesign --verify --deep --strict ~/Library/Audio/Plug-Ins/VST3/"Kaskade P8.vst3" && echo "Signatur ok"

# 4. Max-Datenbank-Cache löschen (wird beim nächsten Start neu aufgebaut; Einstellungen bleiben)
rm -rf ~/Library/Application\ Support/Cycling\ \'74/Max\ 9/Database ~/Library/Application\ Support/Cycling\ \'74/Max\ 8/Database
```

**Ableton Live:** Einstellungen → Plug-Ins → „VST3 Plug-In System Folders“ einschalten, dann **Alt gedrückt halten und „Rescan“ klicken** (leert Lives Plugin-Cache). Kaskade P8 erscheint unter Plug-Ins → VST3 → Kontakte.

**Max/MSP:** `vst~` oder `mc.vst~` anlegen, Nachricht `plug "Kaskade P8"` senden.

**Standalone-App (zum Testen):** `ditto -x -k ~/Downloads/Kaskade-P8-Standalone.zip ~/Applications/` und danach `xattr -dr com.apple.quarantine ~/Applications/"Kaskade P8.app"`.

Prüfen, ob die richtige Version installiert ist:

```bash
lipo -info ~/Library/Audio/Plug-Ins/VST3/"Kaskade P8.vst3"/Contents/MacOS/"Kaskade P8"
vtool -arch arm64 -show-build ~/Library/Audio/Plug-Ins/VST3/"Kaskade P8.vst3"/Contents/MacOS/"Kaskade P8" | grep minos
```
Erwartet: `x86_64 arm64` und `minos 11.0`.
