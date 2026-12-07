# Kaskade P8 für den M-VAVE FM-1

Dieser Ordner ist **FM1 Open V14** von M-VAVE (github.com/m-vave/fm1_open), erweitert um die Klangerzeugung von Kaskade P8.
Alles Bisherige bleibt: 8 Spuren, Sequencer, Arpeggiator, Projekte, MIDI. Neu ist eine siebte Klangquelle **KASKADE**.

## Bedienung

- **Kaskade auf eine Spur legen:** Spur wählen, auf HOME K2 (oder ALGO) drehen, bis die Quelle **KASKADE** erscheint, mit **SAVE** übernehmen. Danach öffnet sich die Kaskade-Seite. Kaskade läuft immer auf genau einer Spur.
- **EDIT** öffnet die Kaskade-Seiten, **ENV** springt zu den Hüllkurven, **LFO** zum LFO.
- **Drehgeber PRESETS** blättert durch 13 Seiten: Program, Oszillatoren, Osc 2/Glide, Mixer, Ladder-Filter, Filter-Mod, Filter-Hüllkurve, Amp-Hüllkurve, LFO, Poly Mod, Voice, Output, Mod FX.
- **K1–K4** ändern die vier Werte der Seite. Bernsteinfarbene Namen gelten für das ganze Instrument.
- **Seite 1 (Program):** K1 Kategorie, K2 Preset (lädt sofort, Liste darüber), K3 Modus (Poly, Mono, Unison, Multi), K4 Stimmenzahl (4, 5 oder 6).
- **Drehgeber rechts:** Stimme wählen: ALL oder V1–V6. Eine einzelne Stimme schaltet auf **Multi**: Jede Stimme hat dann ihr eigenes Programm, Noten wandern reihum. Ein Preset auf Seite 1 landet in der gewählten Stimme. Die Kästchen V1–V6 zeigen mit grünem Punkt, welche Stimme gerade klingt.
- Lautstärke der Spur (MIX, HOME-Level) steuert Kaskade. Mute/Solo, Sequencer-Schritte, Step-Recording und Arpeggiator funktionieren wie bei den anderen Quellen.
- Beim **Speichern eines Projekts** wird der Kaskade-Klang mitgespeichert und beim Laden wiederhergestellt.

130 Presets in 10 Kategorien aus dem Plugin (Pad 30, Keys 20), auf gleiche Lautheit eingemessen.

## Was dafür aus FM1 Open entfernt wurde

Der Programmspeicher des FM-1 war mit FM1 Open schon zu 99,9 % voll. Für Kaskade sind deshalb raus:
- die 128 eingebauten DX7-Stimmen (Original V15) – stattdessen 16 eingebaute DX7-Klänge (Neon Keys, Orbit Bell, Soft Organ …), die DX7-Programme 1–128 wiederholen sie. Eigene DX7-Bänke lädst du wie gewohnt über die Workbench in die DX7-Bibliothek; die haben Vorrang.
- die 16 Demo-Projekte – die Werksplätze sind jetzt leere Projekte „INIT 1–16“.

## Unterschiede zum Plugin

Wegen der Rechenleistung: höchstens 6 Stimmen, kein Oversampling, einfacheres Ladder-Modell (Sättigung am Eingang), Hochpass 6 dB, ein LFO plus Modrad-Vibrato. Delay und Hall des Plugins fehlen (Chorus, Phaser, Flanger sind da). Tritt „AUDIO OVERLOAD“ auf: auf Seite 1 die Stimmenzahl auf 4 oder 5 stellen.

## Technik

- `app/kaskade.c/.h` – Klangerzeugung (float, läuft im Audio-Interrupt nach der Instrument-Engine), Stimmenverwaltung, Presets, Speicher
- `app/kaskade_ui.inc` – Bildschirmseiten (in `screen.c` eingebunden)
- `app/kaskade_presets.inc` – erzeugt von `tools/kaskade/gen_presets.py`, Pegel mit `tools/kaskade/normalize.sh`
- Geänderte FM1-Open-Dateien (Änderungen 2026-12 für Kaskade): `app/audio_output.c` (Kaskade addieren), `app/midi_router.c` (Noten der Kaskade-Spur), `app/screen.c` (Quelle KASKADE, Seiten, Lautstärke), `app/project.c` (Kaskade je Projektplatz speichern), `app/instrument.h` (zwei Flash-Sektoren vor den DX7-Bänken; der Sample-Speicher ist dadurch 8 KiB kleiner), `app/presets.c` (Demo-Projekte entfernt), `app/fm_factory.c` (16 statt 128 DX7-Werksstimmen; `app/fm_factory.inc` entfernt)
- Lizenz wie FM1 Open: APP unter GPLv3 mit SDK-Linking-Ausnahme, Engine-Bibliothek nach `THIRD_PARTY.md`

## Bauen

GitHub Actions (`.github/workflows/fm1-firmware.yml`) baut unter Windows mit der JieLi-Toolchain 2.5.3 und liefert `FM1-Official-Open-Source.html` (Workbench mit Firmware, Simulator und Original-Firmware V15) sowie die `.fwsc`.
Browser-Simulator unter Linux/Mac: `FM1_WASI_SDK=/pfad/wasi-sdk-27 tools/kaskade/build-web-linux.sh` → `build/preview/index.html`.
