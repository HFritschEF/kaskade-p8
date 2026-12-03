# Kaskade P8

Polyphoner Ladder-Synthesizer im Geist eines 37-Tasten-Analogklassikers – als **VST3 / Audio Unit / Standalone** (JUCE 8) und als Web-Instrument. Beide nutzen denselben Klangerzeugungs-Algorithmus und dieselbe fotorealistische Frontplatte.

## Mac-Version bekommen

**Direkt auf dem Mac bauen (empfohlen):** Repo herunterladen (grüner Button „Code“ → „Download ZIP“), entpacken, im Terminal `bash ~/Downloads/kaskade-p8-main/build-mac.sh` ausführen. Das Skript installiert bei Bedarf die Apple Command Line Tools und CMake, baut VST3/AU/App, testet und installiert alles (ca. 5–10 Minuten).

**Alternativ über GitHub Actions:**

Jeder Push auf `main` baut über GitHub Actions ein Universal-Paket (Apple Silicon + Intel):
**Actions → „macOS Build“ → letzter Lauf → Artifact „Kaskade-P8-macOS“** herunterladen, entpacken, `LIESMICH.txt` folgen.
Ein Tag `v1.0.0` erzeugt zusätzlich ein Release mit der Zip-Datei.

Die Pipeline prüft jedes Build automatisch:
- Engine-Test (alle Presets, Zustand speichern/laden, Abtastraten 44,1/48/96 kHz, Oberfläche als PNG)
- VST3 in einem Host laden und alle Programme spielen
- `auval` (Apples Audio-Unit-Validator)
- `pluginval` (Strenge 8)

## Klangerzeugung (`Source/Engine.h`, identisch zu `web/engine.js`)

- 8 Stimmen (Poly / Mono legato / Unison), Überabtastung 2×/4×/8× mit Kaiser-FIR-Dezimation (8× = Standard im Plugin)
- VCOs mit PolyBLEP/PolyBLAMP, stufenlos Dreieck › Säge › Rechteck › Puls, bandbegrenzter Hard-Sync, phasenstarrer Sub-Oszillator, endliche Flankensteilheit
- Nichtlineares Transistor-Ladder-Filter ohne Rückkopplungsverzögerung (ZDF, linearisierte tanh-Leitwerte), 6/12/18/24 dB, Multidrive, Mixer-Feedback, kalibrierte Selbstoszillation
- Analoge Hüllkurven (RC-Kurven mit Überschwinger-Ziel), 2 Mod-Busse, Glide
- „Drift“: Bauteiltoleranzen pro Stimme, Transistor-Asymmetrie, Temperaturdrift, VCO-Jitter, Grundrauschen

Gemessen: Spiegelfrequenzen bei 4× −75 dB, bei 8× −93 dB (Säge C7); Selbstoszillation bis 1 kHz auf ±5 Cent; 8 Stimmen bei 8× ≈ 13–15 % eines Kerns.

## Selbst bauen

```bash
cmake -S . -B build -G Xcode -DCMAKE_OSX_ARCHITECTURES="arm64;x86_64"   # macOS
cmake --build build --config Release --target KaskadeP8_VST3 KaskadeP8_AU KaskadeP8_Standalone
```
JUCE wird automatisch geladen (oder `-DKASKADE_JUCE_PATH=/pfad/zu/JUCE`). Tests: `-DKASKADE_TESTS=ON`, dann `KaskadeTest <ausgabeordner>` und `KaskadeHostTest "<pfad>/Kaskade P8.vst3"`.

## Grafiken ändern

`art/spec.py` enthält das Layout der Frontplatte, `art/render.py` rendert alle Bilder (Python, numpy, scipy, Pillow).
Danach `python3 tools/gen_layout.py` (Plugin) und `python3 web/build.py` (Web) ausführen und `art/out/*` nach `Resources/` kopieren
(für das Plugin `panel_sq.jpg`, für das Web `panel.jpg`).

## Lizenzen

Schriften: Roboto (Condensed-Instanz) und Anonymous Pro, beide SIL Open Font License (`Resources/OFL-*.txt`).
JUCE 8 steht unter AGPLv3 bzw. der kommerziellen JUCE-Lizenz – für private Nutzung und Open-Source-Weitergabe ist AGPLv3 ausreichend.
„Kaskade“ ist ein eigener Name; das Projekt ist nicht mit Moog Music verbunden.
