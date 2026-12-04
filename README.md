# Kaskade P8

Hybrid-Synthesizer aus Moog-Kern und Prophet-Erweiterungen – als **VST3 + Standalone** (JUCE 8, Hersteller „Kontakte“) und als Web-Instrument. Beide nutzen denselben Klangerzeugungs-Algorithmus, dieselbe fotorealistische Frontplatte (49 Tasten) und dieselbe Bibliothek mit **130 Presets in 10 Kategorien** (Bass, Lead, Pad 30, Keys 20, Brass, Strings, Pluck, Arp, Poly Mod, Atmos).

**Multi-Modus** (Voices → Multi): bis zu 6 Stimmen mit eigenem Programm, Noten reihum verteilt (4/5/6 Stimmen). „Edit voice“ All/1–6 wählt, worauf Regler und Preset-Laden wirken; Copy/Paste kopiert Stimmen. **Program-Sektion**: ◀ ▶ blättert, „Browse“ öffnet die Liste (Kategorien links, Namen rechts), „Store“ speichert unter einem Namen in „User“. Eigene Presets im Plugin: `~/Library/Application Support/Kontakte/Kaskade P8/UserPresets.xml`.

## Mac-Version bekommen

**Direkt auf dem Mac bauen (empfohlen):** Repo herunterladen (grüner Button „Code“ → „Download ZIP“), entpacken, im Terminal `bash ~/Downloads/kaskade-p8-main/build-mac.sh` ausführen. Das Skript installiert bei Bedarf die Apple Command Line Tools und CMake, baut VST3/AU/App, testet und installiert alles (ca. 5–10 Minuten).

**Über GitHub Actions:** Jeder Push auf `main` baut auf `macos-15` ein Universal-VST3 (arm64 + x86_64, minos 11.0): **Actions → „Build macOS“ → letzter Lauf → Artifact „Kaskade-P8-macOS“**. Installation: siehe `INSTALL.md`.

Die Pipeline prüft jedes Build: Architekturen und minos, Engine-Test (Presets, Zustand, Abtastraten, Oberfläche als PNG), VST3 in einem Host laden, `pluginval` (Strenge 8).

## Klangerzeugung (`Source/Engine.h`, identisch zu `web/engine.js`)

**Moog-Seite:** nichtlineares Transistor-Ladder-Filter (ZDF) mit 6/12/18/24 dB, Multidrive, Mixer-Feedback, Sub-Oszillator, zwei Mod-Busse (LFO, Mod-Rad), analoge Hüllkurven, Glide.

**Prophet-Seite:**
- Poly Mod: Filterhüllkurve und Oszillator 2 (bipolar) auf Freq A, Shape A, Ladder-Cutoff, Hochpass-Cutoff (bei Hard-Sync zieht Freq den synchronisierten Oszillator – der klassische Sync-Sweep)
- resonanter 2-Pol-Hochpass mit Hüllkurve und Keyboard-Tracking (Off/Half/Full)
- Oszillator 2 mit Low-Freq-Modus und abschaltbarem Key Track, Slop (Bauteiltoleranzen und Drift)
- Pan Spread der Stimmen, Stereo-Analog-Distortion (überabgetastet)
- Dual-FX: A = Chorus/Phaser/Flanger, B = Delay/Room/Hall
- Arpeggiator: Up, Down, Up/Down, Random, Played; 1–4 Oktaven; 1/4 bis 1/32 inkl. Triolen; Latch; folgt im Plugin dem DAW-Tempo

Technik: 8 Stimmen (Poly/Mono/Unison), Überabtastung 2×/4×/8× (8× Standard im Plugin), PolyBLEP/BLAMP-Oszillatoren mit bandbegrenztem Hard-Sync, Kaiser-FIR-Dezimation. Gemessen: Spiegelfrequenzen −75 dB (4×) / −93 dB (8×), Selbstoszillation ±5 Cent bis 1 kHz, 8 Stimmen bei 8× ≈ 22 % eines Kerns.

## Presets bearbeiten

Alle Parameter und Presets stehen in `tools/library.py`. `python3 tools/gen_data.py --measure` misst jedes Preset mit der echten Engine, gleicht die Lautheit an (Parameter „Patch level“) und erzeugt `Source/Params.h` und `web/data.js`.

## Selbst bauen

```bash
cmake -S . -B build -G Xcode -DCMAKE_OSX_ARCHITECTURES="arm64;x86_64" -DCMAKE_OSX_DEPLOYMENT_TARGET=11.0
cmake --build build --config Release --target KaskadeP8_VST3 KaskadeP8_Standalone
```
JUCE wird automatisch geladen (oder `-DKASKADE_JUCE_PATH=/pfad/zu/JUCE`). Tests: `-DKASKADE_TESTS=ON`, dann `KaskadeTest <ausgabeordner>` und `KaskadeHostTest "<pfad>/Kaskade P8.vst3"`.

## Grafiken ändern

`art/spec.py` enthält das Layout der Frontplatte, `art/render.py` rendert alle Bilder (Python, numpy, scipy, Pillow).
Danach `python3 tools/gen_layout.py` (Plugin) und `python3 web/build.py` (Web) ausführen und `art/out/*` nach `Resources/` kopieren
(für das Plugin `panel_sq.jpg`, für das Web `panel.jpg`).

## Lizenzen

Schriften: Roboto (Condensed-Instanz) und Anonymous Pro, beide SIL Open Font License (`Resources/OFL-*.txt`).
JUCE 8 steht unter AGPLv3 bzw. der kommerziellen JUCE-Lizenz – für private Nutzung und Open-Source-Weitergabe ist AGPLv3 ausreichend.
„Kaskade“ und „Kontakte“ sind eigene Namen; das Projekt ist nicht mit Moog Music verbunden.
